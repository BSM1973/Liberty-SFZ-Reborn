#include "../Source/OutputMeter.h"
#include <iostream>
#include <thread>
#include <vector>

using reborn::OutputMeter;
#define CHECK(test) do { if (!(test)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #test << '\n'; return 1; } } while (false)

int main() {
    for (const int rate : {44100, 96000}) {
        // The left transient occurs earlier, so only its meter has begun
        // to fall when the right channel reaches its peak.
        std::vector<float> l(rate / 4), r(l.size());
        l[0] = -.8f;
        r.back() = .5f;
        OutputMeter meter;
        meter.prepare(rate);
        const int frames = static_cast<int>(l.size());
        meter.push(l.data(), r.data(), frames);
        const auto all = meter.read();
        const auto elapsed = double(frames - 1) / rate;
        const auto expected = .8 * std::pow(10., -30. * elapsed / 20.);
        CHECK(std::abs(all[0] - expected) < .00001);
        CHECK(all[1] == .5f);

        meter.reset();
        CHECK(meter.read()[0] == 0 && meter.read()[1] == 0);
        for (int start = 0; start < frames; start += 67)
            meter.push(l.data() + start, r.data() + start, std::min(67, frames - start));
        CHECK(meter.read() == all);
        const float sideL = .75f, sideR = -.75f;
        meter.push(&sideL, &sideR, 1);
        CHECK(meter.read()[0] == .75f && meter.read()[1] == .75f);
    }

    // Stopping callbacks must let the display fall. Resuming silent buffers
    // must not resurrect the old peak.
    OutputMeter meter;
    meter.prepare(48000);
    float one = 1.f, silence = 0.f;
    meter.push(&one, &silence, 1);
    std::this_thread::sleep_for(std::chrono::milliseconds(150));
    const auto stopped = meter.read();
    CHECK(stopped[0] < .8f && stopped[1] == 0);
    meter.push(&silence, &silence, 1);
    CHECK(meter.read()[0] <= stopped[0] + .00001f);
    meter.prepare(96000);
    meter.push(nullptr, nullptr, 0);
    CHECK(meter.read()[0] == 0 && meter.read()[1] == 0);
}
