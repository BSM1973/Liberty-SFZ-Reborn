#pragma once
#include "Parameters.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <limits>
#include <vector>

namespace reborn {
namespace fx {
constexpr double twoPi = 6.2831853071795864769;
using Stereo = std::array<double, 2>;
constexpr std::array<double, 8> bandHz{45, 110, 260, 620, 1450, 3400, 7800, 15000};

inline double blend(double dry, double wet, double mix) { return dry + mix * (wet - dry); }
inline double sine(double phase) { return std::sin(twoPi * phase); }
inline double wrap(double phase) { return phase - std::floor(phase); }
inline double delayMs(double amount) { return 40.0 + 18.0 * amount; }

// Cursor points at the next write. The fractional part interpolates toward the older sample.
class DelayLine {
    std::vector<std::array<float, 2>> data;
    int cursor = 0, valid = 0;
public:
    void prepare(int maximumDelay) {
        data.resize(std::max(2, maximumDelay) + 2);
        clear();
    }
    void clear() { cursor = valid = 0; }
    double tap(int channel, double samples) const {
        const int size = static_cast<int>(data.size());
        const double time = std::clamp(samples, 1.0, double(size - 2));
        const int whole = static_cast<int>(time);
        if (whole > valid) return 0;
        int a = cursor - whole;
        if (a < 0) a += size;
        const int b = a == 0 ? size - 1 : a - 1;
        const double older = whole < valid ? data[b][channel] : 0;
        return blend(data[a][channel], older, time - whole);
    }
    void write(const Stereo& input) {
        data[cursor] = {float(input[0]), float(input[1])};
        const int size = static_cast<int>(data.size());
        if (++cursor == size) cursor = 0;
        if (valid < size) ++valid;
    }
};

struct Bell {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    static Bell at(double frequency, double db, double rate) {
        const double omega = twoPi * std::min(frequency, .45 * rate) / rate;
        const double amplitude = std::pow(10.0, db / 40.0);
        const double alpha = std::sin(omega) / (2 * 1.05);
        const double norm = 1 / (1 + alpha / amplitude);
        const double centre = -2 * std::cos(omega) * norm;
        return {(1 + alpha * amplitude) * norm, centre, (1 - alpha * amplitude) * norm,
                centre, (1 - alpha / amplitude) * norm};
    }
    double magnitude(std::complex<double> z) const {
        return std::abs((b0 + z * (b1 + z * b2)) / (1.0 + z * (a1 + z * a2)));
    }
};

class Room {
    static constexpr int combs = 4;
    std::array<DelayLine, combs> lines;
    std::array<Stereo, combs> lows{}, taps{};
    std::array<DelayLine, 2> diffusers;
    std::array<Stereo, 2> diffusionTaps{};
    double feedback = 0, damp = 0;
public:
    void prepare(double rate) {
        for (auto& line : lines) line.prepare(int(std::ceil(.13 * rate)));
        for (auto& line : diffusers) line.prepare(int(std::ceil(.009 * rate)));
        diffusionTaps = {{{rate * .0047, rate * .0053}, {rate * .0073, rate * .0067}}};
        clear();
    }
    void clear() {
        for (auto& line : lines) line.clear();
        for (auto& line : diffusers) line.clear();
        lows = {};
    }
    void update(double size, double damping, double rate) {
        constexpr std::array<double, combs> times{.0227, .0301, .0393, .0491};
        for (int i = 0; i < combs; ++i) {
            double left = times[i] * (.6 + 1.8 * size) * rate;
            taps[i] = {left, left + (.0008 + i * .00029) * rate};
        }
        feedback = .54 + .39 * size;
        // A one-pole filter in the feedback loop shortens the high-frequency tail.
        damp = 1 - std::exp(-twoPi * (1500 + 15000 * (1 - damping) * (1 - damping)) / rate);
    }
    Stereo process(const Stereo& input) {
        Stereo out{};
        for (int k = 0; k < combs; ++k) {
            Stereo next{};
            for (int c = 0; c < 2; ++c) {
                const double delayed = lines[k].tap(c, taps[k][c]);
                lows[k][c] += damp * (delayed - lows[k][c]);
                next[c] = input[c] + feedback * lows[k][c];
                out[c] += .22 * delayed;
            }
            lines[k].write(next);
        }
        for (int i = 0; i < 2; ++i) {
            Stereo next{};
            for (int c = 0; c < 2; ++c) {
                const double delayed = diffusers[i].tap(c, diffusionTaps[i][c]);
                next[c] = out[c] + .5 * delayed;
                out[c] = delayed - .5 * next[c];
            }
            diffusers[i].write(next);
        }
        return out;
    }
};
} // namespace fx

class FxProcessor {
    using Frame = fx::Stereo;
    std::array<int, FxCount> active{};
    std::array<bool, FxCount> wasOn{};
    int activeCount = 0;
    double rate = 44100;
    std::array<double, FxCount> mix{};
    fx::DelayLine delay, chorus, flange, shimmer;
    fx::Room room;
    Frame tone{}, detectLow{}, phaseFeedback{}, held{};
    std::array<std::array<double, 4>, 2> allpass{};
    std::array<fx::Bell, 8> bells;
    std::array<float, 8> lastGain{};
    std::array<std::array<Frame, 8>, 2> eqState{};
    double drive = 1, tilt = 0, tonePole = 0, echoFrames = 1, echoFb = 0;
    double attack = 0, release = 0, threshold = 1, slope = 0, makeup = 1, sidechain = 0, detectorPole = 0, envelope = 0;
    double chorusPhase = 0, chorusStep = 0, chorusDepth = 0, width = 0;
    double phaserPhase = 0, phaserStep = 0, phaserDepth = 0, phaserFb = 0;
    double flangePhase = 0, flangeStep = 0, flangeDepth = 0, flangeFb = 0;
    double shimmerPhase = 0, shimmerStep = 0, shimmerSpan = 0, shimmerFb = 0;
    int crushRemaining = 0, crushPeriod = 1;
    double crushScale = 1;

    void clearEffect(int id) {
        switch (id) {
            case FxSaturator: tone = {}; break;
            case FxDelay: delay.clear(); break;
            case FxReverb: room.clear(); break;
            case FxEq: eqState = {}; break;
            case FxCompressor: detectLow = {}; envelope = 0; break;
            case FxChorus: chorus.clear(); chorusPhase = 0; break;
            case FxPhaser: allpass = {}; phaseFeedback = {}; phaserPhase = 0; break;
            case FxFlanger: flange.clear(); flangePhase = 0; break;
            case FxShimmer: shimmer.clear(); shimmerPhase = 0; break;
            case FxCrusher: held = {}; crushRemaining = 0; break;
        }
    }

    Frame wet(int id, const Frame& in) {
        Frame out{};
        switch (id) {
            case FxSaturator:
                for (int c = 0; c < 2; ++c) {
                    tone[c] += tonePole * (in[c] - tone[c]);
                    out[c] = std::tanh(drive * (in[c] + tilt * (in[c] - 2 * tone[c])));
                }
                break;
            case FxDelay: {
                out = {delay.tap(0, echoFrames), delay.tap(1, echoFrames)};
                const double mid = .5 * (in[0] + in[1]);
                const double side = .5 * (in[1] - in[0]);
                delay.write({mid + echoFb * out[1], side + echoFb * out[0]});
                break;
            }
            case FxReverb: return room.process(in);
            case FxEq:
                out = in;
                for (size_t k = 0; k < bells.size(); ++k) {
                    const auto& b = bells[k];
                    for (int c = 0; c < 2; ++c) {
                        auto& state = eqState[c][k];
                        const double input = out[c];
                        out[c] = b.b0 * input + state[0];
                        state[0] = b.b1 * input - b.a1 * out[c] + state[1];
                        state[1] = b.b2 * input - b.a2 * out[c];
                    }
                }
                break;
            case FxCompressor: {
                double full = 0, filtered = 0;
                for (int c = 0; c < 2; ++c) {
                    detectLow[c] += detectorPole * (in[c] - detectLow[c]);
                    full = std::max(full, std::abs(in[c]));
                    filtered = std::max(filtered, std::abs(in[c] - detectLow[c]));
                }
                const double peak = fx::blend(full, filtered, sidechain);
                envelope = fx::blend(peak, envelope, peak > envelope ? attack : release);
                const double gain = makeup * (envelope > threshold ? std::pow(threshold / envelope, slope) : 1);
                out = {in[0] * gain, in[1] * gain};
                break;
            }
            case FxChorus:
                for (int c = 0; c < 2; ++c)
                    out[c] = chorus.tap(c, rate * (.012 + .009 * chorusDepth * fx::sine(chorusPhase + c * width)));
                chorus.write(in);
                chorusPhase = fx::wrap(chorusPhase + chorusStep);
                break;
            case FxPhaser: {
                const double coeff = .49 + .41 * phaserDepth * fx::sine(phaserPhase);
                for (int c = 0; c < 2; ++c) {
                    double stage = in[c] + phaserFb * phaseFeedback[c];
                    for (double& memory : allpass[c]) {
                        const double next = memory - coeff * stage;
                        memory = stage + coeff * next;
                        stage = next;
                    }
                    out[c] = phaseFeedback[c] = stage;
                }
                phaserPhase = fx::wrap(phaserPhase + phaserStep);
                break;
            }
            case FxFlanger:
                for (int c = 0; c < 2; ++c) {
                    const double lfo = .5 + .5 * fx::sine(flangePhase + c * .25);
                    out[c] = flange.tap(c, rate * (.001 + .008 * flangeDepth * lfo));
                }
                flange.write({in[0] + flangeFb * out[0], in[1] + flangeFb * out[1]});
                flangePhase = fx::wrap(flangePhase + flangeStep);
                break;
            case FxShimmer: {
                // A shrinking delay reads faster than real time. The second head covers each wrap.
                const double second = fx::wrap(shimmerPhase + .5);
                const double weight = 1 - std::abs(2 * shimmerPhase - 1);
                const double firstTap = 2 + (1 - shimmerPhase) * shimmerSpan;
                const double secondTap = 2 + (1 - second) * shimmerSpan;
                for (int c = 0; c < 2; ++c) {
                    out[c] = fx::blend(shimmer.tap(c, secondTap), shimmer.tap(c, firstTap), weight);
                }
                shimmer.write({in[0] + shimmerFb * out[0], in[1] + shimmerFb * out[1]});
                shimmerPhase = fx::wrap(shimmerPhase + shimmerStep);
                break;
            }
            case FxCrusher:
                if (crushRemaining == 0) {
                    for (int c = 0; c < 2; ++c) held[c] = std::round(in[c] * crushScale) / crushScale;
                    crushRemaining = crushPeriod;
                }
                --crushRemaining;
                return held;
        }
        return out;
    }

public:
    void prepare(double sampleRate) {
        rate = std::max(1000.0, sampleRate);
        delay.prepare(int(std::ceil(1.85 * rate)));
        chorus.prepare(int(std::ceil(.023 * rate)));
        flange.prepare(int(std::ceil(.010 * rate)));
        shimmerSpan = .09 * rate;
        shimmer.prepare(int(std::ceil(shimmerSpan)) + 3);
        room.prepare(rate);
        tonePole = 1 - std::exp(-fx::twoPi * 950 / rate);
        detectorPole = 1 - std::exp(-fx::twoPi * 120 / rate);
        lastGain.fill(std::numeric_limits<float>::quiet_NaN());
        reset();
    }
    void reset() {
        for (int id = 0; id < FxCount; ++id) clearEffect(id);
        wasOn.fill(false);
        activeCount = 0;
    }
    void update(const float* p, const bool* enabled, const int* order) {
        activeCount = 0;
        for (int slot = 0; slot < FxCount; ++slot) {
            const int id = order[slot];
            if (enabled[id]) active[activeCount++] = id;
            else if (wasOn[id]) clearEffect(id);
            wasOn[id] = enabled[id];
        }
        mix = {p[Wet] * .01, p[Echo] * .01, std::clamp(p[Room] * .01 * (.5 + p[Space] * .01), 0., 1.),
               1., 1., p[ChorusMix] * .01, p[PhaserMix] * .01, p[FlangerMix] * .01,
               p[ShimmerMix] * .01, p[CrusherMix] * .01};
        drive = 1 + .1 * p[Drive];
        tilt = (p[Tilt] - 50) * .017;
        echoFrames = rate * fx::delayMs(p[Time]) * .001;
        echoFb = std::min(.92, p[Feedback] * .01);
        if (enabled[FxReverb]) room.update(p[Size] * .01, p[Damping] * .01, rate);
        if (enabled[FxEq]) for (size_t i = 0; i < bells.size(); ++i) {
            if (lastGain[i] != p[EqGain0 + i]) {
                lastGain[i] = p[EqGain0 + i];
                bells[i] = fx::Bell::at(fx::bandHz[i], lastGain[i], rate);
            }
        }
        if (enabled[FxCompressor]) {
            attack = std::exp(-1000 / (rate * p[CompAttack]));
            release = std::exp(-1000 / (rate * p[CompRelease]));
            threshold = std::pow(10., p[CompThreshold] * .05);
            slope = 1 - 1 / double(p[CompRatio]);
            makeup = std::pow(10., p[CompMakeup] * .05);
            sidechain = p[CompSidechain] * .01;
        }
        chorusStep = p[ChorusRate] / rate;
        chorusDepth = p[ChorusDepth] * .01;
        width = p[ChorusWidth] * .0025;
        phaserStep = p[PhaserRate] / rate;
        phaserDepth = p[PhaserDepth] * .01;
        phaserFb = p[PhaserFeedback] * .01;
        flangeStep = p[FlangerRate] / rate;
        flangeDepth = p[FlangerDepth] * .01;
        flangeFb = p[FlangerFeedback] * .01;
        if (enabled[FxShimmer]) {
            shimmerStep = (std::exp2(p[ShimmerPitch] / 12.) - 1) / shimmerSpan;
            shimmerFb = std::min(.95, p[ShimmerFeedback] * .01);
        }
        if (enabled[FxCrusher]) {
            crushPeriod = std::max(1, 101 - int(std::lround(p[CrusherRate])));
            crushRemaining = std::min(crushRemaining, crushPeriod - 1);
            crushScale = std::ldexp(1., int(std::lround(p[CrusherBits])) - 1);
        }
    }
    void process(double& left, double& right) {
        Frame signal{left, right};
        for (int slot = 0; slot < activeCount; ++slot) {
            const int id = active[slot];
            const Frame processed = wet(id, signal);
            for (int c = 0; c < 2; ++c) signal[c] = fx::blend(signal[c], processed[c], mix[id]);
        }
        left = signal[0];
        right = signal[1];
    }
};
} // namespace reborn
