#pragma once
#include "ExpansionTrust.h"
#include "LibraryOrder.h"
#include "LibraryLocation.h"
#include <juce_cryptography/juce_cryptography.h>
#include <atomic>
#include <filesystem>
#include <memory>
#include <fstream>
#include <map>
#include <mutex>
#include <optional>
#include <set>
#include <stdexcept>

namespace reborn {
class LibraryManagement;
class ExpansionContent {
    friend class LibraryManagement;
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
    static bool directPath(Path path);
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

    struct Unauthorised : std::exception {};

    struct Pack {
        Path content;
        String id, name, manifestDigest;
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
            if (!ExpansionTrust::accepts(id, manifest, signature)) throw Unauthorised{};
            manifestDigest = juce::SHA256(manifest).toHexString();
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
        static std::optional<Stamp> read(const Path& path);
    };

    struct VerifiedFile { Stamp stamp; String digest; };
    struct VerificationCache {
        std::mutex mutex;
        std::map<Path, VerifiedFile> files;
    };

public:
    class Snapshot {
        friend class LibraryManagement;
        std::map<String, Pack> packs;
        std::map<String, Bank> banks;
        juce::StringArray catalogue;
        std::shared_ptr<VerificationCache> cache;
        juce::StringArray libraryNames, denied, incomplete, duplicatePacks;
        bool readError = false, externalUnavailable = false;
        File externalFolder;
        // Only direct, signature-verified pack roots enter this catalogue.
        bool scanRoot(const File& folder, bool optional) {
            if (folder == File{}) return true;
            if (!folder.isDirectory()) return !optional && !folder.exists();
            const auto root=native(folder);
            if (!directPath(root)) return false;
            std::map<String, Pack> found;
            std::error_code error;
            std::filesystem::directory_iterator it(root,std::filesystem::directory_options::none,error),end;
            for (; !error && it!=end; it.increment(error)) {
                if (!it->is_directory(error)) {
                    if (error) return false;
                    continue;
                }
                const auto id=utf8(it->path().filename());
                // A drive can host unrelated folders. Only candidates declaring a pack
                // are considered; a malformed manifest still produces a warning.
                if (optional && !std::filesystem::exists(it->path()/"manifest.json",error)) {
                    if (error) return false;
                    continue;
                }
                try { found.try_emplace(id,it->path()); }
                catch (const Unauthorised&) { denied.addIfNotAlreadyThere(id); }
                catch (const std::exception&) { incomplete.addIfNotAlreadyThere(id); }
            }
            if (error) return false;
            for (const auto& pair:found)
                if (packs.count(pair.first)) duplicatePacks.addIfNotAlreadyThere(pair.first);
            packs.merge(found); // The standard installation wins duplicate IDs.
            return true;
        }
        const Bank& bank(const String& id) const {
            const auto it = banks.find(id);
            if (it == banks.end()) throw std::runtime_error("Expansion instrument is not installed");
            return it->second;
        }
    public:
        Snapshot(const File& folder,const File& external)
            : Snapshot(folder,std::make_shared<VerificationCache>(),external) {}
        explicit Snapshot(const File& folder, std::shared_ptr<VerificationCache> verification = std::make_shared<VerificationCache>(),
                          const File& external = {})
            : cache(std::move(verification)), externalFolder(external) {
            readError=!scanRoot(folder,false);
            if (external!=File{} && external!=folder)
                externalUnavailable=!scanRoot(external,true);
            for (const auto& item : packs) {
                const auto& pack = item.second;
                libraryNames.add(pack.name);
                for (const auto& entry : pack.instruments) {
                    const auto id = "pack:" + pack.id + "/" + entry;
                    banks.emplace(id, Bank{pack, entry});
                    catalogue.add(id);
                }
            }
        }
        const juce::StringArray& acceptedLibraries() const { return libraryNames; }
        const juce::StringArray& untrustedLibraries() const { return denied; }
        const juce::StringArray& invalidLibraries() const { return incomplete; }
        bool hasStockGlassStudio() const {
            const auto pack=packs.find("glass-studio");
            return pack!=packs.end() && pack->second.manifestDigest==ExpansionTrust::demoDigest;
        }
        bool scanFailed() const { return readError; }
        bool externalOffline() const { return externalUnavailable; }
        const File& configuredExternalFolder() const { return externalFolder; }
        const juce::StringArray& duplicateLibraries() const { return duplicatePacks; }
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
                const std::lock_guard<std::mutex> lock(cache->mutex);
                const auto known = cache->files.find(path);
                if (known != cache->files.end() && known->second.stamp == *before && known->second.digest == hash->second) return file;
            }
            // Only bank loaders reach the hash operation. Cache and waveform workers
            // recheck identity and change time before reopening a verified sample.
            juce::FileInputStream input(file);
            require(input.openedOk() && juce::SHA256(input).toHexString() == hash->second,
                    "Expansion sample does not match its signed manifest");
            const auto after = Stamp::read(path);
            require(after && *before == *after, "Expansion sample changed during validation");
            const std::lock_guard<std::mutex> lock(cache->mutex);
            cache->files.insert_or_assign(path, VerifiedFile{*after, hash->second});
            return file;
        }
        bool isInstalledAsset(const File& file) const {
            const auto path = native(file);
            Stamp saved{};
            {
                const std::lock_guard<std::mutex> lock(cache->mutex);
                const auto found = cache->files.find(path);
                if (found == cache->files.end()) return false;
                saved = found->second.stamp;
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
    static File externalDirectory() { return LibraryLocation::external(); }
    static bool setExternalDirectory(const File& folder) {
        const auto internal=rootDirectory();
        if (folder!=File{} && (!folder.isDirectory() || !directPath(native(folder))
                || folder==internal || folder.isAChildOf(internal) || internal.isAChildOf(folder))) return false;
        return LibraryLocation::save(folder);
    }
private:
    // Open voices keep streaming previously verified, unchanged files across a catalogue refresh.
    static std::shared_ptr<VerificationCache> sharedVerification() {
        static auto cache = std::make_shared<VerificationCache>();
        return cache;
    }
    static std::shared_ptr<const Snapshot> scanInstalled() {
        auto snapshot = std::make_shared<Snapshot>(rootDirectory(), sharedVerification(), externalDirectory());
        if (!snapshot->scanFailed()) LibraryOrder::rememberInstalled(snapshot->ids());
        return snapshot;
    }
    static std::shared_ptr<const Snapshot>& activeCatalogue() {
        static std::shared_ptr<const Snapshot> snapshot = scanInstalled();
        return snapshot;
    }
public:
    static std::shared_ptr<const Snapshot> installed() { return std::atomic_load(&activeCatalogue()); }
    static std::shared_ptr<const Snapshot> refresh() {
        static std::mutex refreshMutex;
        const std::lock_guard<std::mutex> lock(refreshMutex);
        auto& current = activeCatalogue();
        auto next = scanInstalled();
        if (!next->scanFailed()) std::atomic_store(&current, next);
        return next;
    }
    static juce::StringArray ids() { return installed()->ids(); }
    static bool contains(const String& id) { return installed()->contains(id); }
    static String label(const String& id) { return id.fromLastOccurrenceOf("/", false, false).dropLastCharacters(4); }
    static String libraryName(const String& id) {
        const auto snapshot = installed();
        return snapshot->contains(id) ? snapshot->libraryName(id) : id.substring(5).upToFirstOccurrenceOf("/", false, false);
    }
    static std::string sourceFor(const String& id) { return installed()->sourceFor(id); }
    static File sampleFor(const String& id, const String& ref) { return installed()->sampleFor(id,ref); }
    static bool isInstalledAsset(const File& file) { return installed()->isInstalledAsset(file); }
};
}
