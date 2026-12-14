#pragma once
#include "Bank.h"
#include "Parameters.h"
#include <limits>

namespace reborn {
// Durations are in seconds. Sustain is a linear gain from zero to one.
struct PlayEnvelope {
    double attack=0, decay=0, sustain=1, release=0;

    static PlayEnvelope from(const float* p,const Region& held,const Region& released) {
        auto seconds=[p](Param id,double authored) {
            return authored<0 ? p[id]*.001 : authored*p[id]/specs[id].def;
        };
        const double level=held.sustainLevel<0 ? p[Sustain]*.01
            : std::min(1.,held.sustainLevel*.01*p[Sustain]/specs[Sustain].def);
        return {seconds(Attack,held.attack),seconds(Decay,held.decay),level,
                seconds(Release,released.release)};
    }

    double heldLevel(double seconds) const {
        if(seconds<0)return 0;
        if(seconds<attack)return seconds/attack;
        if(decay<=0 || seconds>=attack+decay)return sustain;
        return 1-(1-sustain)*(seconds-attack)/decay;
    }

    // Integrate an in-flight attack from its current gain, so changing attack
    // time or carrying a legato phrase does not restart the voice at zero.
    double nextHeldLevel(double age,double current,double sampleRate) const {
        if(age<attack)return std::min(1.,current+1/(sampleRate*attack));
        return heldLevel(age);
    }

    double releaseLevel(double initial,double elapsed) const {
        if(elapsed<0)return initial;
        return release>0 ? initial*(1-std::min(1.,elapsed/release)) : 0.;
    }

    double releaseStep(double initial,double sampleRate) const {
        return std::max(std::numeric_limits<double>::min(),initial/std::max(1.,release*sampleRate));
    }
};
}
