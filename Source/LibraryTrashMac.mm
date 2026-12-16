#include "LibraryNative.h"
#import <AppKit/AppKit.h>

namespace reborn {
static juce::Result trashError(NSError* error, bool french)
{
    if (error == nil)
        return juce::Result::fail(juce::String::fromUTF8(french ? "La Corbeille n’a pas accepté ce dossier."
                                                               : "The Trash could not receive this folder."));
    return juce::Result::fail(juce::String::fromUTF8([[error localizedDescription] UTF8String]));
}

juce::Result trashLibraryFolder(const juce::File& folder, bool french)
{
    @autoreleasepool {
        NSURL* url = [NSURL fileURLWithPath:[NSString stringWithUTF8String:folder.getFullPathName().toRawUTF8()]
                                isDirectory:YES];
        NSError* error = nil;
        if ([[NSFileManager defaultManager] trashItemAtURL:url resultingItemURL:nullptr error:&error])
            return juce::Result::ok();

        // Installer-owned directories may require the Finder-style system UI.
        // Never block the main run loop that services that interface.
        if ([NSThread isMainThread] || [error code] == NSUserCancelledError)
            return trashError(error, french);

        struct Completion {
            juce::WaitableEvent done;
            juce::Result result = juce::Result::fail("Trash");
        };
        auto completion = std::make_shared<Completion>();
        dispatch_async(dispatch_get_global_queue(QOS_CLASS_USER_INITIATED, 0), ^{
            [[NSWorkspace sharedWorkspace] recycleURLs:@[url]
                completionHandler:^(NSDictionary<NSURL*, NSURL*>* recycled, NSError* failure) {
                    completion->result = [recycled objectForKey:url] != nil ? juce::Result::ok()
                                                                           : trashError(failure, french);
                    completion->done.signal();
                }];
        });
        (void) completion->done.wait(-1);
        return completion->result;
    }
}
}
