#include "../Source/ArticulationManager.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
static Sample sample(string){Sample s;s.l.resize(4096);return s;}
int main(){
    Layers rack;rack.prepare(48000);
    auto& a=rack.part[0];auto& b=rack.part[1];
    a.bank=parse("<master> sw_lokey=12 sw_hikey=16 sw_default=12 "
                 "<region> key=60 sw_last=12 sample=a "
                 "<region> key=60 sw_last=14 sw_down=60 sample=b "
                 "<master> sw_lokey=14 sw_hikey=18 sw_default=18 "
                 "<region> key=61 sw_last=14 sample=c "
                 "<region> key=61 sw_last=18 sample=d "
                 "<master> <region> key=62 sw_previous=60 sample=e",sample);
    b.bank=parse("<global> sw_default=12 <region> key=65 sw_last=12 sample=f "
                 "<region> key=65 sw_last=14 sample=g",sample);
    rack.reset();std::array<std::uint32_t,4> generation{10,20,30,40};
    ArticulationDisplay display;ArticulationLayerState x,y;
    auto read=[&]{display.publish(rack);return display.read(0,x)&&display.read(1,y);};
    CHECK(read()&&x.ready(a.bank.articulations[0])&&x.selected(a.bank.articulations[3]));
    CHECK(y.selected(b.bank.articulations[0]));
    CHECK(applyArticulationCommand(rack,generation,{10,0,0,14}));
    CHECK(read()&&x.selected(a.bank.articulations[1])&&!x.ready(a.bank.articulations[1]));
    CHECK(x.selected(a.bank.articulations[3])&&!x.selected(a.bank.articulations[2]));
    CHECK(y.selected(b.bank.articulations[0])&&!y.selected(b.bank.articulations[1]));
    CHECK(a.previousNote==-1&&!a.notes[14].down);
    rack.on(60,1);CHECK(read()&&x.ready(a.bank.articulations[1])&&x.ready(a.bank.articulations[4]));
    rack.off(60);CHECK(read()&&!x.ready(a.bank.articulations[1])&&x.ready(a.bank.articulations[4]));
    // Host MIDI still broadcasts across overlapping domains and layers.
    rack.on(14,1);rack.off(14);CHECK(read()&&x.selected(a.bank.articulations[2])&&y.selected(b.bank.articulations[1]));
    CHECK(applyArticulationCommand(rack,generation,{20,1,-1,12}));
    CHECK(read()&&y.selected(b.bank.articulations[0])&&x.selected(a.bank.articulations[2]));
    CHECK(!applyArticulationCommand(rack,generation,{9,0,0,12}));
    CHECK(!applyArticulationCommand(rack,generation,{10,0,0,13}));
    CHECK(!applyArticulationCommand(rack,generation,{10,0,99,12}));
    CHECK(!applyArticulationCommand(rack,generation,{20,1,-2,12}));
    ArticulationQueue q;ArticulationCommand cmd;
    for(int i=0;i<64;++i)CHECK(q.push({10,0,0,i}));
    CHECK(!q.push({}));
    for(int i=0;i<64;++i){CHECK(q.pop(cmd));CHECK(cmd.note==i);}
    CHECK(!q.pop(cmd));CHECK(q.push({10,0,0,12}));q.discard();CHECK(!q.pop(cmd));
    CHECK(q.push({10,0,0,12}));++generation[0];CHECK(q.pop(cmd));CHECK(!applyArticulationCommand(rack,generation,cmd));
    rack.reset();CHECK(read()&&x.selected(a.bank.articulations[0])&&y.selected(b.bank.articulations[0]));
    std::cout<<"Articulation manager layer/domain isolation, conditional state, MIDI and stale commands OK\n";
}
