#include "../Source/Layers.h"
#include <complex>
#include <iostream>

using namespace reborn;

#define CHECK(test) do { if (!(test)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #test << '\n'; return false; } } while (false)

using Stereo = std::array<std::vector<float>,2>;

// Exercise the same global parameter update and stereo output as the processor.
// The source is quiet enough to stay under the limiter. Left/right levels differ.
struct Instrument {
    Layers rack;
    Settings settings;

    Instrument(int rate,double frequency) {
        rack.prepare(rate);
        Sample sample;
        sample.rate=rate;
        for(int i=0;i<rate;++i){
            const float value=frequency>0 ? float(std::sin(tau*frequency*i/rate)) : float(i<32);
            sample.l.push_back(.85f*value);
            sample.r.push_back(.65f*value);
        }
        auto& bank=rack.part[0].bank;
        bank.samples.push_back(std::move(sample));
        bank.zones.emplace_back();
        settings.loop=true;
        settings.routes=0;
        std::fill_n(settings.fx,FxCount,false);
        settings.p[Attack]=0;settings.p[Sustain]=100;settings.p[Fade]=0;
        settings.p[Texture]=0;settings.p[Motion]=0;settings.p[Resonance]=0;settings.p[Cutoff]=18000;
        rack.update(settings,false);
        rack.on(60,1);
    }

    Stereo render(int frames) {
        rack.update(settings,false);
        Stereo audio{std::vector<float>(frames),std::vector<float>(frames)};
        rack.render(audio[0].data(),audio[1].data(),frames);
        return audio;
    }
};

// The final half of each window is steady-state and contains complete cycles.
static double spectralLevel(const std::vector<float>& audio,int rate,double frequency) {
    std::complex<double> sum{};
    const auto first=audio.size()/2;
    for(size_t i=first;i<audio.size();++i)
        sum+=double(audio[i])*std::polar(1.,-tau*frequency*i/rate);
    return 2*std::abs(sum)/(audio.size()-first);
}

static double measuredPitch(const std::vector<float>& audio,int rate) {
    int count=0;
    double first=0,last=0;
    for(size_t i=audio.size()/4;i+1<audio.size();++i){
        if(audio[i]>0 || audio[i+1]<=0)continue;
        last=double(i)-audio[i]/double(audio[i+1]-audio[i]);
        if(count++==0)first=last;
    }
    return count>1 ? rate*(count-1)/(last-first) : 0.;
}

static bool characterAndTexture(int rate) {
    Instrument tone(rate,2500);
    tone.settings.p[Cutoff]=1600;
    tone.settings.p[Character]=0;
    const auto dark=tone.render(rate/5);
    tone.settings.p[Character]=100;
    const auto bright=tone.render(rate/5);
    tone.settings.p[Character]=0;
    const auto back=tone.render(rate/5);
    for(int c=0;c<2;++c){
        const double low=spectralLevel(dark[c],rate,2500);
        const double high=spectralLevel(bright[c],rate,2500);
        CHECK(low>.0001 && high>low*12);
        CHECK(std::abs(spectralLevel(back[c],rate,2500)-low)<1.e-6);
    }

    Instrument sine(rate,500);
    const auto clean=sine.render(rate/5);
    sine.settings.p[Texture]=100;
    const auto saturated=sine.render(rate/5);
    for(int c=0;c<2;++c){
        const double dry=spectralLevel(clean[c],rate,1500)/spectralLevel(clean[c],rate,500);
        const double wet=spectralLevel(saturated[c],rate,1500)/spectralLevel(saturated[c],rate,500);
        CHECK(std::isfinite(dry) && wet>dry*3 && wet>.04);
    }
    return true;
}

static bool motion(int rate) {
    Instrument sine(rate,500);
    sine.settings.shape=3;  // Square LFO at 2 Hz: one stable pitch per quarter second.
    sine.settings.p[Rate]=2;sine.settings.p[Depth]=100;sine.settings.p[Lag]=0;
    const auto neutral=sine.render(rate/4);
    sine.settings.p[Motion]=100;
    const auto down=sine.render(rate/4);
    const auto up=sine.render(rate/4);
    sine.settings.p[Depth]=0;
    const auto noDepth=sine.render(rate/4);
    for(int c=0;c<2;++c){
        CHECK(std::abs(measuredPitch(neutral[c],rate)-500.)<.05);
        CHECK(std::abs(measuredPitch(down[c],rate)-500.*std::exp2(-20./1200))<.05);
        CHECK(std::abs(measuredPitch(up[c],rate)-500.*std::exp2(20./1200))<.05);
        CHECK(std::abs(measuredPitch(noDepth[c],rate)-500.)<.05);
    }
    return true;
}

static Stereo tail(int rate,bool active,int mix,int space) {
    Instrument pulse(rate,0);
    pulse.settings.fx[FxReverb]=active;
    pulse.settings.p[Room]=float(mix);pulse.settings.p[Space]=0;
    pulse.render(rate/100); // Change Space after the excitation, before the first reflection.
    pulse.settings.p[Space]=float(space);
    return pulse.render(rate/2);
}

static double energy(const std::vector<float>& audio) {
    double sum=0;
    for(const double sample:audio)sum+=sample*sample;
    return sum;
}

static bool space(int rate) {
    const auto close=tail(rate,true,50,0);
    const auto far=tail(rate,true,50,100);
    for(int c=0;c<2;++c){
        CHECK(energy(close[c])>1.e-5);
        // Space scales the 50% reverb mix from 25% to 75% in this impulse's tail.
        CHECK(std::abs(std::sqrt(energy(far[c])/energy(close[c]))-3.)<.015);
    }
    CHECK(tail(rate,false,50,0)==tail(rate,false,50,100));
    CHECK(tail(rate,true,0,0)==tail(rate,true,0,100));
    return true;
}

int main() {
    for(int rate : {44100,96000})
        if(!characterAndTexture(rate)||!motion(rate)||!space(rate))return 1;
    std::cout<<"Four performance macros measured on both channels, including live edits, at 44.1 and 96 kHz OK\n";
}
