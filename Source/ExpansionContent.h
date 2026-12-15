#pragma once
#include "ExpansionTrust.h"
#include <juce_cryptography/juce_cryptography.h>
#include <filesystem>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>
#if JUCE_WINDOWS
 #include <windows.h>
#else
 #include <sys/stat.h>
#endif

namespace reborn {
class ExpansionContent {
    using Path = std::filesystem::path;
    using File = juce::File;
    using String = juce::String;
    using Bytes = juce::MemoryBlock;
    static Path native(const File& file) {
        return std::filesystem::u8path(file.getFullPathName().toStdString());
    }
    static String utf8(const Path& path) {
        return String::fromUTF8(path.generic_u8string().c_str());
    }
    static File asFile(const Path& path) {
        return File(String::fromUTF8(path.u8string().c_str()));
    }
    static bool directPath(Path path) {
        if (!path.is_absolute()) return false;
        while (path != path.root_path()) {
           #if JUCE_WINDOWS
            const auto attributes = GetFileAttributesW(path.c_str());
            if (attributes == INVALID_FILE_ATTRIBUTES || (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) return false;
           #else
            std::error_code error;
            if (std::filesystem::is_symlink(path, error) || error) return false;
           #endif
            path = path.parent_path();
        }
        return true;
    }
    static void require(bool valid, const char* message) {
        if (!valid) throw std::runtime_error(message);
    }
    static Bytes boundedRead(const Path& path, size_t limit) {
        require(directPath(path) && std::filesystem::is_regular_file(path), "Expansion file unavailable");
        const auto size = std::filesystem::file_size(path);
        require(size > 0 && size <= limit, "Unexpected expansion file size");
        std::ifstream stream(path, std::ios::binary);
        Bytes result(static_cast<size_t>(size));
        stream.read(static_cast<char*>(result.getData()), static_cast<std::streamsize>(size));
        require(stream.gcount() == static_cast<std::streamsize>(size) && stream.peek() == std::char_traits<char>::eof(),
                "Expansion file changed during read");
        return result;
    }
    static bool safeRelative(const String& name) {
        if (name.isEmpty() || name.getNumBytesAsUTF8() > 16384 || name.startsWithChar('/') || name.endsWithChar('/')
            || name.contains("//") || name.containsAnyOf("\\:<>\"|?*")) return false;
        for (auto c : name) if (c < 32) return false;
        for (const auto& part : juce::StringArray::fromTokens(name, "/", "")) {
            if (part.endsWithChar('.') || part.endsWithChar(' ')) return false;
            const auto device = part.upToFirstOccurrenceOf(".", false, false).trimEnd().toUpperCase();
            if (device == "NUL" || device == "AUX" || device == "PRN" || device == "CON"
                || device == "CONIN$" || device == "CONOUT$") return false;
            if ((device.startsWith("COM") || device.startsWith("LPT")) && device.length() == 4
                && String::fromUTF8("123456789¹²³").containsChar(device[3])) return false;
        }
        return true;
    }
    static bool safeSlug(const String& id) {
        return id.length() <= 64 && id.isNotEmpty() && id.containsOnly("abcdefghijklmnopqrstuvwxyz0123456789-")
            && !id.startsWithChar('-') && !id.endsWithChar('-') && !id.contains("--") && safeRelative(id);
    }
    static bool versionNumber(const String& version) {
        const auto parts = juce::StringArray::fromTokens(version, ".", "");
        if (parts.size() != 3 || parts.joinIntoString(".") != version) return false;
        for (const auto& part : parts)
            if (part.isEmpty() || part.length() > 5 || !part.containsOnly("0123456789")
                || part.getIntValue() > 65535 || String(part.getIntValue()) != part) return false;
        return true;
    }
    static bool audioName(const String& path) {
        const auto ext = path.fromLastOccurrenceOf(".", false, true).toLowerCase();
        static const juce::StringArray extensions{"wav","wave","aif","aiff","aifc","flac","ogg","mp3"};
        return extensions.contains(ext) && path.containsChar('.');
    }

    struct Pack {
        Path content;
        String id, name;
        juce::StringArray instruments;
        std::map<String, String> hashes;

        explicit Pack(const Path& folder) : content(folder/"Content"), id(utf8(folder.filename())) {
            require(safeSlug(id) && directPath(content) && std::filesystem::is_directory(content),
                    "Invalid expansion location");
            const auto manifest = boundedRead(folder/"manifest.json", 8 * 1024 * 1024);
            const auto sig = folder/"manifest.sig";
            Bytes signature;
            if (std::filesystem::symlink_status(sig).type() != std::filesystem::file_type::not_found)
                signature = boundedRead(sig, 8192);
            require(ExpansionTrust::accepts(id, manifest, signature), "Unauthorised expansion");
            juce::var parsed;
            const auto text = String::fromUTF8(static_cast<const char*>(manifest.getData()), static_cast<int>(manifest.getSize()));
            require(juce::JSON::parse(text, parsed).wasOk() && parsed.getDynamicObject(), "Invalid expansion manifest");
            const auto& props = parsed.getDynamicObject()->getProperties();
            require(props.size() == 6 && (props["format"].isInt() || props["format"].isInt64())
                    && static_cast<juce::int64>(props["format"]) == 1
                    && props["id"].isString() && props["id"].toString() == id
                    && props["name"].isString() && props["version"].isString() && versionNumber(props["version"].toString())
                    && props["instruments"].isArray() && props["files"].getDynamicObject(), "Invalid expansion metadata");
            name = props["name"].toString();
            require(name.isNotEmpty() && name.length() <= 128 && name.trim() == name, "Invalid expansion title");
            for (auto c : name) require(c >= 32 && c != 127, "Invalid expansion title");
            const auto& files = props["files"].getDynamicObject()->getProperties();
            std::set<String> portable;
            for (int i = 0; i < files.size(); ++i) {
                const auto key = files.getName(i).toString();
                const auto& value = files.getValueAt(i);
                const auto digest = value.toString();
                require(safeRelative(key) && portable.insert(key.toLowerCase()).second
                        && (key.endsWithIgnoreCase(".sfz") || audioName(key)) && value.isString()
                        && digest.length() == 64 && digest.containsOnly("0123456789abcdef"),
                        "Invalid expansion asset declaration");
                hashes.emplace(key, digest);
            }
            for (const auto& element : *props["instruments"].getArray()) {
                const auto key = element.toString();
                require(element.isString() && key.endsWithIgnoreCase(".sfz") && hashes.count(key)
                        && !instruments.contains(key), "Invalid expansion instrument");
                instruments.add(key);
            }
            require(!instruments.isEmpty(), "Empty expansion");
        }
    };
    struct Bank { const Pack& pack; String entry; };
    struct Stamp {
        std::uint64_t size, identity, volume, modified, changed;
        bool operator==(const Stamp& b) const {
            return size==b.size && identity==b.identity && volume==b.volume && modified==b.modified && changed==b.changed;
        }
        static std::optional<Stamp> read(const Path& path) {
            if (!directPath(path)) return {};
           #if JUCE_WINDOWS
            const auto handle = CreateFileW(path.c_str(), FILE_READ_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                    nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
            if (handle == INVALID_HANDLE_VALUE) return {};
            const juce::ScopeGuard close{[handle]{ CloseHandle(handle); }};
            BY_HANDLE_FILE_INFORMATION info{};
            FILE_BASIC_INFO basic{};
            if (!GetFileInformationByHandle(handle,&info) || !GetFileInformationByHandleEx(handle, FileBasicInfo,&basic,sizeof(basic))
                || (info.dwFileAttributes & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))) return {};
            return Stamp{(std::uint64_t(info.nFileSizeHigh)<<32) | info.nFileSizeLow,
                         (std::uint64_t(info.nFileIndexHigh)<<32) | info.nFileIndexLow, info.dwVolumeSerialNumber,
                         std::uint64_t(basic.LastWriteTime.QuadPart),std::uint64_t(basic.ChangeTime.QuadPart)};
           #else
            struct stat info{};
            if (::lstat(path.c_str(), &info) != 0 || !S_ISREG(info.st_mode)) return {};
            const auto ns=[](const timespec& t){ return std::uint64_t(t.tv_sec)*1000000000 + std::uint64_t(t.tv_nsec); };
           #if JUCE_MAC
            const auto m=ns(info.st_mtimespec), c=ns(info.st_ctimespec);
           #else
            const auto m=ns(info.st_mtim), c=ns(info.st_ctim);
           #endif
            return Stamp{std::uint64_t(info.st_size),std::uint64_t(info.st_ino),std::uint64_t(info.st_dev),m,c};
           #endif
        }
    };

public:
    class Snapshot {
        std::map<String, Pack> packs;
        std::map<String, Bank> banks;
        juce::StringArray catalogue;
        mutable std::mutex mutex;
        mutable std::map<Path, Stamp> verified;
        const Bank& bank(const String& id) const {
            const auto it = banks.find(id);
            if (it == banks.end()) throw std::runtime_error("Expansion instrument is not installed");
            return it->second;
        }
    public:
        explicit Snapshot(const File& folder) {
            const auto root = native(folder);
            if (!directPath(root)) return;
            std::error_code error;
            std::filesystem::directory_iterator it(root, std::filesystem::directory_options::skip_permission_denied,error), end;
            for (; !error && it != end; it.increment(error)) {
                if (!it->is_directory(error)) { error.clear(); continue; }
                try {
                    const auto id = utf8(it->path().filename());
                    packs.try_emplace(id, it->path());
                } catch (const std::exception&) {
                    // One incomplete installation must not hide other libraries.
                }
            }
            for (const auto& item : packs) {
                const auto& pack = item.second;
                for (const auto& entry : pack.instruments) {
                    const auto id = "pack:" + pack.id + "/" + entry;
                    banks.emplace(id, Bank{pack, entry});
                    catalogue.add(id);
                }
            }
        }
        const juce::StringArray& ids() const { return catalogue; }
        bool contains(const String& id) const { return banks.count(id) != 0; }
        String label(const String& id) const { return bank(id).entry.fromLastOccurrenceOf("/", false, false).dropLastCharacters(4); }
        String libraryName(const String& id) const { return bank(id).pack.name; }
        std::string sourceFor(const String& id) const {
            const auto& b = bank(id);
            const auto text = boundedRead(b.pack.content/std::filesystem::u8path(b.entry.toStdString()),16000000);
            require(juce::SHA256(text).toHexString() == b.pack.hashes.at(b.entry), "Expansion mapping does not match its signed manifest");
            return {static_cast<const char*>(text.getData()), text.getSize()};
        }
        File sampleFor(const String& id, const String& reference) const {
            const auto& b = bank(id);
            const auto ref = reference.replaceCharacter('\\','/');
            require(ref.isNotEmpty() && !ref.startsWithChar('/') && !ref.containsChar(':'), "Invalid expansion sample reference");
            const auto location = (std::filesystem::u8path(b.entry.toStdString()).parent_path()
                                  /std::filesystem::u8path(ref.toStdString())).lexically_normal();
            const auto key = utf8(location);
            const auto hash = b.pack.hashes.find(key);
            require(safeRelative(key) && audioName(key) && hash != b.pack.hashes.end(), "Unlisted expansion sample");
            const auto path = b.pack.content/location;
            const auto file = asFile(path);
            const auto before = Stamp::read(path);
            require(before.has_value(), "Expansion sample missing");
            {
                const std::lock_guard<std::mutex> lock(mutex);
                const auto known = verified.find(path);
                if (known != verified.end() && known->second == *before) return file;
            }
            // Only bank loaders reach the hash operation. Cache and waveform workers
            // recheck identity and change time before reopening a verified sample.
            juce::FileInputStream input(file);
            require(input.openedOk() && juce::SHA256(input).toHexString() == hash->second,
                    "Expansion sample does not match its signed manifest");
            const auto after = Stamp::read(path);
            require(after && *before == *after, "Expansion sample changed during validation");
            const std::lock_guard<std::mutex> lock(mutex);
            verified.insert_or_assign(path, *after);
            return file;
        }
        bool isInstalledAsset(const File& file) const {
            const auto path = native(file);
            Stamp saved{};
            {
                const std::lock_guard<std::mutex> lock(mutex);
                const auto found = verified.find(path);
                if (found == verified.end()) return false;
                saved = found->second;
            }
            const auto current = Stamp::read(path);
            return current && *current == saved;
        }
    };
    static bool isBankId(const String& id) {
        if (!id.startsWith("pack:")) return false;
        const auto key = id.substring(5);
        const int slash = key.indexOfChar('/');
        if (slash < 1 || !safeSlug(key.substring(0, slash))) return false;
        const auto entry = key.substring(slash + 1);
        return entry.endsWithIgnoreCase(".sfz") && safeRelative(entry);
    }
    static File rootDirectory() {
        auto root = File::getSpecialLocation(File::commonApplicationDataDirectory);
       #if JUCE_MAC
        root = root.getChildFile("Application Support");
       #endif
        return root.getChildFile("Liberty Music Software/Liberty SFZ Reborn/Libraries");
    }
    static const Snapshot& installed() {
        static const Snapshot result(rootDirectory());
        return result;
    }
    static const juce::StringArray& ids() { return installed().ids(); }
    static bool contains(const String& id) { return installed().contains(id); }
    static String label(const String& id) { return installed().label(id); }
    static String libraryName(const String& id) { return installed().libraryName(id); }
    static std::string sourceFor(const String& id) { return installed().sourceFor(id); }
    static File sampleFor(const String& id, const String& ref) { return installed().sampleFor(id,ref); }
    static bool isInstalledAsset(const File& file) { return installed().isInstalledAsset(file); }
};
}
