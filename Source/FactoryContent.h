#pragma once
#include <juce_core/juce_core.h>
#include "RebornFactoryData.h"
#include <filesystem>
#include <map>
#include <mutex>
#include <stdexcept>
#if ! JUCE_WINDOWS
 #include <sys/stat.h>
#endif

namespace reborn {
class FactoryContent {
    using Path = std::filesystem::path;
    static Path native(const juce::File& file) {
        return std::filesystem::u8path(file.getFullPathName().toStdString());
    }
    static juce::String relativeName(const juce::String& id) {
        if (!contains(id)) throw std::runtime_error("Unknown factory bank");
        return id.substring(8);
    }

    // One cache per loaded plug-in module. Its lifetime also covers stream
    // workers of every instance. Only the files a bank needs are materialised.
    struct Store {
        juce::MemoryInputStream input{FactoryData::factory_zip, FactoryData::factory_zipSize, false};
        juce::ZipFile zip{input};
        std::mutex mutex;
        Path root;
        struct Stamp {
            std::uintmax_t size;
            std::filesystem::file_time_type modified;
        };
        std::map<Path, Stamp> extracted;

        ~Store() {
            if (!root.empty()) {
                std::error_code error;
                std::filesystem::remove_all(root, error);
            }
        }
        void ensureRoot() {
            if (!root.empty()) return;
            const auto temp = std::filesystem::canonical(native(juce::File::getSpecialLocation(juce::File::tempDirectory)));
            const auto dest = temp / ("Liberty-SFZ-" + juce::Uuid().toString().toStdString());
           #if JUCE_WINDOWS
            const bool created = std::filesystem::create_directory(dest);
           #else
            const bool created = ::mkdir(dest.c_str(), 0700) == 0;
           #endif
            if (!created) throw std::runtime_error("Cannot create private factory cache");
            root = dest;
        }
        int index(const juce::String& name) const {
            const int i = zip.getIndexOfFileName(name);
            const auto* entry = i < 0 ? nullptr : zip.getEntry(i);
            if (!entry || entry->filename != name) throw std::runtime_error("Asset absent from factory catalogue");
            return i;
        }
        bool valid(const Path& path) const {
            const auto record = extracted.find(path);
            if (record == extracted.end()) return false;
            std::error_code error;
            if (std::filesystem::canonical(path, error) != path || error) return false;
            const auto size = std::filesystem::file_size(path, error);
            if (error || size != record->second.size) return false;
            const auto modified = std::filesystem::last_write_time(path, error);
            return !error && modified == record->second.modified;
        }
        juce::File extract(const juce::String& name) {
            const auto i = index(name);
            ensureRoot();
            const auto dest = root / std::filesystem::u8path(name.toStdString());
            const juce::File file(juce::String::fromUTF8(dest.u8string().c_str()));
            if (valid(dest)) return file;
            // Never reopen an edited file, or follow a replaced cache folder.
            if (extracted.count(dest) || std::filesystem::exists(dest) || std::filesystem::is_symlink(dest)
                || std::filesystem::weakly_canonical(dest.parent_path()) != dest.parent_path())
                throw std::runtime_error("Factory cache has changed");
            std::filesystem::create_directories(dest.parent_path());
            std::unique_ptr<juce::InputStream> source(zip.createStreamForEntry(i));
            if (!source) throw std::runtime_error("Cannot unpack factory asset");
            bool finished = false;
            const juce::ScopeGuard cleanup{[&]{ if (!finished) file.deleteFile(); }};
            {
                juce::FileOutputStream output(file);
                if (!output.openedOk()) throw std::runtime_error("Cannot open factory cache");
                const auto written = output.writeFromInputStream(*source, -1);
                output.flush();
                if (written != zip.getEntry(i)->uncompressedSize || output.getStatus().failed())
                    throw std::runtime_error("Incomplete factory asset");
            }
            extracted.emplace(dest, Stamp{std::filesystem::file_size(dest),std::filesystem::last_write_time(dest)});
            finished = true;
            return file;
        }
    };
    static Store& store() {
        static Store content;
        return content;
    }
public:
    static const juce::StringArray& ids() {
        static const auto list=[] {
            juce::StringArray result;
            const auto text=juce::String::fromUTF8(FactoryData::entries_txt,FactoryData::entries_txtSize);
            for (const auto& entry : juce::StringArray::fromLines(text))
                if (entry.isNotEmpty()) result.add("factory:" + entry);
            return result;
        }();
        return list;
    }
    static bool contains(const juce::String& id) { return ids().contains(id); }
    static juce::String label(const juce::String& id) {
        return relativeName(id).fromLastOccurrenceOf("/",false,false).dropLastCharacters(4);
    }
    static std::string sourceFor(const juce::String& id) {
        const auto name=relativeName(id);
        auto& archive=store();
        const std::lock_guard<std::mutex> lock(archive.mutex);
        const int i=archive.index(name);
        std::unique_ptr<juce::InputStream> stream(archive.zip.createStreamForEntry(i));
        if (!stream) throw std::runtime_error("Cannot read factory mapping");
        juce::MemoryBlock text;
        stream->readIntoMemoryBlock(text);
        if (static_cast<juce::int64>(text.getSize()) != archive.zip.getEntry(i)->uncompressedSize)
            throw std::runtime_error("Incomplete factory mapping");
        return {static_cast<const char*>(text.getData()),text.getSize()};
    }
    static juce::File sampleFor(const juce::String& id, const juce::String& reference) {
        const auto bank=std::filesystem::u8path(relativeName(id).toStdString());
        const auto ref=reference.replaceCharacter('\\','/');
        if (ref.isEmpty() || ref.startsWithChar('/') || ref.containsChar(':'))
            throw std::runtime_error("Invalid factory sample path");
        const auto relative=(bank.parent_path()/std::filesystem::u8path(ref.toStdString())).lexically_normal();
        if (relative.empty() || relative.has_root_path() || *relative.begin()=="..")
            throw std::runtime_error("Sample outside factory catalogue");
        const auto name=juce::String::fromUTF8(relative.generic_u8string().c_str());
        if (name.endsWithIgnoreCase(".sfz")) throw std::runtime_error("Expected a factory sample");
        auto& archive=store();
        const std::lock_guard<std::mutex> lock(archive.mutex);
        return archive.extract(name);
    }
    static bool isExtractedAsset(const juce::File& file) {
        auto& archive=store();
        const std::lock_guard<std::mutex> lock(archive.mutex);
        return !file.hasFileExtension("sfz") && archive.valid(native(file));
    }
};
}
