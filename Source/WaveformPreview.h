#pragma once
#include "Bank.h"
#include <juce_audio_formats/juce_audio_formats.h>
#include <list>
#if REBORN_FACTORY_ONLY
#include "FactoryContent.h"
#include "ExpansionContent.h"
#endif

namespace reborn {
// Entries are selected on the message thread. A disk job owns its decoder and
// publishes immutable peaks only after the entire selected region is available.
class WaveformPreview {
public:
    static constexpr int columns = 238;
    enum class Status { reading, ready, unavailable };
    struct Data {
        std::array<float, columns> peaks{};
        std::atomic<Status> status{Status::reading};
        std::atomic<int> percent{0};
        std::atomic<bool> cancelled{false};
    };

    const Data& select(std::uint64_t revision, int sampleId, const Sample& sample, FrameRange range) {
        if (revision != bankRevision) {
            discardPending();
            cache.clear();
            bankRevision = revision;
        }
        auto matches = [&](const Entry& entry) {
            return entry.sample == sampleId && entry.range.first == range.first && entry.range.limit == range.limit;
        };
        if (!cache.empty() && matches(cache.front())) return *cache.front().data;
        discardPending();
        const auto found = std::find_if(cache.begin(), cache.end(), matches);
        if (found != cache.end()) {
            cache.splice(cache.begin(), cache, found);
            return *cache.front().data;
        }
        auto data = std::make_shared<Data>();
        cache.push_front({sampleId, range, data});
        if (cache.size() > 12) cache.pop_back();
        if (range.length() < 2) {
            data->status = Status::unavailable;
        } else if (sample.file < 0) {
            addPeaks(*data, range, range.first, range.length(), sample.l.data()+range.first,
                     sample.r.empty() ? nullptr : sample.r.data()+range.first);
            data->status = Status::ready;
        } else {
            const auto path = juce::String::fromUTF8(sample.streamPath.c_str());
            worker.addJob([path, range, data] {
                if (!data->cancelled.load()) {
                    data->status.store(readFile(path,range,*data) ? Status::ready : Status::unavailable,
                                       std::memory_order_release);
                }
            });
        }
        return *data;
    }

    ~WaveformPreview() { discardPending(); worker.removeAllJobs(true,-1); }

private:
    struct Entry { int sample; FrameRange range; std::shared_ptr<Data> data; };
    std::uint64_t bankRevision = 0;
    std::list<Entry> cache;
    juce::ThreadPool worker{1};

    void discardPending() {
        if (!cache.empty() && cache.front().data->status.load() != Status::ready) {
            cache.front().data->cancelled = true;
            cache.pop_front();
        }
    }

    static void addPeaks(Data& data, FrameRange range, int first, int count,
                         const float* left, const float* right) {
        const auto boundary = [range](int column) {
            return range.first + int(std::int64_t(column) * range.length() / columns);
        };
        for (int i=0; i<columns; ++i) {
            const int binStart = boundary(i);
            const int lo = std::max(first, binStart);
            const int hi = std::min(first+count, std::max(binStart+1, boundary(i+1)));
            if (lo >= hi) continue;
            float peak = data.peaks[i];
            for (int j=lo-first; j<hi-first; ++j) {
                peak = std::max(peak, std::abs(left[j]));
                if (right) peak = std::max(peak, std::abs(right[j]));
            }
            data.peaks[i] = peak;
        }
    }

    static bool readFile(const juce::String& path, FrameRange range, Data& data) {
        if (path.isEmpty()) return false;
        const juce::File file(path);
       #if REBORN_FACTORY_ONLY
        if (!FactoryContent::isExtractedAsset(file) && !ExpansionContent::isInstalledAsset(file)) return false;
       #endif
        juce::AudioFormatManager formats;
        formats.registerBasicFormats();
        std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
        if (!reader || reader->lengthInSamples < range.limit) return false;
        const int channels = reader->numChannels > 1 ? 2 : 1;
        juce::AudioBuffer<float> buffer(channels,16384);
        for (int pos=range.first; pos<range.limit;) {
            if (data.cancelled.load(std::memory_order_relaxed)) return false;
            const int count = std::min(buffer.getNumSamples(), range.limit-pos);
            if (!reader->read(&buffer,0,count,pos,true,true)) return false;
            addPeaks(data,range,pos,count,buffer.getReadPointer(0),
                     channels == 2 ? buffer.getReadPointer(1) : nullptr);
            pos += count;
            data.percent.store(int(std::int64_t(pos-range.first)*100/range.length()),std::memory_order_relaxed);
        }
        return true;
    }
};
}
