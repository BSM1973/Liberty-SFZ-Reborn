#include "LibraryNative.h"
#import <AppKit/AppKit.h>
#include <cerrno>

namespace reborn {
namespace {
bool permissionDenied(NSError* error)
{
    for (int depth = 0; error != nil && depth < 8; ++depth) {
        const auto code = [error code];
        if (([[error domain] isEqualToString:NSCocoaErrorDomain] &&
                (code == NSFileWriteNoPermissionError || code == NSFileReadNoPermissionError)) ||
            ([[error domain] isEqualToString:NSPOSIXErrorDomain] && (code == EACCES || code == EPERM)))
            return true;
        NSError* underlying = [[error userInfo] objectForKey:NSUnderlyingErrorKey];
        if (underlying == error) break;
        error = underlying;
    }
    return false;
}

bool cancelled(NSError* error)
{
    return error != nil && [[error domain] isEqualToString:NSCocoaErrorDomain] &&
           [error code] == NSUserCancelledError;
}

juce::Result trashError(NSError* error, bool french)
{
    if (cancelled(error))
        return juce::Result::fail(juce::String::fromUTF8(french ? "Suppression annulée. La librairie est conservée."
                                                                  : "Removal cancelled. The library was kept."));
    if (french) {
        auto message = juce::String::fromUTF8("La Corbeille n’a pas accepté ce dossier. La librairie est conservée.");
        if (error != nil) message += " (macOS " + juce::String((juce::int64)[error code]) + ")";
        return juce::Result::fail(message);
    }
    if (error == nil)
        return juce::Result::fail("The Trash could not receive this folder.");
    return juce::Result::fail(juce::String::fromUTF8([[error localizedDescription] UTF8String]));
}

juce::Result permissionRecovery(NSURL* url, bool french)
{
    // Finder owns the user's authentication UI. Reveal only the exact,
    // already-validated library, and never invoke an elevated shell or delete
    // permanently. The musician decides whether to move it to the Trash.
    dispatch_async(dispatch_get_main_queue(), ^{
        [[NSWorkspace sharedWorkspace] activateFileViewerSelectingURLs:@[url]];
    });
    return juce::Result::fail(juce::String::fromUTF8(french
        ? "macOS exige une autorisation pour cette librairie installée. Le dossier est affiché dans le Finder. "
          "Sélectionne-le, appuie sur Commande + Suppr et confirme si macOS demande ton mot de passe. "
          "Reviens ensuite dans SFZ Reborn et clique sur Actualiser. La librairie n’a pas encore été supprimée."
        : "macOS requires permission for this installed library. The folder is shown in Finder. "
          "Select it, press Command + Delete and authenticate if prompted. Then return to SFZ Reborn and click Refresh. "
          "The library has not been removed yet."));
}
}

juce::Result trashLibraryFolder(const juce::File& folder, bool french)
{
    @autoreleasepool {
        NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:folder.getFullPathName().toRawUTF8()]
                                isDirectory:YES];
        NSError* error = nil;
        if ([[NSFileManager defaultManager] trashItemAtURL:url resultingItemURL:nullptr error:&error])
            return !folder.exists() ? juce::Result::ok() : trashError(nil, french);

        // A cancelled request must never launch a second removal attempt.
        if (cancelled(error)) return trashError(error, french);
        if (permissionDenied(error)) return permissionRecovery(url, french);
        if ([NSThread isMainThread]) return trashError(error, french);

        struct Completion {
            juce::WaitableEvent done;
            juce::Result result = juce::Result::fail("Trash");
            bool denied = false;
        };
        auto completion = std::make_shared<Completion>();
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            [[NSWorkspace sharedWorkspace] recycleURLs:@[url]
                completionHandler:^(NSDictionary<NSURL*, NSURL*>* recycled, NSError* failure) {
                    completion->denied = !cancelled(failure) && permissionDenied(failure);
                    completion->result = [recycled objectForKey:url] != nil ? juce::Result::ok()
                                                                           : trashError(failure, french);
                    completion->done.signal();
                }];
        });
        (void) completion->done.wait(-1);
        if (completion->result.wasOk())
            return !folder.exists() ? juce::Result::ok() : trashError(nil, french);
        if (completion->denied) return permissionRecovery(url, french);
        return completion->result;
    }
}
}
