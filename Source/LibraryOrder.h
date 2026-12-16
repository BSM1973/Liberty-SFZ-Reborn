#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <map>
#include <memory>
#include <mutex>
#include <set>

namespace reborn {
// Only verified catalogue entries are arranged here. The preferences contain pack IDs,
// never instrument paths, and cannot add an instrument to the reader.
class LibraryOrder {
    using String = juce::String;
    using List = juce::StringArray;

    static String packId(const String& instrument) {
        return instrument.substring(5).upToFirstOccurrenceOf("/", false, false);
    }

    static juce::File preferenceFile() {
        auto folder = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory);
       #if JUCE_MAC
        folder = folder.getChildFile("Application Support");
       #endif
        return folder.getChildFile("Liberty Music Software/Liberty SFZ Reborn/LibraryOrder.txt");
    }

    static std::shared_ptr<const List>& cached() {
        static std::shared_ptr<const List> order = std::make_shared<List>();
        return order;
    }

    static bool save(const juce::File& file, const List& order) {
        if (file.getParentDirectory().createDirectory().failed()) return false;
        const auto text = order.joinIntoString("\n") + "\n";
        const auto size = text.getNumBytesAsUTF8();
        juce::TemporaryFile temp(file, juce::TemporaryFile::useHiddenFile);
        return temp.getFile().appendData(text.toRawUTF8(), size)
            && temp.getFile().getSize() == static_cast<juce::int64>(size)
            && temp.overwriteTargetFileWithTemporary();
    }

    // Merge against the latest preferences while holding the cross-process lock:
    // a second DAW may have changed them since this instance opened.
    static bool update(const List& instruments, const String& moving, int direction) {
        static std::mutex writers;
        const std::lock_guard<std::mutex> guard(writers);
        const auto file = preferenceFile();
        juce::InterProcessLock lock("LibertySFZRebornOrder-" + String::toHexString(file.getFullPathName().hashCode64()));
        if (!lock.enter(300)) return false;
        const juce::ScopeGuard unlock{[&] { lock.exit(); }};

        List order;
        if (file.exists()) {
            juce::FileInputStream input(file);
            if (!input.openedOk()) return false;
            order = List::fromLines(input.readEntireStreamAsString());
            order.removeEmptyStrings(); order.removeDuplicates(false);
        }
        const auto previous = order;
        std::set<String> present;
        for (const auto& entry : instruments) {
            const auto group = packId(entry);
            if (present.insert(group).second) order.addIfNotAlreadyThere(group);
        }
        if (direction != 0) {
            if ((direction != -1 && direction != 1) || !present.count(moving)) return false;
            const int from = order.indexOf(moving);
            int to = from + direction;
            while (juce::isPositiveAndBelow(to, order.size()) && !present.count(order[to]))
                to += direction;
            if (!juce::isPositiveAndBelow(to, order.size())) return false;
            const auto other = order[to];
            order.set(to, moving);
            order.set(from, other);
        }
        const bool persisted = order == previous || save(file, order);
        if (!persisted && direction != 0) return false;
        // A read-only profile can still apply an existing order and show newly installed packs.
        std::shared_ptr<const List> next = std::make_shared<List>(std::move(order));
        std::atomic_store(&cached(), std::move(next));
        return true;
    }

public:
    static void rememberInstalled(const List& instruments) { update(instruments, {}, 0); }
    static bool move(const List& instruments, const String& id, int direction) {
        return direction != 0 && update(instruments, id, direction);
    }

    static List arrange(const List& instruments) {
        const auto preference = std::atomic_load(&cached());
        if (preference->isEmpty()) return instruments;
        std::map<String, List> groups;
        for (const auto& entry : instruments) groups[packId(entry)].add(entry);
        List result;
        for (const auto& id : *preference) {
            const auto found = groups.find(id);
            if (found != groups.end()) {
                result.addArray(found->second);
                groups.erase(found);
            }
        }
        // Unrecorded packs retain the default catalogue's deterministic ID order.
        for (const auto& group : groups) result.addArray(group.second);
        return result;
    }
};
}
