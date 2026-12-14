#include "../Source/Layers.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(){
    Layers rack;Settings cfg;
    for(int i=0;i<4;i++){
        auto& b=rack.part[i].bank;
        Sample s;s.l.assign(100000,.12f*(i+1));b.samples.push_back(std::move(s));
        b.zones.emplace_back();b.zones[0].loop=true;
    }
    rack.prepare(44100);
    auto& m=rack.mix;
    m.morph=true;
    for(int corner=0;corner<4;corner++){
        m.x=float(corner%2);m.y=float(corner/2);
        for(int i=0;i<4;i++)CHECK(m.weight(i)==(corner==i?1:0));
    }
    m.x=m.y=.5f;CHECK(m.weight(0)==.5f&&m.weight(3)==.5f);
    m.morph=false;
    m.layer[0].hi=59;m.layer[1].lo=60;m.layer[2].lo=64;m.layer[3].lo=67;
    rack.part[3].bank.switches[24]=true;rack.part[3].bank.sticky[24]=true;
    rack.update(cfg,false);rack.on(24,1);CHECK(rack.part[3].articulation==24);
    rack.reset();rack.on(59,1);CHECK(rack.part[0].voice[0].key==59&&rack.part[1].voice[0].key<0);
    m.layer[0].hi=40;rack.off(59);CHECK(rack.part[0].voice[0].released);
    rack.reset();m.layer[0].hi=127;m.layer[1].cents=1200;
    m.layer[2].solo=true;m.layer[2].pan=100;
    rack.update(cfg,false);rack.on(67,.8f);
    float l[5003],r[5003];
    rack.render(l,r,5003);
    CHECK(std::abs(rack.part[1].voice[0].step/rack.part[0].voice[0].step-2)<1e-6);
    CHECK(std::abs(l[5002])<.00001f&&std::abs(r[5002])>.01f);
    m.layer[2].mute=true;rack.update(cfg,false);rack.render(l,r,5003);
    CHECK(std::abs(r[5002])<.00001f);
    m.layer[2].solo=false;m.morph=true;m.x=m.y=0;
    rack.update(cfg,false);rack.render(l,r,5003);auto first=l[5002];
    m.x=m.y=1;rack.update(cfg,false);rack.render(l,r,5003);
    CHECK(l[5002]>first&&first>0);
    auto loud=l[5002];m.layer[3].db=-12;rack.update(cfg,false);rack.render(l,r,5003);
    CHECK(l[5002]>0&&l[5002]<loud*.4f);
    rack.reset();m=Mix{};m.layer[2].lo=64;m.layer[3].hi=62;
    cfg.legato=true;cfg.p[Glide]=200;rack.update(cfg,false);
    rack.on(60,.7f);rack.render(l,r,128);rack.on(67,.8f);rack.render(l,r,128);
    CHECK(rack.part[0].performanceKey().note==67 && rack.part[1].performanceKey().note==67);
    CHECK(rack.part[2].performanceKey().note==67 && rack.part[3].performanceKey().note==60);
    rack.off(67);rack.render(l,r,128);
    CHECK(rack.part[0].performanceKey().note==60 && rack.part[1].performanceKey().note==60);
    CHECK(rack.part[2].performanceKey().note<0 && rack.part[3].performanceKey().note==60);
    CHECK(rack.part[3].notes[60].next==1);
    std::cout<<"Four layers, independent legato on splits, XY, MIDI, gain, pan, tuning, mute and solo OK\n";
}
