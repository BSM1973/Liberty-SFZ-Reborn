#include "../Source/Engine.h"
#include "../Source/PlayEnvelope.h"
#include "../Source/PlayFilter.h"
#include <complex>
#include <iostream>

using namespace reborn;

#define CHECK(expr) do { if (!(expr)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #expr << '\n'; return false; } } while (false)

// A unit-velocity voice has 0.45 gain before filtering. Keep every other gain
// stage neutral, and render the raw instrument output before the master soft clip.
static constexpr double voiceGain=.45;

static void source(Engine& e,int sampleRate,bool impulse) {
    e.prepare(sampleRate);
    Sample sample;
    sample.rate=sampleRate;
    sample.l.assign(sampleRate,impulse ? 0.f : 1.f);
    sample.l.front()=1.f;
    e.bank.samples.push_back(std::move(sample));
    e.bank.zones.emplace_back();
    e.cfg.p[Motion]=e.cfg.p[Depth]=e.cfg.p[Texture]=e.cfg.p[Fade]=0;
    e.cfg.p[Attack]=0; e.cfg.p[Sustain]=100; e.cfg.routes=0;
    std::fill(std::begin(e.cfg.fx),std::end(e.cfg.fx),false);
}

static std::vector<float> render(Engine& e,int frames) {
    std::vector<float> left(frames),right(frames);
    e.render(left.data(),right.data(),frames,true);
    return left;
}

// Measure the Fourier transform of the actual stereo instrument's left impulse
// response. This reference does not use filter coefficients or filter states.
static double measuredGain(const std::vector<float>& response,double frequency,int sampleRate) {
    std::complex<double> sum{};
    const double step=-tau*frequency/sampleRate;
    for(size_t n=0;n<response.size();++n)
        sum+=double(response[n])*std::complex<double>(std::cos(n*step),std::sin(n*step));
    return std::abs(sum)/voiceGain;
}

static bool filterMeasurements(int rate) {
    for(int mode=0;mode<4;++mode) {
        for(int resonance : {0,70,100}) {
            Engine e;
            source(e,rate,true);
            e.cfg.filter=mode; e.cfg.p[Cutoff]=800; e.cfg.p[Resonance]=float(resonance);
            // Measure the cutoff shift from Character, the wheel, and the matrix.
            e.cfg.p[Character]=80; e.mod=.25; e.cfg.routes=1;
            e.cfg.route[0]={2,0,-25,true};
            e.on(60,1);
            const auto response=render(e,16384);
            const PlayFilter model(mode,rate,800,resonance,80,-.0625,.25);
            const double fc=model.cutoffHz();
            CHECK(std::abs(fc-800*std::exp2(16*.023+.25))<1e-5);
            for(double f : {0.,70.,fc*.5,fc,fc*2,7800.,.49*rate,.5*rate}) {
                const double predicted=model.magnitude(f);
                const double actual=measuredGain(response,f,rate);
                if(!std::isfinite(predicted) || std::abs(actual-predicted)>.00003*(1+predicted)) {
                    std::cerr<<"Filter "<<mode<<", "<<rate<<" Hz, resonance "<<resonance
                             <<", "<<f<<" Hz: measured "<<actual<<", predicted "<<predicted<<'\n';
                    return false;
                }
            }
            // Check mode semantics independently of the shared filter model.
            const double dc=measuredGain(response,0,rate);
            const double nyquist=measuredGain(response,.5*rate,rate);
            CHECK(std::abs(dc-(mode<=1 ? 1. : 0.))<1e-5);
            CHECK(std::abs(nyquist-(mode==2 ? 1. : 0.))<1e-5);
            if(resonance==0 && mode<=1) {
                // Compare exactly doubled prewarped frequencies on the stopband.
                const double w=std::tan(tau*.5*fc/rate);
                const double first=measuredGain(response,rate*std::atan(8*w)/(tau*.5),rate);
                const double second=measuredGain(response,rate*std::atan(16*w)/(tau*.5),rate);
                CHECK(std::abs(20*std::log10(first/second)-(mode==0 ? 24. : 12.))<.2);
            }
        }
        const PlayFilter high(mode,rate,20000,100,100,4,1);
        const PlayFilter low(mode,rate,30,100,0,-4,0);
        CHECK(std::abs(high.cutoffHz()-.45*rate)<1e-6 && std::abs(low.cutoffHz()-.0001*rate)<1e-6);
        for(double f : {0.,low.cutoffHz(),high.cutoffHz(),rate*.5})
            CHECK(std::isfinite(high.magnitude(f)) && std::isfinite(low.magnitude(f)));
    }
    return true;
}

static bool switchingFilter(int rate) {
    Engine e;
    source(e,rate,true);
    e.cfg.filter=0; e.cfg.p[Cutoff]=1000; e.cfg.p[Resonance]=60;
    e.on(60,1);
    const auto attack=render(e,12);
    CHECK(*std::max_element(attack.begin(),attack.end())>.0001f);
    e.cfg.filter=1;
    render(e,rate/5);
    e.cfg.filter=0;
    for(float sample : render(e,128)) CHECK(std::abs(sample)<1e-8f);
    return true;
}

static bool envelopeMeasurement(int rate,bool authored,bool releaseEarly) {
    Engine e;
    source(e,rate,false);
    // LP12 at high cutoff passes the DC test sample and adds less than a few
    // frames of delay. Check both the voice's gain and the actual audio ramp.
    e.cfg.filter=1; e.cfg.p[Cutoff]=20000; e.cfg.p[Resonance]=0;
    auto& p=e.cfg.p;
    p[Attack]=48; p[Decay]=185; p[Sustain]=36; p[Release]=580;
    Region& zone=e.bank.zones.front();
    if(authored) {
        zone.attack=.016; zone.decay=.1; zone.sustainLevel=80; zone.release=.18;
    }
    const auto curve=PlayEnvelope::from(p,zone,zone);
    const double attack=authored ? .032 : .048,decay=authored ? .05 : .185;
    const double sustain=authored ? .4 : .36,release=authored ? .09 : .58;
    CHECK(std::abs(curve.attack-attack)<1e-8 && std::abs(curve.decay-decay)<1e-8);
    CHECK(std::abs(curve.sustain-sustain)<1e-8 && std::abs(curve.release-release)<1e-8);
    e.on(60,1);
    int elapsed=0;
    const double held=releaseEarly ? .3*attack : attack+decay+.02;
    while(elapsed<int(held*rate)) {
        const int block=std::min(83,int(held*rate)-elapsed);
        const auto audio=render(e,block);
        elapsed+=block;
        const double t=double(elapsed)/rate;
        const double expected=t<=attack ? t/attack : 1-(1-sustain)*std::min(1.,(t-attack)/decay);
        CHECK(std::abs(curve.heldLevel(t)-expected)<1e-7);
        CHECK(std::abs(e.voice[0].env-expected)<2./(rate*std::min(attack,decay)));
        CHECK(std::abs(audio.back()/voiceGain-expected)<.004);
    }
    const double atRelease=e.voice[0].env;
    e.off(60);
    elapsed=0;
    while(elapsed<int(release*rate)+200) {
        const auto audio=render(e,97);
        elapsed+=97;
        const double t=double(elapsed)/rate;
        const double expected=atRelease*std::max(0.,1-t/release);
        CHECK(std::abs(curve.releaseLevel(atRelease,t)-expected)<1e-7);
        CHECK(std::abs(audio.back()/voiceGain-expected)<.001);
    }
    CHECK(e.voice[0].key<0);
    return true;
}

static bool zeroDurations(int rate) {
    Engine e;
    source(e,rate,false);
    auto& z=e.bank.zones.front();
    z.attack=z.decay=z.release=0;
    z.sustainLevel=75;
    e.cfg.p[Sustain]=72;
    const auto model=PlayEnvelope::from(e.cfg.p,z,z);
    CHECK(model.heldLevel(0)==.75 && model.releaseLevel(.75,0)==0);
    e.on(60,1);
    render(e,1);
    CHECK(e.voice[0].env==.75);
    e.off(60);
    render(e,1);
    CHECK(e.voice[0].key<0);
    return true;
}

int main() {
    for(int rate : {44100,96000}) {
        if(!filterMeasurements(rate) || !switchingFilter(rate) || !zeroDurations(rate))return 1;
        for(bool authored : {false,true})
            for(bool early : {false,true})
                if(!envelopeMeasurement(rate,authored,early))return 1;
    }
    std::cout<<"Four measured filter responses, mode switches, and panel/SFZ envelopes at 44.1/96 kHz OK\n";
}
