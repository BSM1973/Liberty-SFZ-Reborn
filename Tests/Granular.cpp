#include "../Source/Engine.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
struct Trial {
    Engine e;
    float l[257],r[257];
    int frames=0,crossings=0,measured=0;
    double mid=0,side=0,last=0;
    explicit Trial(int rate=48000){
        e.prepare(rate);
        Sample s;s.rate=48000;
        for(int i=0;i<48000;i++)s.l.push_back(float(.5*std::sin(tau*440*i/48000.)));
        e.bank.samples.push_back(std::move(s));e.bank.zones.emplace_back();
        e.cfg.routes=0;
        for(bool& fx:e.cfg.fx)fx=false;
        auto* p=e.cfg.p;
        p[GranularOn]=1;p[Attack]=0;p[Sustain]=100;p[Release]=10;
        p[Motion]=p[Texture]=p[Fade]=0;p[Cutoff]=18000;
    }
    void run(int n){
        while(n>0){
            int k=std::min(n,257);n-=k;e.render(l,r,k);
            for(int i=0;i<k;i++){
                if(!std::isfinite(l[i]+r[i])||std::abs(l[i])>1||std::abs(r[i])>1)throw std::runtime_error("invalid frame");
                if(++frames>e.sr*.1){
                    crossings+=last<=0&&l[i]>0;measured++;
                    mid+=std::abs(l[i]+r[i]);side+=std::abs(l[i]-r[i]);
                }
                last=l[i];
            }
        }
    }
};
int main(){
    for(int rate:{44100,48000,96000})for(int pitch:{0,12,-12}){
        Trial t(rate);auto& e=t.e;
        e.cfg.p[Stretch]=pitch==0?200:100;
        e.cfg.p[GrainPitch]=float(pitch);
        e.on(60,.85f);
        const int length=rate*(pitch==0?2:1);
        t.run(length-1);
        CHECK(e.voice[0].key==60);
        double hz=t.crossings*e.sr/t.measured;
        std::cout<<rate<<" Hz, "<<length<<" frames, "<<pitch<<" st: "<<hz<<" Hz\n";
        CHECK(std::abs(hz-440*std::exp2(pitch/12.))<3);
        CHECK(t.mid>100&&t.side==0);
        t.run(4);CHECK(e.voice[0].key==-1);
    }
    Trial freeze;auto& e=freeze.e;
    e.on(60,1);freeze.run(13001);
    double at=e.voice[0].pos;
    e.cfg.p[GrainFreeze]=1;freeze.mid=0;freeze.run(96000);
    CHECK(e.voice[0].pos==at&&freeze.mid>100);
    e.cfg.p[GrainFreeze]=0;freeze.run(256);
    CHECK(std::abs(e.voice[0].pos-at-256)<.001);
    e.cfg.p[GrainFreeze]=1;freeze.run(64);e.off(60);freeze.run(512);
    CHECK(e.voice[0].key==-1);
    Trial texture;
    auto& t=texture.e;t.cfg.p[Spread]=100;t.cfg.p[Scatter]=200;
    t.cfg.p[GrainSize]=10;t.cfg.p[Stretch]=400;t.cfg.reverse=true;
    t.cfg.p[Start]=45;t.cfg.p[End]=46;t.cfg.loop=true;
    t.on(60,1);texture.run(24000);
    CHECK(texture.side>10);
    for(auto g:t.voice[0].grains.head)CHECK(g.pos>=21600&&g.pos<22080);
    t.cfg.p[GranularOn]=0;texture.run(512);CHECK(!t.voice[0].granular);
    Trial one;one.e.cfg.mode=1;one.e.cfg.p[GrainFreeze]=1;
    one.e.on(60,1);one.run(48004);CHECK(one.e.voice[0].key==-1);
    std::cout<<"Duration, pitch, freeze, stereo, reverse trim and release OK\n";
}
