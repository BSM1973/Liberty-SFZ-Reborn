#pragma once
#include <juce_core/juce_core.h>
#include <filesystem>
#include <optional>

namespace reborn {
struct PresetPaths {
    // Identify saved references from either desktop OS without interpreting a
    // foreign volume as a directory on this machine.
    static bool savedAbsoluteSfz(const juce::String& path) {
        if (!path.endsWithIgnoreCase(".sfz")) return false;
        if (path.startsWithChar('/') && !path.startsWith("//")) return true;
        const auto portable = windowsVolumePath(path);
        return isDrivePath(portable) || isNetworkPath(portable);
    }

    static bool nativeAbsoluteSfz(const juce::String& path) {
        if (!path.endsWithIgnoreCase(".sfz")) return false;
       #if JUCE_WINDOWS
        const auto portable = windowsVolumePath(path);
        return isDrivePath(portable) || isNetworkPath(portable);
       #else
        return path.startsWithChar('/') && !path.startsWith("//");
       #endif
    }

    static void writeHint(juce::XmlElement& node, const juce::String& path, const juce::File& preset) {
        if (preset == juce::File{} || !nativeAbsoluteSfz(path)) return;
        const juce::File bank(path);
        const auto folder = preset.getParentDirectory();
        if (volumeKey(folder) != volumeKey(bank)) return;

       #if JUCE_WINDOWS
        const auto relative = bank.getRelativePathFrom(folder).replaceCharacter('\\', '/');
       #else
        // Keep distinct case-sensitive APFS folders distinct, even if they differ only by case.
        const auto absolute = std::filesystem::u8path(bank.getFullPathName().toStdString());
        const auto base = std::filesystem::u8path(folder.getFullPathName().toStdString());
        const auto relative = juce::String::fromUTF8(absolute.lexically_relative(base).generic_u8string().c_str());
        // A backslash can be a literal filename character on this system.
        if (relative.containsChar('\\')) return;
       #endif
        if (auto candidate = relativeFile(folder, relative); candidate && *candidate == bank)
            node.setAttribute("relativePath", relative);
    }

    static std::optional<juce::String> resolve(const juce::XmlElement& node, const juce::String& original,
                                                const juce::File& preset) {
        if (preset == juce::File{} || !node.hasAttribute("relativePath")) return original;
        const bool hasOriginal = node.hasAttribute(node.hasTagName("layer") ? "path" : "bank");
        // An explicitly empty layer and factory names have their own semantics.
        if (hasOriginal && !original.endsWithIgnoreCase(".sfz")) return original;
        const auto relative = relativeFile(preset.getParentDirectory(), node.getStringAttribute("relativePath"));
        if (!relative) return hasOriginal ? std::optional<juce::String>{original} : std::nullopt;
        if (relative->existsAsFile()) return relative->getFullPathName();
        if (nativeAbsoluteSfz(original) && juce::File(original).existsAsFile()) return original;
        return relative->getFullPathName(); // Diagnose the expected location in the moved kit.
    }

private:
    static juce::String windowsVolumePath(const juce::String& path) {
        const auto portable = path.replaceCharacter('\\', '/');
        if (portable.startsWithIgnoreCase("//?/UNC/")) return "//" + portable.substring(8);
        if (portable.startsWith("//?/")) return portable.substring(4);
        return portable;
    }

    static bool isDrivePath(const juce::String& path) {
        const auto c = path[0];
        return path.length() > 2 && ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z'))
            && path[1] == ':' && path[2] == '/';
    }

    static bool isNetworkPath(const juce::String& path) {
        if (!path.startsWith("//") || path.startsWith("///") || path.startsWith("//./")) return false;
        const int serverEnd = path.indexOfChar(2, '/');
        return serverEnd > 2 && path.indexOfChar(serverEnd + 1, '/') > serverEnd + 1;
    }
    static juce::String volumeKey(const juce::File& file) {
        const auto& path = file.getFullPathName();
       #if JUCE_WINDOWS
        const auto portable = windowsVolumePath(path);
        if (portable.startsWith("//")) {
            const int serverEnd = portable.indexOfChar(2, '/');
            const int shareEnd = portable.indexOfChar(serverEnd + 1, '/');
            return (shareEnd < 0 ? portable : portable.substring(0, shareEnd)).toLowerCase();
        }
        return portable.substring(0, 2).toLowerCase();
       #elif JUCE_MAC
        if (path.startsWith("/Volumes/")) {
            const int end = path.indexOfChar(9, '/');
            return end < 0 ? path : path.substring(0, end);
        }
        return "/";
       #else
        juce::ignoreUnused(path);
        return "/";
       #endif
    }

    static std::optional<juce::File> relativeFile(const juce::File& folder, const juce::String& hint) {
        const auto path = hint.replaceCharacter('\\', '/');
        if (!path.endsWithIgnoreCase(".sfz") || path.startsWithChar('/') || path.startsWithChar('~')
            || path.containsChar(':') || path.contains("//")) return std::nullopt;
        for (auto it = path.getCharPointer(); !it.isEmpty();)
            if (const auto c = it.getAndAdvance(); c < 32 || c == 127) return std::nullopt;

        auto location = folder;
        const auto volume = volumeKey(folder);
        for (const auto& part : juce::StringArray::fromTokens(path, "/", "")) {
            if (part == ".") continue;
            if (part != "..") {
                location = location.getChildFile("./" + part);
                continue;
            }
            const auto parent = location.getParentDirectory();
            if (parent == location || volumeKey(parent) != volume) return std::nullopt;
            location = parent;
        }
        return volumeKey(location) == volume ? std::optional<juce::File>{location} : std::nullopt;
    }
};
}
