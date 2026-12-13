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
class Layers {
    float scratch[2][256]{},levels[4][2]{},targets[4][2]{};
    bool fresh=true;
    float smoothing=1;
    float limiterGain=1;
    double sampleRate=44100;
public:
    std::array<Engine,4> part;
    Mix mix;
    void prepare(double rate){
        sampleRate=rate;limiterGain=1;
        for(auto& e:part)e.prepare(rate);
        smoothing=float(1-std::exp(-1/(.005*rate)));
        fresh=true;
    }
    void reset(){for(auto& e:part)e.reset();}
    void update(const Settings& global,bool offline){
        bool solo=false;
        for(int i=0;i<4;i++)if(!part[i].bank.zones.empty()&&mix.layer[i].solo)solo=true;
        for(int i=0;i<4;i++){
            auto& e=part[i];const auto& ch=mix.layer[i];
            e.cfg=global;e.cfg.p[Transpose]+=ch.cents*.01f;e.offline=offline;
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
            const auto& cfg=part[0].cfg;
            const bool limit=cfg.p[LimiterOn]>=.5f;
            const float ceiling=std::pow(10.f,cfg.p[LimiterThreshold]/20.f);
            const float release=float(std::exp(-1.0/(sampleRate*cfg.p[LimiterRelease]*.001)));
            for(int j=0;j<count;j++){
                float peak=std::max(std::abs(l[j]),std::abs(r[j]));
                float wanted=limit&&peak>ceiling?ceiling/peak:1.f;
                if(wanted<limiterGain)limiterGain=wanted;
                else limiterGain=release*limiterGain+(1-release)*wanted;
                l[j]=std::tanh(l[j]*limiterGain);r[j]=std::tanh(r[j]*limiterGain);
            }
            frames-=count;l+=count;r+=count;
        }
    }
};
}
