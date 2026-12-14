#include "../Source/AudioStatus.h"
#include "../Source/OutputMeter.h"
#include <chrono>
#include <iostream>
#include <thread>
#include <utility>
#include <vector>

#define CHECK(test) do { if (!(test)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #test << '\n'; return 1; } } while (false)

int main() {
    reborn::AudioStatus status;
    reborn::OutputMeter meter;
    auto idle = [&] {
        const auto info = status.read();
        return !info.midiActive && !info.audioActive;
    };
    CHECK(!status.read().prepared && idle());

    for (const int rate : {44100, 96000}) {
        status.prepare(rate);
        meter.prepare(rate);
        const auto prepared = status.read();
        CHECK(prepared.prepared && prepared.sampleRate == rate && prepared.blockFrames == 0 && idle());

        const int frames = rate / 4;
        std::vector<float> left(frames), right(frames);
        left[0] = .5f;
        right[frames - 2] = -.001f;
        left.back() = .00099f;
        if (rate == 96000) std::swap(left, right);
        const int lastAudio = meter.push(left.data(), right.data(), frames);
        CHECK(lastAudio == frames - 2);

        // The MIDI note at the start of this 250 ms callback has aged out.
        // The right-channel sample at the threshold is still fresh.
        status.finishBlock(frames, 0, lastAudio);
        auto info = status.read();
        CHECK(info.blockFrames == frames && !info.midiActive && info.audioActive);
        const float silence = 0;
        CHECK(meter.push(&silence, &silence, 1) == -1);
        status.finishBlock(rate / 10, -1, -1);
        CHECK(status.read().audioActive);
        status.finishBlock(rate / 10, -1, -1);
        CHECK(idle());

        // A MIDI event during silence lights only MIDI. Processing no samples
        // must not clear that event, and later empty buffers must not retrigger it.
        status.finishBlock(frames, frames - 1, -1);
        status.finishBlock(0, -1, -1);
        info = status.read();
        CHECK(info.blockFrames == 0 && info.midiActive && !info.audioActive);
        status.finishBlock(rate / 5, -1, -1);
        CHECK(idle());

        // Start both pulses so the next prepare also exercises the reset.
        status.finishBlock(1, 0, 0);
    }

    // The host can stop rendering without releasing the device. Both lamps
    // must time out even if no more buffers arrive, and stay off on resumption.
    std::this_thread::sleep_for(std::chrono::milliseconds(220));
    CHECK(status.read().prepared && idle());
    status.finishBlock(64, -1, -1);
    CHECK(idle());
    status.finishBlock(1, 0, 0);
    status.reset();
    const auto stopped = status.read();
    CHECK(!stopped.prepared && stopped.sampleRate == 0 && stopped.blockFrames == 0 && idle());
    std::cout << "MIDI and audio activity, callback timing and lifecycle verified at 44.1 and 96 kHz\n";
}
