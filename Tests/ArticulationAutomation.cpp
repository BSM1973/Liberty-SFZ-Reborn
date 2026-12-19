#include "../Source/ArticulationAutomation.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(){
    Layers rack;rack.prepare(48000);
    auto sample=[](string){Sample s;s.l.resize(4096);return s;};
    rack.part[0].bank=parse("<master> sw_lokey=12 sw_hikey=16 sw_default=12 "
        "<region> key=60 sw_last=12 sample=a "
        "<region> key=60 sw_last=14 sample=b "
        "<master> sw_lokey=14 sw_hikey=18 sw_default=18 "
        "<region> key=61 sw_last=14 sample=c "
        "<region> key=61 sw_last=18 sample=d",sample);
    rack.part[1].bank=parse("<global> sw_default=12 <region> key=62 sw_last=12 sample=e "
        "<region> key=62 sw_last=14 sample=f",sample);
    rack.reset();std::array<std::uint32_t,4> generation{1,2,3,4};
    ArticulationAutomation a;
    CHECK(a.bind(rack,0,1,{0,14}));
    CHECK(a.bind(rack,0,16,{1,14}));
    CHECK(a.bind(rack,1,1,{-1,14}));
    CHECK(!a.bind(rack,0,17,{0,14})&&!a.bind(rack,0,0,{0,14}));
    CHECK(!a.bind(rack,0,1,{0,13})&&!a.bind(rack,0,1,{99,14}));
    CHECK(a.configureCC(0,20)&&a.configureCC(1,102));
    CHECK(!a.configureCC(1,20)&&!a.configureCC(0,64)&&!a.configureCC(0,1)&&!a.configureCC(0,120));
    CHECK(a.controller(rack,generation,20,1));
    ArticulationLayerState current;current.capture(rack.part[0]);
    CHECK(current.selections[0]==15&&current.selections[1]==19);
    CHECK(rack.part[1].legacyArticulation==12);
    CHECK(!rack.part[0].notes[14].down&&rack.part[0].previousNote==-1);
    CHECK(a.controller(rack,generation,20,16)&&rack.part[0].domainSelection[1]==15);
    CHECK(a.controller(rack,generation,102,1)&&rack.part[1].legacyArticulation==14);
    CHECK(!a.controller(rack,generation,20,0)&&!a.controller(rack,generation,20,17));
    CHECK(!a.controller(rack,generation,1,1)&&!a.controller(rack,generation,64,1));
    ArticulationAutomationCursor cursor;
    CHECK(!cursor.change(0,0)&&cursor.change(0,1)&&!cursor.change(0,1));
    CHECK(!cursor.change(0,0)&&cursor.change(0,1));cursor.forget(0);CHECK(cursor.change(0,1));
    // A held musical note, conditions and current voices are not retriggered.
    rack.on(60,.8f);CHECK(rack.part[0].notes[60].down);
    CHECK(a.select(rack,generation,0,1)&&rack.part[0].notes[60].down);
    rack.off(60);
    ArticulationAutomation copy;copy.restore(rack,a);
    CHECK(copy.layers[0].cc==20&&copy.layers[0].slots[15].domain==1);
    CHECK(copy.clear(0,16)&&!copy.select(rack,generation,0,16));
    rack.part[0].bank={};copy.restore(rack,a);
    CHECK(!copy.layers[0].slots[0].valid()&&!copy.layers[0].slots[15].valid());
    CHECK(copy.layers[1].slots[0].valid());
    std::cout<<"Automation slots, layer/domain isolation, safe CCs, host changes, and recall validation OK\n";
}
