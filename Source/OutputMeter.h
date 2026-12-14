#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace reborn {
class OutputMeter {
    using Clock = std::chrono::steady_clock;
    static constexpr double dbPerSecond = 30.;
    static constexpr double floor = 0.00001; // -100 dBFS
    double sampleRate = 44100;
    double release = std::pow(10., -dbPerSecond / (20. * sampleRate));
    std::array<double, 2> levels{};
    std::int64_t deadline = 0;

    static_assert(std::atomic<float>::is_always_lock_free);
    static_assert(std::atomic<std::int64_t>::is_always_lock_free);
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    std::atomic<float> left{0.f}, right{0.f};
    std::atomic<std::int64_t> publishedDeadline{0};
    std::atomic<unsigned> revision{0};

    static std::int64_t nowMs() {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            Clock::now().time_since_epoch()).count();
    }

    static double idleGain(std::int64_t now, std::int64_t due) {
        if (now <= due) return 1.;
        const auto elapsed = now - due;
        if (elapsed >= 4000) return 0.;
        return std::pow(10., -dbPerSecond * double(elapsed) / 20000.);
    }

    // Only the audio/lifecycle thread publishes. A UI read spanning a
    // publication retries, so both channels and the deadline share one frame.
    void publish() {
        revision.fetch_add(1);
        left.store(float(levels[0]));
        right.store(float(levels[1]));
        publishedDeadline.store(deadline);
        revision.fetch_add(1);
    }

public:
    void prepare(double rate) {
        sampleRate = rate > 0 && std::isfinite(rate) ? rate : 44100.;
        release = std::pow(10., -dbPerSecond / (20. * sampleRate));
        reset();
    }

    void reset() {
        levels = {};
        deadline = 0;
        publish();
    }

    // Also locate the last sample at or above -60 dBFS for the activity light.
    int push(const float* l, const float* r, int frames) {
        if (frames <= 0) return -1;
        int lastActive = -1;
        const auto now = nowMs();
        const auto gap = idleGain(now, deadline);
        double a = levels[0] * gap, b = levels[1] * gap;
        for (int i = 0; i < frames; ++i) {
            const auto absLeft = std::abs(l[i]), absRight = std::abs(r[i]);
            a = std::max(a * release, double(absLeft));
            b = std::max(b * release, double(absRight));
            if (absLeft >= .001f || absRight >= .001f) lastActive = i;
        }
        levels = {a >= floor ? a : 0., b >= floor ? b : 0.};
        // Hosts can stop issuing callbacks without releasing the device. Allow
        // one normal callback period plus scheduling jitter before wall decay.
        deadline = now + std::int64_t(std::ceil(frames * 1000. / sampleRate)) + 25;
        publish();
        return lastActive;
    }

    std::array<float, 2> read() const {
        for (;;) {
            const auto before = revision.load();
            if ((before & 1u) != 0) continue;
            const auto l = left.load(), r = right.load();
            const auto due = publishedDeadline.load();
            if (before != revision.load()) continue;
            if (l == 0.f && r == 0.f) return {};
            const auto gain = idleGain(nowMs(), due);
            return {l * gain >= floor ? float(l * gain) : 0.f,
                    r * gain >= floor ? float(r * gain) : 0.f};
        }
    }
};
}
