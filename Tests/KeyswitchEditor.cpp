#include "../Source/KeyswitchEditor.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(){
    Layers rack;rack.prepare(48000);
    auto sample=[](string){Sample s;s.l.resize(4096);return s;};
    rack.part[0].bank=parse("<global> sw_lokey=12 sw_hikey=18 sw_default=12 "
        "<region> key=60 sw_last=12 sample=a "
        "<region> key=60 sw_last=14 sample=b "
        "<region> key=61 sw_last=16 sw_down=16 sample=c",sample);
    rack.part[1].bank=parse("<region> key=64 sw_last=14 sample=d "
        "<region> key=65 sw_previous=67 sample=e",sample);
    rack.reset();KeyswitchMapping map;KeyswitchInput input;
    CHECK(map.authored(14)==14&&!map.changed());
    CHECK(map.assign(rack,14,30)&&map.changed());
    CHECK(map.authored(14)==-1&&map.authored(30)==14);
    CHECK(!map.assign(rack,12,30)); // assigned destination
    CHECK(!map.assign(rack,12,60)); // playable
    CHECK(!map.assign(rack,12,17)); // reserved range gap
    CHECK(!map.assign(rack,12,67)); // previous-note condition
    CHECK(!map.assign(rack,16,31)); // momentary/persistent combined
    CHECK(!map.assign(rack,17,31)); // unassigned gap
    CHECK(!map.assign(rack,14,128));
    CHECK(input.down(0,30,map.authored(30))==14&&input.busy());
    rack.on(14,1);CHECK(rack.part[0].domainSelection[0]==15&&rack.part[1].legacyArticulation==14);
    CHECK(input.up(0,30)==14&&!input.busy());rack.off(14);
    CHECK(!rack.part[0].notes[14].down);
    CHECK(input.down(2,14,map.authored(14))==-1&&!input.busy());
    CHECK(input.up(2,14)==-1);
    // MIDI learn note-on is consumed, as are repeats and its release.
    CHECK(input.down(0,31,-1)==-1&&!input.busy());
    CHECK(map.assign(rack,14,31));
    CHECK(input.down(0,31,map.authored(31))==-1);
    CHECK(input.up(0,31)==-1);
    CHECK(input.down(0,31,map.authored(31))==14);
    CHECK(input.down(1,31,map.authored(31))==14);
    input.clear(0);CHECK(input.busy()&&input.up(0,31)==-2&&input.up(1,31)==14);
    CHECK(map.assign(rack,14,14)&&!map.changed()&&map.authored(14)==14);
    input.clear();CHECK(!input.busy());
    std::cout<<"Persistent keyswitch remapping, collisions, layered latches and MIDI ownership OK\n";
}
