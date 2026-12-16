#pragma once
#include <juce_core/juce_core.h>
#include <vector>

namespace reborn {
class LibraryManagement {
public:
    struct Library {
        juce::String id, name;
        juce::File directory;
        juce::String manifestDigest;
    };

    static std::vector<Library> libraries();
    // Call on a worker after the user confirms the displayed library and folder.
    static juce::Result remove(const Library& selection, bool french = true);
};
}
