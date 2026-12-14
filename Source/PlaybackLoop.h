#pragma once
#include "Bank.h"

namespace reborn {
struct PlaybackLoop {
    enum class Kind { off, sfzContinuous, sfzSustain, forcedSFZ, trim };
    Kind kind = Kind::off;
    FrameRange range{};

    bool active() const { return kind != Kind::off; }

    static PlaybackLoop source(FrameRange trim, bool panelLoop) {
        return {panelLoop && trim.length() > 0 ? Kind::trim : Kind::off, trim};
    }

    static PlaybackLoop midi(const Region& zone, FrameRange trim, int mode, bool panelLoop,
                             bool released = false) {
        if (trim.length() < 2 || mode == 1 || zone.trigger != Trigger::attack)
            return {Kind::off, trim};

        const bool forced = panelLoop || mode == 2;
        if (zone.loop && (forced || !zone.sustain || !released)) {
            const int first = std::max(trim.first, zone.ls);
            // SFZ loop_end is inclusive. Clip before converting to an exclusive end.
            const int last = zone.le < 0 ? trim.limit - 1 : std::min(trim.limit - 1, zone.le);
            if (first <= last) {
                const Kind kind = forced ? Kind::forcedSFZ
                                         : (zone.sustain ? Kind::sfzSustain : Kind::sfzContinuous);
                return {kind, {first, last + 1}};
            }
        }
        // A disjoint SFZ loop has no playable frames. A forced loop can still use the trim.
        return {forced ? Kind::trim : Kind::off, trim};
    }
};
}
