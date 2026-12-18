#include "LibraryManagement.h"
#include "ExpansionContent.h"
#include "LibraryNative.h"
#include <filesystem>
#include <set>

namespace reborn {
namespace fs = std::filesystem;

std::vector<LibraryManagement::Library> LibraryManagement::libraries() {
    const auto catalogue = ExpansionContent::installed();
    std::vector<Library> result;
    result.reserve(catalogue->packs.size());
    for (const auto& pair : catalogue->packs) {
        const auto& pack = pair.second;
        result.push_back({pack.id, pack.name, ExpansionContent::asFile(pack.content.parent_path()), pack.manifestDigest});
    }
    return result;
}

juce::Result LibraryManagement::remove(const Library& selection, bool french) {
    auto fail = [french](const char* fr, const char* en) {
        return juce::Result::fail(juce::String::fromUTF8(french ? fr : en));
    };
    const auto changed = [&] {
        return fail("Cette librairie a changé. Actualise les librairies et sélectionne-la à nouveau.",
                    "This library changed. Refresh the libraries and select it again.");
    };
    if (!ExpansionContent::safeSlug(selection.id)) return changed();
    const auto catalogue=ExpansionContent::installed();
    const auto visible=catalogue->packs.find(selection.id);
    if (visible==catalogue->packs.end() || visible->second.manifestDigest!=selection.manifestDigest) return changed();
    const auto folder=ExpansionContent::asFile(visible->second.content.parent_path());
    const auto internal=ExpansionContent::rootDirectory();
    const auto external=ExpansionContent::externalDirectory();
    if (folder.getFullPathName()!=selection.directory.getFullPathName()
        || (folder.getParentDirectory()!=internal
            && (external==juce::File{} || folder.getParentDirectory()!=external))) return changed();

    try {
        const auto base = ExpansionContent::native(folder);
        // Only a signed pack still matching the item the user confirmed may enter the Trash.
        const ExpansionContent::Pack pack(base);
        if (pack.manifestDigest != selection.manifestDigest || pack.name != selection.name) return changed();

        // Finder can report canonically equivalent spellings for accented paths.
        auto inventoryName = [](const fs::path& relative) {
            auto name = ExpansionContent::utf8(relative);
           #if JUCE_MAC
            return name.convertToPrecomposedUnicode();
           #elif JUCE_WINDOWS
            return name.toLowerCase();
           #else
            return name;
           #endif
        };
        std::set<juce::String> expectedFiles {"manifest.json"};
        std::set<juce::String> expectedFolders {inventoryName("Content")};
        if (fs::exists(base / "manifest.sig")) expectedFiles.emplace("manifest.sig");
        for (const auto& asset : pack.hashes) {
            const auto path = fs::path("Content") / fs::u8path(asset.first.toStdString());
            if (!expectedFiles.insert(inventoryName(path)).second) return changed();
            for (auto parent = path.parent_path(); !parent.empty(); parent = parent.parent_path())
                expectedFolders.insert(inventoryName(parent));
        }

        const auto incomplete = [&] {
            return fail("La librairie est incomplète ou contient un lien. Vérifie son installation.",
                        "The library is incomplete or contains a link. Check its installation.");
        };
        for (const auto& entry : fs::recursive_directory_iterator(base)) {
            if (!ExpansionContent::directPath(entry.path())) return incomplete();
            const auto name = inventoryName(entry.path().lexically_relative(base));
            bool expected = false;
            if (entry.is_directory()) {
                expected = expectedFolders.erase(name) == 1;
            } else if (entry.is_regular_file()) {
                // Finder writes this metadata when displaying a folder.
                expected = entry.path().filename() == ".DS_Store" || expectedFiles.erase(name) == 1;
            } else {
                return incomplete();
            }
            if (!expected)
                return fail("Ce dossier contient des éléments en plus de la librairie. Déplace-les avant de réessayer.",
                            "This folder contains items in addition to the library. Move them before trying again.");
        }
        if (!expectedFiles.empty() || !expectedFolders.empty()) return incomplete();

        return trashLibraryFolder(folder, french);
    } catch (const std::exception&) {
        return changed();
    }
}
}
