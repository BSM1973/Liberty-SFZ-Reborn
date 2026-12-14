#include "../Source/Engine.h"
#include <iostream>
#include <limits>

using namespace reborn;
using Kind = PlaybackLoop::Kind;

#define CHECK(test) do { if (!(test)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #test << '\n'; return false; } } while (false)

static bool policy() {
    Region z;
    z.loop = z.sustain = true;
    const FrameRange trim{10, 40};
    z.ls = 20;
    z.le = 29;
    auto held = PlaybackLoop::midi(z, trim, 0, false);
    CHECK(held.kind == Kind::sfzSustain && held.range.first == 20 && held.range.limit == 30);
    CHECK(!PlaybackLoop::midi(z, trim, 0, false, true).active());
    CHECK(PlaybackLoop::midi(z, trim, 0, true, true).kind == Kind::forcedSFZ);
    CHECK(PlaybackLoop::midi(z, trim, 2, false, true).kind == Kind::forcedSFZ);
    CHECK(!PlaybackLoop::midi(z, trim, 1, true).active());
    z.sustain = false;
    CHECK(PlaybackLoop::midi(z, trim, 0, false, true).kind == Kind::sfzContinuous);
    for (auto trigger : {Trigger::keyUp, Trigger::release}) {
        z.trigger = trigger;
        CHECK(!PlaybackLoop::midi(z, trim, 2, true).active());
    }
    z.trigger = Trigger::attack;
    for (int end : {-1, std::numeric_limits<int>::max()}) {
        z.le = end;
        CHECK(PlaybackLoop::midi(z, trim, 0, false).range.limit == trim.limit);
    }
    CHECK(!PlaybackLoop::midi(z, {20, 21}, 2, true).active());
    CHECK(!PlaybackLoop::source(trim, false).active());
    CHECK(!PlaybackLoop::source({10, 10}, true).active());
    auto source = PlaybackLoop::source({20, 21}, true);
    CHECK(source.kind == Kind::trim && source.range.first == 20 && source.range.limit == 21);
    return true;
}

static void prepare(Engine& engine, const Sample& sample, Region region) {
    engine.bank.samples.push_back(sample);
    engine.bank.zones.push_back(region);
    engine.prepare(sample.rate);
    engine.cfg.routes = 0;
    engine.cfg.p[Motion] = engine.cfg.p[Attack] = engine.cfg.p[Fade] = 0;
    engine.cfg.p[Sustain] = 100;
    std::fill_n(engine.cfg.fx, FxCount, false);
}

struct LoopCase {
    int start, end;
    bool force;
    Kind kind;
    int first, limit;
};

static bool rendered(const LoopCase& c, bool reverse) {
    Sample sample;
    for (int i = 0; i < 128; ++i) {
        sample.l.push_back(float(.7 * std::sin(i * .21) + .13 * std::cos(i * .47)));
        sample.r.push_back(float(.45 * std::cos(i * .33) - .2 * std::sin(i * .08)));
    }

    Region z;
    z.loop = true;
    z.offset = 16;
    z.end = 95;
    z.ls = c.start;
    z.le = c.end;
    Engine engine;
    prepare(engine, sample, z);
    engine.cfg.reverse = reverse;
    engine.cfg.loop = c.force;
    engine.cfg.p[Start] = 25;
    engine.cfg.p[End] = 75;
    const FrameRange trim = engine.trimmedRange(z);
    CHECK(trim.first == 36 && trim.limit == 76);
    auto loop = PlaybackLoop::midi(z, trim, 0, c.force);
    CHECK(loop.kind == c.kind && loop.range.first == c.first && loop.range.limit == c.limit);

    // Unfold the expected input PCM into a second plain, forward-only region.
    // The two unmodified engine paths then apply the same envelope and filter.
    constexpr int frames = 256;
    Sample unfolded;
    int position = reverse ? 75 : 36;
    for (int i = 0; i < frames; ++i) {
        if (c.kind != Kind::off) {
            if (reverse && position < c.first) position = c.limit - 1;
            if (!reverse && position >= c.limit) position = c.first;
        }
        const bool ended = position < 36 || position >= 76;
        unfolded.l.push_back(ended ? 0.f : sample.l[position]);
        unfolded.r.push_back(ended ? 0.f : sample.r[position]);
        position += reverse ? -1 : 1;
    }
    Engine reference;
    prepare(reference, unfolded, Region{});
    engine.on(60, 1);
    reference.on(60, 1);
    std::array<float, frames> l, r, expectL, expectR;
    engine.renderLayer(l.data(), r.data(), frames);
    reference.renderLayer(expectL.data(), expectR.data(), frames);
    CHECK(*std::max_element(expectL.begin(), expectL.end()) > .03f);
    CHECK(l == expectL && r == expectR);
    CHECK((engine.voice[0].key >= 0) == (c.kind != Kind::off));
    return true;
}

static bool granularDisjoint(bool reverse, bool force) {
    Sample sample;
    for (int i = 0; i < 2048; ++i)
        sample.l.push_back(float(std::sin(i * .15) + .1 * std::cos(i * .02)));
    Region z;
    z.loop = true;
    z.ls = 1200;
    z.le = 1440;
    Engine mapped, plain;
    prepare(mapped, sample, z);
    prepare(plain, sample, Region{});
    for (Engine* engine : {&mapped, &plain}) {
        engine->cfg.p[End] = 50;
        engine->cfg.p[GranularOn] = 1;
        engine->cfg.p[GrainSize] = 10;
        engine->cfg.p[Scatter] = 2;
        engine->cfg.reverse = reverse;
        engine->cfg.loop = force;
        engine->on(60, 1);
    }
    // The upper-half bank loop has no overlap with this lower-half trim.
    // The two granular heads must follow the same boundaries as the plain region.
    std::array<float, 113> l, r, expectL, expectR;
    for (int block = 0; block < 30; ++block) {
        mapped.renderLayer(l.data(), r.data(), int(l.size()));
        plain.renderLayer(expectL.data(), expectR.data(), int(l.size()));
        CHECK(l == expectL && r == expectR);
    }
    CHECK((mapped.voice[0].key >= 0) == force);
    return true;
}

static bool sustainPedal(bool force) {
    Sample sample;
    sample.l.assign(128, .5f);
    Region z;
    z.loop = z.sustain = true;
    z.ls = 24;
    z.le = 31;
    Engine e;
    prepare(e, sample, z);
    e.cfg.loop = force;
    float l[128], r[128];
    e.on(60, 1);
    e.renderLayer(l, r, 64);
    e.pedal(true);
    e.off(60);
    e.renderLayer(l, r, 128);
    CHECK(e.voice[0].looping && e.voice[0].key == 60);
    e.pedal(false);
    e.renderLayer(l, r, 128);
    CHECK(e.voice[0].looping == force && (e.voice[0].key >= 0) == force);
    return true;
}

int main() {
    // All bounds are source-file frames. The playable trim is [36,76).
    const LoopCase cases[] = {
        {45,55,false,Kind::sfzContinuous,45,56}, {12,47,false,Kind::sfzContinuous,36,48},
        {64,85,false,Kind::sfzContinuous,64,76}, {44,44,false,Kind::sfzContinuous,44,45},
        {8,35,false,Kind::off,36,76}, {76,89,false,Kind::off,36,76},
        {55,44,false,Kind::off,36,76}, {55,44,true,Kind::trim,36,76},
        {76,89,true,Kind::trim,36,76}, {8,35,true,Kind::trim,36,76},
        {45,55,true,Kind::forcedSFZ,45,56}
    };
    if (!policy() || !sustainPedal(false) || !sustainPedal(true)) return 1;
    for (bool reverse : {false,true})
        for (bool force : {false,true})
            if (!granularDisjoint(reverse, force)) return 1;
    for (const auto& test : cases)
        for (bool reverse : {false,true})
            if (!rendered(test, reverse)) return 1;
    std::cout << "SFZ loop intersection, stereo PCM, reverse play, one shot and sustain pedal verified\n";
}
