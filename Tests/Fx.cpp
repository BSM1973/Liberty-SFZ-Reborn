#include "../Source/Layers.h"
#include <iostream>

using namespace reborn;
#define CHECK(condition) do { if (!(condition)) { std::cerr << __LINE__ << ": " #condition << '\n'; return 1; } } while (false)

static Settings only(int id) {
    Settings settings;
    std::fill(std::begin(settings.fx), std::end(settings.fx), false);
    settings.fx[id] = true;
    return settings;
}
static std::vector<double> render(Settings cfg, int rate, int frames, double frequency) {
    FxProcessor rack;
    rack.prepare(rate);
    rack.update(cfg.p,cfg.fx,cfg.order);
    std::vector<double> output(frames);
    for (int i = 0; i < frames; ++i) {
        double left = .2 * std::sin(fx::twoPi * frequency * i / rate), right = left;
        rack.process(left,right);
        output[i] = left;
    }
    return output;
}
static double toneLevel(const std::vector<double>& signal, double frequency, int rate) {
    std::complex<double> sum{};
    const int first = int(signal.size()/2);
    for (int i = first; i < int(signal.size()); ++i)
        sum += signal[i] * std::polar(1., -fx::twoPi*frequency*i/rate);
    return 2 * std::abs(sum)/(signal.size()-first);
}
static double difference(const std::vector<double>& a,const std::vector<double>& b) {
    double sum = 0;
    for (size_t i = a.size()/2; i < a.size(); ++i) sum += std::abs(a[i]-b[i]);
    return 2*sum/a.size();
}
int main() {
    fx::DelayLine line;
    line.prepare(8);
    line.write({2,4}); line.write({6,8});
    CHECK(line.tap(0,1.25)==5 && line.tap(1,1.75)==5);
    line.clear();
    CHECK(line.tap(0,1)==0 && line.tap(1,2)==0);
    for (int rate : {24000,48000}) {
        auto shifted = only(FxShimmer);
        shifted.p[ShimmerMix]=100;
        shifted.p[ShimmerFeedback]=0;
        for (int semitones : {0,7,12}) {
            shifted.p[ShimmerPitch]=float(semitones);
            const auto pitch = render(shifted,rate,rate,400);
            const double expected = 400 * std::exp2(semitones/12.);
            CHECK(toneLevel(pitch,expected,rate)>.19);
            if (semitones) CHECK(toneLevel(pitch,400,rate)<.005);
        }
        // A running crusher at zero mix must not overwrite the shimmer's delay or hold samples.
        auto dryCrusher=shifted; dryCrusher.fx[FxCrusher]=true; dryCrusher.p[CrusherMix]=0;
        std::swap(dryCrusher.order[FxCrusher],dryCrusher.order[FxShimmer]);
        CHECK(render(shifted,rate,rate/2,360)==render(dryCrusher,rate,rate/2,360));
        for (auto id : {FxChorus,FxPhaser,FxFlanger}) {
            auto mod=only(id);
            const int speed=id==FxChorus?ChorusRate:id==FxPhaser?PhaserRate:FlangerRate;
            const int depth=id==FxChorus?ChorusDepth:id==FxPhaser?PhaserDepth:FlangerDepth;
            mod.p[speed]=2; mod.p[depth]=100;
            const auto moving=render(mod,rate,rate*2,600);
            double periodicError=0;
            for (int i=rate; i<rate*3/2; ++i)
                periodicError=std::max(periodicError,std::abs(moving[i]-moving[i+rate/2]));
            CHECK(periodicError<.00002);
            mod.p[depth]=0;
            CHECK(difference(moving,render(mod,rate,rate*2,600))>.005);
        }
        auto eq=only(FxEq);
        eq.p[EqGain4]=6;
        CHECK(std::abs(toneLevel(render(eq,rate,rate,1450),1450,rate)-.2*std::pow(10.,6/20.))<.002);
    }
    auto delay=only(FxDelay); delay.p[Time]=0; delay.p[Echo]=100; delay.p[Feedback]=50;
    FxProcessor rack; rack.prepare(48000); rack.update(delay.p,delay.fx,delay.order);
    for (int i=0;i<3841;++i) {
        double left=i==0?1:0, right=left; rack.process(left,right);
        if (i==1920) CHECK(std::abs(left-1)<1e-6 && std::abs(right)<1e-6);
        if (i==3840) CHECK(std::abs(right-.5)<1e-6 && std::abs(left)<1e-6);
    }
    rack.reset();rack.update(delay.p,delay.fx,delay.order);
    for (int i=0;i<4000;++i) { double l=0,r=0;rack.process(l,r);CHECK(l==0 && r==0); }
    OutputLimiter limiter; Settings settings; settings.p[LimiterThreshold]=-6;
    limiter.prepare(48000); limiter.update(settings);
    float left=.9f,right=-.45f;
    limiter.process(left,right);
    CHECK(std::abs(left-std::pow(10.,-.3))<1e-6 && std::abs(right+left/2)<1e-6);
    settings.p[LimiterOn]=0;limiter.update(settings);
    left=.8f;right=-.4f;limiter.process(left,right);CHECK(left==.8f&&right==-.4f);
    std::cout << "Stereo FX, modulation periods, shimmer pitch, EQ and master ceiling OK\n";
}
