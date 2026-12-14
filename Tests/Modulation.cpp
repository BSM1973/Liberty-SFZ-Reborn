#include "../Source/Engine.h"
#include <iostream>

using namespace reborn;

#define CHECK(condition) do { if (!(condition)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition << '\n'; return false; } } while (false)

// These are the persisted matrix IDs, in the order offered by the editor.
enum SourceId { oscillator, velocity, wheel, pressure };
enum TargetId { cutoff, texture, pitch, volume, pan };

struct Stereo {
    std::vector<float> left, right;
    explicit Stereo(int frames) : left(frames), right(frames) {}
};

static Stereo render(Engine& engine, int frames, int block=256) {
    Stereo audio(frames);
    for (int i=0; i<frames; i+=block)
        engine.render(audio.left.data()+i,audio.right.data()+i,std::min(block,frames-i),true);
    return audio;
}

static void toneBank(Engine& e, int rate) {
    e.prepare(rate);
    Sample sample;
    sample.rate=rate;
    sample.l.resize(rate);
    for (int i=0; i<rate; ++i) sample.l[i]=float(.5*std::sin(tau*220*i/rate));
    e.bank.samples.push_back(std::move(sample));
    e.bank.zones.emplace_back();
    auto& p=e.cfg.p;
    p[Attack]=0; p[Sustain]=100; p[Fade]=0; p[Glide]=0;
    p[Motion]=0; p[Texture]=0; p[Pressure]=0; p[Resonance]=0; p[Cutoff]=18000;
    e.cfg.routes=0;
    std::fill(std::begin(e.cfg.fx),std::end(e.cfg.fx),false);
}

static double rms(const std::vector<float>& audio) {
    const size_t first=audio.size()/2;
    double sum=0;
    for (size_t i=first; i<audio.size(); ++i) sum+=double(audio[i])*audio[i];
    return std::sqrt(sum/(audio.size()-first));
}

static double frequency(const std::vector<float>& audio, int rate) {
    double first=0, last=0;
    int crossings=0;
    for (size_t i=audio.size()/4; i+1<audio.size(); ++i) {
        if (audio[i]>0 || audio[i+1]<=0) continue;
        last=double(i)-audio[i]/double(audio[i+1]-audio[i]);
        if (!crossings) first=last;
        ++crossings;
    }
    return crossings>1 ? (crossings-1)*rate/(last-first) : 0.;
}

static double difference(const Stereo& a, const Stereo& b) {
    double peak=0;
    for (size_t i=0; i<a.left.size(); ++i)
        peak=std::max({peak,std::abs(double(a.left[i])-b.left[i]),std::abs(double(a.right[i])-b.right[i])});
    return peak;
}

static Stereo singleRoute(Route route, int rate) {
    Engine e;
    toneBank(e,rate);
    e.cfg.routes=1; e.cfg.route[0]=route;
    // The square LFO stays on its positive half for this entire take.
    e.cfg.shape=3; e.cfg.p[Rate]=.05f; e.cfg.p[Lag]=0; e.cfg.p[Depth]=100;
    e.mod=1; e.pressure=.5;
    e.on(60,.7f);
    return render(e,rate/5);
}

static bool audioRoutes(int rate) {
    // The instrument's built-in wheel vibrato adds one semitone at this constant LFO level.
    const auto bypass=singleRoute({oscillator,pitch,100,false},rate);
    const double fundamental=frequency(bypass.left,rate);
    CHECK(std::abs(fundamental-220*std::exp2(1./12))<.1);
    const auto up=singleRoute({oscillator,pitch,100,true},rate);
    const auto down=singleRoute({oscillator,pitch,-100,true},rate);
    CHECK(std::abs(frequency(up.left,rate)/fundamental-2)<.0001);
    CHECK(std::abs(frequency(down.left,rate)/fundamental-.5)<.0001);
    const auto loud=singleRoute({pressure,volume,100,true},rate);
    const auto soft=singleRoute({pressure,volume,-100,true},rate);
    CHECK(std::abs(rms(loud.left)/rms(bypass.left)-1.5)<.00001);
    CHECK(std::abs(rms(soft.left)/rms(bypass.left)-.5)<.00001);
    const auto right=singleRoute({wheel,pan,100,true},rate);
    const auto left=singleRoute({wheel,pan,-100,true},rate);
    CHECK(rms(right.left)==0 && rms(right.right)>.05);
    CHECK(rms(left.right)==0 && rms(left.left)>.05);
    return true;
}

enum class Held { both, olderOnly, newerOnPedal, bothReleased };

static Stereo chord(int destination, int source, Held held, bool reverseSlots, int amount=100) {
    Engine e;
    toneBank(e,48000);
    e.cfg.p[Cutoff]=destination==cutoff ? 75.f : 18000.f;
    e.on(60,.9f); e.on(67,.2f);
    render(e,128);
    if (held==Held::newerOnPedal) e.pedal(true);
    if (held!=Held::both) e.off(67);
    if (held==Held::bothReleased) e.off(60);
    if (reverseSlots) std::swap(e.voice[0],e.voice[1]);
    e.cfg.routes=1; e.cfg.route[0]={source,destination,amount,true};
    // Pressure->destination is a reference that is constant across both voices.
    e.pressure=e.cfg.velocity(held==Held::olderOnly ? .9f : .2f);
    return render(e,4096);
}

static bool polyphony() {
    for (int dst : {cutoff,texture}) {
        for (auto held : {Held::both,Held::olderOnly,Held::newerOnPedal,Held::bothReleased}) {
            const auto mapped=chord(dst,velocity,held,false);
            const auto permuted=chord(dst,velocity,held,true);
            const auto reference=chord(dst,pressure,held,false);
            const auto bypass=chord(dst,velocity,held,false,0);
            CHECK(rms(mapped.left)>.001);
            CHECK(difference(mapped,permuted)<1e-6);
            CHECK(difference(mapped,reference)<1e-6);
            CHECK(difference(mapped,bypass)>.001);
        }
    }
    Engine e;
    toneBank(e,48000);
    e.cfg.routes=3;
    e.cfg.route[0]={velocity,pitch,100,true};
    e.cfg.route[1]={velocity,volume,-100,true};
    e.cfg.route[2]={velocity,pan,100,true};
    e.on(60,.25f); e.on(72,.75f);
    render(e,16);
    for (int i=0; i<2; ++i) {
        const double v=e.cfg.velocity(i ? .75f : .25f);
        CHECK(std::abs(e.voice[i].step-std::exp2(i+v))<1e-8);
        CHECK(std::abs(e.voice[i].amp-v*.45*(1-v))<1e-8);
        CHECK(std::abs(e.voice[i].pan-v)<1e-8);
    }
    return true;
}

static double rawWave(int shape,double cycles) {
    const double x=cycles-std::floor(cycles);
    switch (shape) {
        case 0: return std::sin(tau*x);
        case 1: return 1-4*std::abs(x-.5);
        case 2: return 2*x-1;
        default: return x<.5 ? 1. : -1.;
    }
}

// Numerical convolution over 24 time constants, independent of the production
// solution. Midpoint sampling also covers saw resets and both square-wave edges.
static double laggedWave(int shape,double cycles,double cyclesPerTimeConstant) {
    constexpr int bins=60000;
    constexpr double width=24./bins;
    double sum=0;
    for (int i=0; i<bins; ++i) {
        const double age=(i+.5)*width;
        sum+=std::exp(-age)*rawWave(shape,cycles-age*cyclesPerTimeConstant);
    }
    return sum*width;
}

static bool lfoPreview() {
    Settings cfg;
    cfg.p[Phase]=73; cfg.p[Depth]=64; cfg.p[Rate]=7;
    for (int shape=0; shape<4; ++shape) {
        cfg.shape=shape;
        for (double phase : {-.13, .04, .31, .76, 1.22}) {
            const double angle=phase+73./360;
            cfg.p[Lag]=0;
            CHECK(std::abs(cfg.lfoCurve().at(phase)-.64*rawWave(shape,angle))<1e-7);
            cfg.p[Lag]=45;
            CHECK(std::abs(cfg.lfoCurve().at(phase)-.64*laggedWave(shape,angle,7*.045))<.0005);
        }
        cfg.p[Depth]=0;
        CHECK(cfg.lfoCurve().at(.25)==0);
        cfg.p[Depth]=64;
    }
    return true;
}

static bool lfoTiming(int rate) {
    Engine e;
    e.prepare(rate);
    e.cfg.p[Rate]=7; e.cfg.p[Depth]=64; e.cfg.p[Phase]=73; e.cfg.p[Lag]=45;
    static constexpr double lag=.045;
    const auto oracle=[](double t) {
        constexpr double omega=tau*7;
        const double phase=omega*t+tau*73/360;
        return .64*(std::sin(phase)-omega*lag*std::cos(phase))/(1+omega*omega*lag*lag);
    };
    int frames=0;
    for (int part : {1,7,31,513,1739,8192}) {
        render(e,part,73);
        frames+=part;
        const double t=double(frames)/rate;
        CHECK(std::abs(e.lfo-(oracle(t)-oracle(0)*std::exp(-t/lag)))<1e-7);
        CHECK(std::abs(e.phase-std::fmod(7*t,1.))<1e-8);
    }
    Engine uninterrupted;
    uninterrupted.prepare(rate);
    uninterrupted.cfg=e.cfg;
    render(uninterrupted,frames,frames);
    CHECK(std::abs(uninterrupted.lfo-e.lfo)<1e-8);
    CHECK(std::abs(uninterrupted.phase-e.phase)<1e-8);
    return true;
}

static bool partitionedPan(int rate) {
    const int frames=rate/3+19;
    auto take=[&](int block) {
        Engine e;
        toneBank(e,rate);
        e.cfg.shape=3;
        e.cfg.p[Rate]=7.25f; e.cfg.p[Depth]=82; e.cfg.p[Phase]=39; e.cfg.p[Lag]=57;
        e.cfg.routes=1; e.cfg.route[0]={oscillator,pan,100,true};
        e.on(60,.85f);
        return render(e,frames,block);
    };
    const auto whole=take(frames);
    const auto split=take(13);
    CHECK(difference(whole,split)<1e-6);
    double separation=0;
    for (int i=0; i<frames; ++i)
        separation=std::max(separation,std::abs(double(whole.left[i])-whole.right[i]));
    CHECK(separation>.05);
    return true;
}

int main() {
    if (!lfoPreview() || !polyphony()) return 1;
    for (int rate : {44100,96000}) {
        if (!lfoTiming(rate) || !audioRoutes(rate) || !partitionedPan(rate)) return 1;
    }
    std::cout<<"Four LFO shapes, phase, depth, lag, block sizes, polyphonic routing and measured stereo output OK\n";
}
