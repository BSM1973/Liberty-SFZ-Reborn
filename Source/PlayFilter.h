#pragma once
#include <algorithm>
#include <cmath>

namespace reborn {
// The Play page uses one TPT state-variable section for LP12, HP12 and BP12,
// and two identical low-pass sections in series for LP24.
class PlayFilter {
    static constexpr double pi = 3.14159265358979323846;
    int mode;
    double rate, normalizedCutoff, g, damping, inverseDenominator;

    double section(double input, double* state) const {
        const double high = (input - (damping + g) * state[0] - state[1]) * inverseDenominator;
        const double band = g * high + state[0];
        const double low = g * band + state[1];
        state[0] = g * high + band;
        state[1] = g * band + low;
        if (mode == 2) return high;
        if (mode == 3) return band;
        return low;
    }

public:
    PlayFilter(int type, double sampleRate, double cutoff, double resonance,
               double character, double cutoffMod = 0., double modWheel = 0.)
        : mode(type), rate(sampleRate > 0 ? sampleRate : 44100.) {
        const double octaves = 4 * cutoffMod + (character - 64) * .023 + modWheel * 2;
        normalizedCutoff = std::clamp(cutoff * std::exp2(octaves) / rate, .0001, .45);
        g = std::tan(pi * normalizedCutoff);
        damping = 1.6 - .015 * std::clamp(resonance, 0., 100.);
        inverseDenominator = 1. / (1. + g * (g + damping));
    }

    double cutoffHz() const { return normalizedCutoff * rate; }

    double process(double input, double (&state)[4]) const {
        const double first = section(input, state);
        return mode == 0 ? section(first, state + 2) : first;
    }

    double magnitude(double frequency) const {
        // Bilinear transform of the two TPT integrators. Multiplying through
        // by cos² avoids the singularity of tan at Nyquist.
        if (frequency <= 0.) return mode < 2 ? 1. : 0.;
        if (frequency >= .5 * rate) return mode == 2 ? 1. : 0.;
        const double angle = pi * frequency / rate;
        const double s = std::sin(angle), c = g * std::cos(angle);
        const double denominator = std::hypot(c * c - s * s, damping * c * s);
        const double numerator = mode == 2 ? s * s : mode == 3 ? c * s : c * c;
        const double gain = numerator / denominator;
        return mode == 0 ? gain * gain : gain;
    }
};
}
