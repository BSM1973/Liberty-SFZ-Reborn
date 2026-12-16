#pragma once
#include <juce_core/juce_core.h>

namespace reborn {
// The manager has already checked the installed directory, signed catalogue and
// complete inventory. Call from its worker thread so OS authorisation UI can run.
#if JUCE_MAC || JUCE_WINDOWS
juce::Result trashLibraryFolder(const juce::File& folder, bool french = true);
#else
inline juce::Result trashLibraryFolder(const juce::File&, bool french = true) {
    return juce::Result::fail(juce::String::fromUTF8(french ? "La suppression est disponible sur macOS et Windows."
                                                            : "Library removal is available on macOS and Windows."));
}
#endif
}
