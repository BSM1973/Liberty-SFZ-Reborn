#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <algorithm>
#include <filesystem>

namespace reborn {
struct FolderRelink {
    enum class Issue { none, notFound, ambiguous, unreadable, invalidBank };
    struct Result { Issue issue; int layer; };
    using Paths=std::array<juce::String,4>;

    static juce::String matchName(juce::String name) {
       #if JUCE_MAC
        return name.convertToPrecomposedUnicode();
       #else
        return name;
       #endif
    }

    // Empty names are factory, empty, or still-accessible layers. A shared
    // original can be repaired once, but distinct originals must stay distinct.
    template<typename Cancelled>
    static Result search(const juce::File& folder,const Paths& original,const Paths& names,
                         int first,Paths& wanted,Cancelled cancelled) {
        namespace fs=std::filesystem;
        if(folder.isSymbolicLink() || !folder.isDirectory())return {Issue::unreadable,first};
        if(std::all_of(names.begin(),names.end(),[](const auto& name){return name.isEmpty();}))
            return {Issue::none,first};

        std::error_code error;
        fs::recursive_directory_iterator cursor(fs::u8path(folder.getFullPathName().toStdString()),error),end;
        std::array<int,4> matches{};
        for(; !error && cursor!=end; cursor.increment(error)) {
            if(cancelled())return {Issue::none,first}; // The caller discards the superseded result.
            const auto type=cursor->symlink_status(error);
            if(error)break;
            if(fs::is_symlink(type)) { cursor.disable_recursion_pending(); continue; }
           #if JUCE_WINDOWS
            // NTFS junctions can be reported as directories by std::filesystem.
            if(fs::is_directory(type) && juce::File(juce::String(cursor->path().c_str())).isSymbolicLink()) {
                cursor.disable_recursion_pending();
                continue;
            }
           #endif
            if(!fs::is_regular_file(type))continue;
            auto filename=juce::String::fromUTF8(cursor->path().filename().u8string().c_str());
            if(!filename.endsWithIgnoreCase(".sfz"))continue;
            filename=matchName(filename);
            for(int i=0;i<4;++i)if(names[i]==filename) {
                if(++matches[i]>1)return {Issue::ambiguous,i};
                wanted[i]=juce::String::fromUTF8(cursor->path().u8string().c_str());
            }
        }
        // An incomplete traversal cannot establish a unique candidate.
        if(error)return {Issue::unreadable,first};
        for(int i=0;i<4;++i)if(names[i].isNotEmpty()) {
            if(matches[i]==0)return {Issue::notFound,i};
            const auto candidate=fs::u8path(wanted[i].toStdString());
            for(int j=0;j<4;++j){
                if(original[i]==original[j] || !wanted[j].endsWithIgnoreCase(".sfz"))continue;
                // All missing SFZs now have candidate paths; the rest still use their
                // native saved references. Resolve aliases (e.g. HFS+ case or NTFS junctions)
                // on disk before treating two different references as independent banks.
                if(names[j].isNotEmpty() && matches[j]==0)continue;
                const auto other=fs::u8path(juce::File(wanted[j]).getFullPathName().toStdString());
                if(wanted[i]==wanted[j] || fs::equivalent(candidate,other,error))
                    return {Issue::ambiguous,i};
                if(error)return {Issue::unreadable,i};
            }
        }
        return {Issue::none,first};
    }
};
}
