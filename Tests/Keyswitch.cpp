#include "../Source/Layers.h"
#include "../Source/MidiTools.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
static Sample sample(string){Sample s;s.l.assign(4096,.25f);return s;}
static int hits(const Engine& e,int z){
    return int(std::count_if(std::begin(e.voice),std::end(e.voice),[&](const Voice& v){
        return v.key>=0 && v.region==z;
    }));
}
int main(){
    CHECK(switchKey("C-1")==0&&switchKey("G9")==127&&switchKey("db0")==13);
    Engine e;e.prepare(48000);
    e.bank=parse("<global> sw_lokey=C0 sw_hikey=16 sw_default=12 "
                 "<group> key=60 sw_last=C0 sw_label=Long sustain <region> sample=a "
                 "<group> key=60 sw_last=D0 sw_label=Short <region> sample=b "
                 "<region> trigger=release_key sample=c "
                 "<region> trigger=release sample=d",sample);
    e.reset();
    CHECK(e.bank.labels[12]=="Long sustain" && e.articulation==12);
    CHECK(e.bank.switches[12]&&e.bank.switches[13]&&e.bank.switches[16]&&!e.bank.switches[17]);
    e.on(60,1);CHECK(hits(e,0)==1&&hits(e,1)==0);
    e.on(14,1);e.off(14);CHECK(e.articulation==14&&hits(e,0)==1);
    e.on(60,1);CHECK(hits(e,1)==1);
    e.pedal(true);e.on(13,1);e.off(13);CHECK(e.articulation==13);
    e.off(60);CHECK(hits(e,2)==1&&hits(e,3)==0);
    e.pedal(false);CHECK(hits(e,3)==1);
    e.on(60,1);CHECK(hits(e,0)==1&&hits(e,1)==1);
    CHECK(e.notes[13].next==0&&e.notes[14].next==0);
    e.reset();CHECK(e.articulation==12);e.on(60,1);CHECK(hits(e,0)==1);

    // Independent inherited ranges: a choice in one group cannot disable the other.
    e.bank=parse("<master> sw_lokey=0 sw_hikey=2 sw_default=0 "
                 "<group> key=60 <region> sw_last=0 sample=a <region> sw_last=2 sample=b "
                 "<master> sw_lokey=125 sw_hikey=127 sw_default=127 "
                 "<group> key=60 <region> sw_last=127 sample=c <region> sw_last=125 sample=d",sample);
    e.reset();e.on(60,1);CHECK(hits(e,0)==1&&hits(e,2)==1);
    e.on(2,1);e.off(2);e.on(60,1);CHECK(hits(e,1)==1&&hits(e,2)==2);
    e.on(125,1);e.off(125);e.on(60,1);CHECK(hits(e,1)==2&&hits(e,3)==1);
    e.on(126,1);e.off(126);e.on(60,1);CHECK(hits(e,1)==3&&hits(e,3)==1);

    // sw_previous is an ordinary note condition, not a reserved switch.
    e.bank=parse("<region> key=60 sample=a <region> key=62 sw_previous=60 sample=b "
                 "<region> key=62 sw_previous=60 trigger=release sample=c",sample);
    e.reset();CHECK(!e.bank.switches[60]);e.on(62,1);CHECK(hits(e,1)==0);
    e.on(60,1);e.off(60);e.on(62,1);CHECK(hits(e,1)==1);
    e.on(64,1);e.off(62);CHECK(hits(e,2)==1);
    e.reset();e.on(62,1);CHECK(hits(e,1)==0);

    // Momentary notes outside an explicit range may also be musical notes.
    e.bank=parse("<global> sw_lokey=12 sw_hikey=14 "
                 "<region> key=60 sample=a <region> key=62 sw_down=60 sample=b "
                 "<region> key=62 sw_up=60 sample=c",sample);
    e.reset();CHECK(!e.bank.switches[60]);e.on(60,1);CHECK(hits(e,0)==1);
    e.on(62,1);CHECK(hits(e,1)==1&&hits(e,2)==0);
    e.off(60);e.on(62,1);CHECK(hits(e,2)==1);

    // Legacy banks without declared ranges retain explicit controls, default and latch.
    e.bank=parse("<global> sw_default=24 <region> key=60 sw_last=24 sample=a "
                 "<region> key=60 sw_last=26 sample=b",sample);
    e.reset();e.on(60,1);CHECK(hits(e,0)==1);
    e.on(26,1);e.off(26);e.on(60,1);CHECK(hits(e,1)==1);
    e.bank=parse("<region> key=60 sw_last=24 sample=a",sample);
    e.reset();e.on(60,1);CHECK(hits(e,0)==0);
    e.on(24,1);e.off(24);e.on(60,1);CHECK(hits(e,0)==1);

    // MIDI performance tools pass control events directly and don't harmonise them.
    Layers rack; rack.prepare(48000);
    rack.part[0].bank=parse("<global> sw_lokey=12 sw_hikey=14 sw_default=12 "
                          "<region> key=60 sw_last=12 sample=a "
                          "<region> key=60 sw_last=14 sample=b",sample);
    rack.reset();MidiTools midi;midi.cfg.chord=1;midi.cfg.mode=1;
    midi.begin(rack,48000,120,false,0);
    midi.down(rack,14,1);midi.up(rack,14);
    CHECK(rack.part[0].articulation==14&&hits(rack.part[0],1)==0);
    midi.down(rack,60,1);midi.advance(rack,128,[](int){});
    CHECK(hits(rack.part[0],1)==1);
    midi.up(rack,60);
    for(const auto* op:{"sw_lokey=14 sw_hikey=12","sw_lokey=12","sw_previous=128",
                        "sw_last=C","sw_last=C2147483647","sw_last=12junk","sw_default=128","sw_lokey=0 sw_hikey=2 sw_last=3"}){
        bool failed=false;
        try{parse(string("<region> sample=a ")+op,sample);}catch(const std::exception&){failed=true;}
        CHECK(failed);
    }
    std::cout<<"Native keyswitch ranges, defaults, previous note, MIDI routing and release snapshots OK\n";
}
