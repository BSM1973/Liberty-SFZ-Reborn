#include "../Source/Layers.h"
#include <iostream>

using namespace reborn;

#define CHECK(test) do { if (!(test)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #test << '\n'; return false; } } while (false)

using Audio = std::array<std::vector<float>,2>;

struct Instrument {
    Layers rack;
    Settings settings;

    Instrument(int rate,bool impulse=false,bool initiallyMuted=false,float initialDb=0) {
        rack.prepare(rate);
        settings.loop=!impulse;
        settings.mute=initiallyMuted;
        settings.p[Master]=initialDb;
        settings.routes=0;
        settings.p[Attack]=0;
        settings.p[Sustain]=100;
        settings.p[Texture]=0;
        settings.p[Motion]=0;
        settings.p[Fade]=0;
        settings.p[LimiterOn]=0;
        std::fill_n(settings.fx,FxCount,false);
        settings.fx[FxReverb]=impulse;
        for(int i=0;i<2;++i){
            Sample s;
            s.rate=rate;
            s.l.assign(impulse?32:256,.75f);
            s.r.assign(impulse?32:256,i==0?.125f:.375f);
            auto& bank=rack.part[i].bank;
            bank.samples.push_back(std::move(s));
            bank.zones.emplace_back();
        }
        rack.mix.layer[1].pan=100;
        rack.update(settings,false);
        rack.on(60,1);
    }

    Audio render(int frames,int block=4096) {
        Audio audio{std::vector<float>(frames),std::vector<float>(frames)};
        for(int i=0;i<frames;i+=block){
            rack.update(settings,false);
            rack.render(audio[0].data()+i,audio[1].data()+i,std::min(block,frames-i));
        }
        return audio;
    }
};

// On the left only layer A is audible. On the right both layers add.
static constexpr std::array<double,2> input{.75*.45,.5*.45};

static bool gain(int rate) {
    const int ramp=int(std::lround(.005*rate));
    Instrument instrument(rate);
    const auto steady=instrument.render(rate/20);
    for(int c=0;c<2;++c)CHECK(std::abs(steady[c].back()-std::tanh(input[c]))<1.e-6);

    instrument.settings.p[Master]=-18;
    const auto down=instrument.render(ramp/2,17);
    const double low=std::pow(10.,-18./20.);
    auto checkLevel=[](int c,float sample,double trim){return std::abs(sample-std::tanh(input[c]*trim))<2.e-5;};
    for(int c=0;c<2;++c)
        for(size_t i=0;i<down[c].size();++i)
            CHECK(checkLevel(c,down[c][i],1+(low-1)*(i+1)/ramp));

    // Reverse automation mid-ramp. Tight host blocks republish the same target.
    const double reached=1+(low-1)*down[0].size()/ramp;
    instrument.settings.p[Master]=6;
    const double high=std::pow(10.,6./20.);
    const auto up=instrument.render(ramp+41,13);
    for(int c=0;c<2;++c)
        for(int i=0;i<int(up[c].size());++i)
            CHECK(checkLevel(c,up[c][i],reached+(high-reached)*std::min(i+1,ramp)/ramp));

    instrument.settings.p[Master]=-60;
    const auto quiet=instrument.render(ramp+1);
    for(int c=0;c<2;++c)CHECK(checkLevel(c,quiet[c].back(),.001));
    return true;
}

static bool mute(int rate) {
    const int ramp=int(std::lround(.005*rate));
    Instrument instrument(rate,false,false,12);
    // Keep the limiter reducing gain through the mute so the entire fade is
    // proportional to the limited output, including its very first samples.
    instrument.settings.p[LimiterOn]=1;
    instrument.settings.p[LimiterThreshold]=-12;
    instrument.settings.p[LimiterRelease]=10;
    const double ceiling=std::pow(10.,-12./20.);
    const auto steady=instrument.render(rate/5);
    const double trim=std::pow(10.,12./20.);
    const std::array<double,2> limited{ceiling,ceiling*std::tanh(input[1]*trim)/std::tanh(input[0]*trim)};
    for(int c=0;c<2;++c)CHECK(std::abs(steady[c].back()-limited[c])<1.e-6);

    instrument.settings.mute=true;
    const auto down=instrument.render(ramp+32,23);
    for(int c=0;c<2;++c){
        for(int i=0;i<ramp;++i)
            CHECK(std::abs(down[c][i]-limited[c]*(1.-double(i+1)/ramp))<2.e-5);
        for(size_t i=ramp-1;i<down[c].size();++i)CHECK(down[c][i]==0);
    }
    instrument.settings.mute=false;
    const auto up=instrument.render(ramp+32,29);
    for(int c=0;c<2;++c)
        for(int i=0;i<int(up[c].size());++i)
            CHECK(std::abs(up[c][i]-limited[c]*std::min(i+1,ramp)/ramp)<2.e-5);
    return true;
}

static bool reverbTail(int rate) {
    const int ramp=int(std::lround(.005*rate));
    Instrument reference(rate,true),muted(rate,true,true);
    const auto masked=muted.render(rate/20,11);
    reference.render(rate/20);
    for(const auto& channel:masked)
        for(float sample:channel)CHECK(sample==0);
    muted.settings.mute=false;
    const auto resumed=muted.render(rate/10,23);
    const auto wet=reference.render(rate/10);
    for(int c=0;c<2;++c){
        double energy=0;
        for(int i=ramp;i<int(wet[c].size());++i){
            CHECK(std::abs(resumed[c][i]-wet[c][i])<1.e-6);
            energy+=double(wet[c][i])*wet[c][i];
        }
        CHECK(energy>1.e-7);
    }
    return true;
}

int main() {
    for(int rate:{44100,96000})if(!gain(rate)||!mute(rate)||!reverbTail(rate))return 1;
    std::cout<<"Master trim, speaker mute, live automation, limiter and reverb tail verified at 44.1 and 96 kHz\n";
}
