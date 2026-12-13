#include "../Source/MidiTools.h"
#include <iostream>
#include <vector>
#include <tuple>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<" "<<#x<<"\n";return 1;}}while(false)
struct Trace {
    int pos=0,stops=0;
    bool reserved(int n)const{return n==36;}
    std::vector<std::tuple<int,int,int>> events;
    void on(int n,float v){events.emplace_back(pos,n,int(v*1000));}
    void off(int n){events.emplace_back(pos,n,0);}
    void reset(){++stops;}
};
int main(){
    MidiTools m;Trace t;
    auto run=[&](int n){m.advance(t,n,[&](int frames){t.pos+=frames;});};
    auto& p=m.cfg;
    p.chord=1;
    m.begin(t,48000,0,false,0);
    m.down(t,60,1);m.down(t,67,.7f);
    CHECK(t.events.size()==5);
    p.chord=0;m.up(t,60);
    CHECK(t.events.size()==7);m.up(t,67);CHECK(t.events.size()==10);
    p.scale=1;CHECK(p.quantise(61)==60&&p.quantise(66)==65);
    p.scale=0;p.mode=1;p.gate=50;p.chord=1;
    m.begin(t,48000,120,true,0);t.events.clear();
    m.down(t,60,1);
    for(int i=0;i<80;i++)run(251);
    CHECK(t.events.size()==7);
    int notes[]={60,64,67,60};
    for(int i=0;i<7;i++){
        auto [at,n,v]=t.events[i];CHECK(at==i*3000&&n==notes[i/2]&&v==(i%2?0:1000));
    }
    m.up(t,60);CHECK(m.current==-1&&t.events.size()==8);
    m.down(t,36,1);run(8000);m.up(t,36);
    CHECK(t.events.size()==10&&std::get<1>(t.events.back())==36);
    p.mode=2;p.chord=0;p.length=32;
    p.steps[31].pitch=12;p.steps[0].active=false;
    t.events.clear();t.pos=0;
    m.begin(t,48000,60,true,7.625);m.down(t,55,1);run(18001);
    CHECK(t.events.size()==2&&std::get<0>(t.events[0])==6000&&std::get<1>(t.events[0])==67);
    CHECK(m.current==0);
    m.begin(t,48000,120,true,8.+1./48000);run(6001);CHECK(m.current==1);
    m.begin(t,48000,120,false,0);CHECK(m.current==-1&&t.stops>0);
    p.sync=false;p.bpm=120;p.length=2;p.steps[0].active=true;
    p.steps[1].velocity=50;t.events.clear();t.pos=0;
    m.begin(t,48000,40,true,5);m.down(t,60,1);run(6001);
    CHECK(t.events.size()==3&&std::get<2>(t.events[2])==500);
    m.up(t,60);p.human=100;t.events.clear();t.pos=0;
    m.down(t,60,.75f);run(12000);
    CHECK(t.events.size()==4&&std::get<0>(t.events[2])>=6000&&std::get<0>(t.events[2])<=6721);
    CHECK(std::get<2>(t.events[0])!=750);
    p.length=32;p.vary(863);Pattern copy;
    CHECK(copy.parse(p.serialise())&&copy.serialise()==p.serialise());
    CHECK(!copy.parse("9 0 0 hang"));
    CHECK(p.steps[0].pitch==0&&p.steps[0].active&&p.gate<=88);
    for(int scale=0;scale<7;scale++)for(int root=0;root<12;root++){
        p.scale=scale;p.root=root;
        for(int i=0;i<128;i++){int k=p.quantise(i);CHECK(k>=0&&k<=127&&p.quantise(k)==k);}
    }
    std::cout<<"MIDI clock, chords, scales, keyswitches, step 32, gate, transport, humanisation and recall OK\n";
}
