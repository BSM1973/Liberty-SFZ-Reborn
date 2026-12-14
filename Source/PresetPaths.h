#pragma once
#include <juce_core/juce_core.h>
#include <filesystem>
#include <optional>

namespace reborn {
struct PresetPaths {
    enum class Target { sfz, sampleFolder };

    // Identify saved references from either desktop OS without interpreting a
    // foreign volume as a directory on this machine.
    static bool savedAbsoluteFolder(const juce::String& path) {
        if (path.startsWithChar('/') && !path.startsWith("//")) return true;
        const auto portable = windowsVolumePath(path);
        return isDrivePath(portable) || isNetworkPath(portable, true);
    }

    static bool savedAbsoluteSfz(const juce::String& path) {
        if (!path.endsWithIgnoreCase(".sfz")) return false;
        if (path.startsWithChar('/') && !path.startsWith("//")) return true;
        const auto portable = windowsVolumePath(path);
        return isDrivePath(portable) || isNetworkPath(portable);
    }

    static bool nativeAbsoluteFolder(const juce::String& path) {
       #if JUCE_WINDOWS
        const auto portable = windowsVolumePath(path);
        return isDrivePath(portable) || isNetworkPath(portable, true);
       #else
        return path.startsWithChar('/') && !path.startsWith("//");
       #endif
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

    static void writeHint(juce::XmlElement& node, const juce::String& path, const juce::File& preset,
                          Target kind = Target::sfz) {
        if (preset == juce::File{} || !(kind == Target::sfz ? nativeAbsoluteSfz(path) : nativeAbsoluteFolder(path))) return;
        const juce::File target(path);
        const auto folder = preset.getParentDirectory();
        if (volumeKey(folder) != volumeKey(target)) return;

       #if JUCE_WINDOWS
        // Both inputs are known absolute paths. Compare components lexically:
        // File::getRelativePathFrom probes the filesystem to guess the base type.
        const auto components = [](const juce::File& file) {
            auto parts = juce::StringArray::fromTokens(windowsVolumePath(file.getFullPathName()), "/", "");
            parts.removeEmptyStrings(false);
            return parts;
        };
        const auto from = components(folder), to = components(target);
        int common = 0;
        while (common < from.size() && common < to.size() && from[common].equalsIgnoreCase(to[common])) ++common;
        juce::StringArray steps;
        for (int i = common; i < from.size(); ++i) steps.add("..");
        for (int i = common; i < to.size(); ++i) steps.add(to[i]);
        const auto relative = steps.isEmpty() ? juce::String(".") : steps.joinIntoString("/");
       #else
        // Keep distinct case-sensitive APFS folders distinct, even if they differ only by case.
        const auto absolute = std::filesystem::u8path(target.getFullPathName().toStdString());
        const auto base = std::filesystem::u8path(folder.getFullPathName().toStdString());
        const auto relative = juce::String::fromUTF8(absolute.lexically_relative(base).generic_u8string().c_str());
        // A backslash can be a literal filename character on this system.
        if (relative.containsChar('\\')) return;
       #endif
        if (auto candidate = relativeTarget(folder, relative, kind); candidate && *candidate == target)
            node.setAttribute("relativePath", relative);
    }

    static std::optional<juce::String> resolve(const juce::XmlElement& node, const juce::String& original,
                                                const juce::File& preset, Target kind = Target::sfz) {
        if (preset == juce::File{} || !node.hasAttribute("relativePath")) return original;
        const bool hasOriginal = node.hasAttribute(node.hasTagName("Reborn") ? "bank" : "path");
        // An explicitly empty layer and factory names have their own semantics.
        if (kind == Target::sfz && hasOriginal && !original.endsWithIgnoreCase(".sfz")) return original;
        const auto relative = relativeTarget(preset.getParentDirectory(), node.getStringAttribute("relativePath"), kind);
        if (!relative) return hasOriginal ? std::optional<juce::String>{original} : std::nullopt;
        if (kind == Target::sampleFolder) {
            if (relative->isDirectory()) return relative->getFullPathName();
            if (nativeAbsoluteFolder(original) && juce::File(original).isDirectory()) return original;
        } else {
            if (relative->existsAsFile()) return relative->getFullPathName();
            if (nativeAbsoluteSfz(original) && juce::File(original).existsAsFile()) return original;
        }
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

    static bool isNetworkPath(const juce::String& path, bool allowShareRoot = false) {
        if (!path.startsWith("//") || path.startsWith("///") || path.startsWith("//./")) return false;
        const int serverEnd = path.indexOfChar(2, '/');
        if (serverEnd <= 2 || serverEnd + 1 >= path.length()) return false;
        const int shareEnd = path.indexOfChar(serverEnd + 1, '/');
        return shareEnd > serverEnd + 1 || (allowShareRoot && shareEnd < 0);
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

    static std::optional<juce::File> relativeTarget(const juce::File& folder, const juce::String& hint, Target kind) {
        const auto path = hint.replaceCharacter('\\', '/');
        if (path.isEmpty() || (kind == Target::sfz && !path.endsWithIgnoreCase(".sfz")) || path.startsWithChar('/') || path.startsWithChar('~')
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
