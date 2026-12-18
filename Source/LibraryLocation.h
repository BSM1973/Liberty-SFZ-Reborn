#pragma once
#include <juce_core/juce_core.h>
#include <mutex>

namespace reborn {
// Hosting preferences belong to this computer, not to DAW sessions or presets.
// A disconnected drive is remembered so a later Refresh can reconnect it.
class LibraryLocation {
    static juce::File preferenceFile() {
        auto folder=juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        folder=folder.getChildFile("Application Support");
       #endif
        return folder.getChildFile("Liberty Music Software/Liberty SFZ Reborn/ExternalLibraryFolder.txt");
    }
public:
    static juce::File external() {
        const auto file=preferenceFile();
        if (!file.existsAsFile() || file.getSize()>65536) return {};
        const auto text=file.loadFileAsString().trimCharactersAtEnd("\r\n");
        if (text.isEmpty() || text.containsAnyOf("\r\n") || !juce::File::isAbsolutePath(text)) return {};
        return juce::File(text);
    }
    static bool save(const juce::File& folder) {
        const auto file=preferenceFile();
        static std::mutex writers;
        const std::lock_guard<std::mutex> guard(writers);
        juce::InterProcessLock lock("LibertySFZRebornExternal-" + juce::String::toHexString(file.getFullPathName().hashCode64()));
        if (!lock.enter(300)) return false;
        const juce::ScopeGuard unlock{[&]{lock.exit();}};
        if (file.getParentDirectory().createDirectory().failed()) return false;
        const auto path=folder==juce::File{} ? juce::String{} : folder.getFullPathName();
        if (path.containsAnyOf("\r\n") || path.getNumBytesAsUTF8()>65500) return false;
        const auto text=path+"\n";
        juce::TemporaryFile temp(file,juce::TemporaryFile::useHiddenFile);
        return temp.getFile().appendData(text.toRawUTF8(),text.getNumBytesAsUTF8())
            && temp.overwriteTargetFileWithTemporary();
    }
};
}
