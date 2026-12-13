#pragma once
#include <juce_dsp/juce_dsp.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>

namespace reborn {
class SpectrumTap {
public:
    static constexpr int order = 11;
    static constexpr int length = 1 << order;
    using Channel = std::array<float, length>;
private:
    enum State { idle, wanted, ready, reading };
    std::atomic<int> state{idle};
    std::array<Channel, 2> frame{};
    int written = 0;
    double inputRate = 44100, frameRate = 44100;
public:
    void prepare(double rate) { inputRate = rate; written = 0; }

    // Only the audio thread touches written. Once published, the frame is read-only
    // until the consumer explicitly asks for another window.
    void push(const float* left, const float* right, int count) {
        if (state.load(std::memory_order_acquire) != wanted) return;
        const int take = std::min(count, length - written);
        std::copy_n(left, take, frame[0].begin() + written);
        std::copy_n(right, take, frame[1].begin() + written);
        written += take;
        if (written == length) {
            written = 0;
            frameRate = inputRate;
            state.store(ready, std::memory_order_release);
        }
    }
    template<class Read> bool next(Read&& read) {
        int expected = ready;
        if (state.compare_exchange_strong(expected, reading, std::memory_order_acquire)) {
            read(frame, frameRate);
            state.store(wanted, std::memory_order_release);
            return true;
        }
        expected = idle;
        state.compare_exchange_strong(expected, wanted, std::memory_order_release);
        return false;
    }
};

// The message thread performs both FFTs. Taking the stronger channel per bin
// keeps wide and opposite-polarity samples visible.
class SpectrumView {
    juce::dsp::FFT fft{SpectrumTap::order};
    std::array<float, SpectrumTap::length * 2> work{};
    SpectrumTap::Channel window{};
    std::array<float, SpectrumTap::length / 2 + 1> peaks{};
    float scale = 1;
    double lastFrameMs = 0;
public:
    static constexpr int bands = 96;
    std::array<float, bands> levels{};
    double rate = 44100;
    SpectrumView() {
        float sum = 0;
        for (size_t i = 0; i < window.size(); ++i) {
            window[i] = float(.5 - .5 * std::cos(6.283185307179586 * i / window.size()));
            sum += window[i];
        }
        scale = 2 / sum;
        levels.fill(-72);
    }
    double upperHz() const { return std::min(20000., rate * .5); }
    double frequency(double x) const { return 30 * std::pow(upperHz() / 30, x); }
    double fraction(double hz) const { return std::log(hz / 30) / std::log(upperHz() / 30); }
    void update(SpectrumTap& tap, double nowMs) {
        const bool received = tap.next([&](const auto& frame, double sampleRate) {
            rate = sampleRate;
            peaks.fill(0);
            for (const auto& channel : frame) {
                for (size_t i = 0; i < window.size(); ++i) work[i] = window[i] * channel[i];
                std::fill(work.begin() + window.size(), work.end(), 0.f);
                fft.performFrequencyOnlyForwardTransform(work.data(), true);
                for (size_t k = 1; k < peaks.size(); ++k) peaks[k] = std::max(peaks[k], work[k]);
            }
            const auto bin = [&](double f) {
                return std::clamp(int(std::lround(f * window.size() / rate)), 1, int(peaks.size()) - 1);
            };
            for (int i = 0; i < bands; ++i) {
                const int lo = bin(frequency(double(i) / bands));
                const int hi = bin(frequency(double(i + 1) / bands));
                const float amplitude = *std::max_element(peaks.begin() + lo, peaks.begin() + hi + 1) * scale;
                levels[i] = std::clamp(20 * std::log10(std::max(.0001f, amplitude)), -72.f, 0.f);
            }
            lastFrameMs = nowMs;
        });
        if (!received && nowMs - lastFrameMs > 250)
            for (auto& level : levels) level = std::max(-72.f, level - 3.f);
    }
};
}
