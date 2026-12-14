#pragma once
#include "Engine.h"
namespace reborn {
struct Layer {
    int lo=0,hi=127;
    float db=0,pan=0,cents=0;
    bool mute=false,solo=false;
};
struct Mix {
    std::array<Layer,4> layer{};
    bool morph=false;
    float x=.5f,y=.5f;
    float weight(int i)const{
        if(!morph)return 1;
        return std::sqrt((i&1?x:1-x)*(i&2?y:1-y));
    }
};
class OutputLimiter {
    double rate = 44100, release = 0, ceiling = 1, gain = 1;
    bool enabled = false;
public:
    void prepare(double sampleRate) { rate = sampleRate; reset(); }
    void reset() { gain = 1; }
    void update(const Settings& settings) {
        enabled = settings.p[LimiterOn] >= .5f;
        ceiling = std::pow(10., settings.p[LimiterThreshold] / 20.);
        release = std::exp(-1000 / (rate * settings.p[LimiterRelease]));
        if (!enabled) reset();
    }
    void process(float& left, float& right) {
        if (!enabled) return;
        const double peak = std::max(std::abs(left), std::abs(right));
        const double target = peak > ceiling ? ceiling / peak : 1;
        gain = target < gain ? target : target + release * (gain - target);
        left = float(left * gain);
        right = float(right * gain);
    }
};
class Layers {
    float scratch[2][256]{},levels[4][2]{},targets[4][2]{};
    bool fresh=true;
    float smoothing=1;
    OutputLimiter limiter;
public:
    std::array<Engine,4> part;
    Mix mix;
    void prepare(double rate){
        limiter.prepare(rate);
        for(auto& e:part)e.prepare(rate);
        smoothing=float(1-std::exp(-1/(.005*rate)));
        fresh=true;
    }
    void reset(){limiter.reset();for(auto& e:part)e.reset();}
    void update(const Settings& global,bool offline){
        limiter.update(global);
        bool solo=false;
        for(int i=0;i<4;i++)if(!part[i].bank.zones.empty()&&mix.layer[i].solo)solo=true;
        for(int i=0;i<4;i++){
            auto& e=part[i];const auto& ch=mix.layer[i];
            e.setSettings(global);e.cfg.p[Transpose]+=ch.cents*.01f;e.offline=offline;
            float amount=ch.mute||(solo&&!ch.solo)?0.f:mix.weight(i)*std::pow(10.f,ch.db*.05f);
            for(int c=0;c<2;c++){
                targets[i][c]=amount*std::min(1.f,1.f+(c?1.f:-1.f)*ch.pan*.01f);
                if(fresh||e.bank.zones.empty())levels[i][c]=targets[i][c];
            }
        }
        fresh=false;
    }
    bool reserved(int n)const{
        for(auto& e:part)if(e.bank.switches[n])return true;
        return false;
    }
    void on(int n,float velocity){
        if(n<0||n>127)return;
        for(int i=0;i<4;i++){
            auto& e=part[i];auto& l=mix.layer[i];
            if(!e.bank.zones.empty()&&(e.bank.switches[n]||(n>=l.lo&&n<=l.hi)))e.on(n,velocity);
        }
    }
    void off(int n){for(auto& e:part)e.off(n);}
    void render(float* l,float* r,int frames){
        while(frames>0){
            int count=std::min(256,frames);
            std::fill_n(l,count,0.f);std::fill_n(r,count,0.f);
            for(int i=0;i<4;i++){
                if(part[i].bank.zones.empty())continue;
                part[i].render(scratch[0],scratch[1],count,true);
                for(int c=0;c<2;c++){
                    auto* dst=c?r:l;
                    auto& gain=levels[i][c];
                    for(int j=0;j<count;j++){
                        gain+=(targets[i][c]-gain)*smoothing;
                        dst[j]+=scratch[c][j]*gain;
                    }
                }
            }
            for (int j = 0; j < count; ++j) {
                l[j] = std::tanh(l[j]);
                r[j] = std::tanh(r[j]);
                limiter.process(l[j],r[j]);
            }
            frames-=count;l+=count;r+=count;
        }
    }
};
}
