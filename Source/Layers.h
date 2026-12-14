#pragma once
#include "RegionSourcePlayer.h"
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
    struct GainRamp {
        double value=1, target=1, step=0;
        int remaining=0;

        void set(double next,int frames,bool immediate){
            if(immediate){
                value=target=next;
                remaining=0;
            }else if(target!=next){
                target=next;
                remaining=frames;
                step=(target-value)/frames;
            }
        }
        float advance(){
            if(remaining>0){
                --remaining;
                value=remaining?value+step:target;
            }
            return float(value);
        }
    };
    GainRamp masterGain,speakerGain;
    int rampFrames=221;
    OutputLimiter limiter;
public:
    std::array<Engine,4> part;
    Mix mix;
    RegionSourcePlayer source;
    void prepare(double rate){
        source.reset();
        limiter.prepare(rate);
        for(auto& e:part)e.prepare(rate);
        smoothing=float(1-std::exp(-1/(.005*rate)));
        rampFrames=std::max(1,int(std::lround(.005*rate)));
        fresh=true;
    }
    // MIDI transport resync also calls reset; the dry monitor runs independently.
    void reset(){limiter.reset();for(auto& e:part)e.reset();}
    void update(const Settings& global,bool offline){
        limiter.update(global);
        masterGain.set(std::pow(10.,global.p[Master]/20.),rampFrames,fresh);
        speakerGain.set(global.mute?0.:1.,rampFrames,fresh);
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
                part[i].renderLayer(scratch[0],scratch[1],count);
                for(int c=0;c<2;c++){
                    auto* dst=c?r:l;
                    auto& gain=levels[i][c];
                    for(int j=0;j<count;j++){
                        gain+=(targets[i][c]-gain)*smoothing;
                        dst[j]+=scratch[c][j]*gain;
                    }
                }
            }
            const bool monitorSource=source.active();
            if(monitorSource)source.render(part[0],scratch[0],scratch[1],count);
            for (int j = 0; j < count; ++j) {
                const auto trim=masterGain.advance();
                l[j] = std::tanh(l[j]*trim);
                r[j] = std::tanh(r[j]*trim);
                if(monitorSource){
                    l[j]+=scratch[0][j]*trim;
                    r[j]+=scratch[1][j]*trim;
                }
                limiter.process(l[j],r[j]);
                const auto speaker=speakerGain.advance();
                l[j]*=speaker;
                r[j]*=speaker;
            }
            frames-=count;l+=count;r+=count;
        }
    }
};
}
