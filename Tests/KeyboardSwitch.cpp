#include "../Source/KeyboardSwitchState.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
static Sample sample(string){Sample s;s.l.resize(4096);return s;}
int main(){
    Layers rack;rack.prepare(48000);
    auto& a=rack.part[0];
    a.bank=parse("<master> sw_lokey=12 sw_hikey=16 sw_default=12 "
                 "<region> key=60 sw_last=12 sw_label=Sustain sample=a "
                 "<region> key=60 sw_last=14 sw_label=Staccato sample=b "
                 "<region> key=62 sw_down=60 sw_label=Hold sample=c "
                 "<region> key=62 sw_previous=60 sample=d "
                 "<master> sw_lokey=124 sw_hikey=127 sw_default=127 "
                 "<region> key=63 sw_last=127 sw_label=High sample=e "
                 "<region> key=63 sw_last=125 sample=f",sample);
    rack.part[1].bank=parse("<global> sw_default=0 <region> key=64 sw_last=0 sample=g "
                            "<region> key=64 sw_last=2 sw_label=Other sample=h "
                            "<region> key=64 sw_up=3 sample=i",sample);
    rack.reset();
    KeyboardSwitchDisplay display;KeyboardSwitchState view;
    auto read=[&]{display.publish(rack);return display.read(view);};
    CHECK(read()&&view.isSelected(12)&&view.isSelected(127)&&view.isSelected(0));
    CHECK(a.bank.keyboardLabels[12]=="Sustain"&&a.bank.keyboardLabels[14]=="Staccato");
    CHECK(a.bank.keyboardRoles[12]==keyboardPersistent);
    CHECK(a.bank.switches[13]&&a.bank.keyboardRoles[13]==0);
    CHECK(!a.bank.switches[60]&&(a.bank.keyboardRoles[60]&(keyboardDown|keyboardPrevious))==(keyboardDown|keyboardPrevious));
    rack.on(14,1);rack.off(14);
    CHECK(read()&&view.isSelected(14)&&!view.isSelected(12)&&view.isSelected(127)&&view.isSelected(0));
    rack.on(13,1);rack.off(13);
    CHECK(read()&&!view.isSelected(13)&&!view.isSelected(14)&&view.isSelected(127));
    rack.on(125,1);rack.off(125);
    CHECK(read()&&view.isSelected(125)&&!view.isSelected(127));
    rack.on(60,1);CHECK(read()&&view.isHeld(60));
    a.pedal(true);rack.off(60);CHECK(read()&&!view.isHeld(60));
    rack.on(3,1);CHECK(read()&&view.isHeld(3));rack.off(3);CHECK(read()&&!view.isHeld(3));
    rack.on(2,1);rack.off(2);CHECK(read()&&view.isSelected(2)&&!view.isSelected(0));
    rack.reset();CHECK(read()&&view.isSelected(12)&&view.isSelected(127)&&view.isSelected(0)&&!view.isSelected(2));
    a.bank=Bank{};rack.part[1].bank=Bank{};rack.reset();
    CHECK(read()&&!view.isSelected(12)&&!view.isSelected(127)&&!view.isSelected(0));
    CHECK(!view.isSelected(-1)&&!view.isHeld(128));
    // Overlapping domains: an unassigned note in a range must not light
    // an assigned note in a different range whose latch has another value.
    a.bank=parse("<master> sw_lokey=10 sw_hikey=14 sw_default=12 "
                 "<region> sw_last=12 key=60 sample=a "
                 "<master> sw_lokey=12 sw_hikey=16 sw_default=16 "
                 "<region> sw_last=16 key=61 sample=b "
                 "<region> sw_last=14 key=61 sample=c",sample);
    rack.reset();CHECK(read()&&view.isSelected(12)&&view.isSelected(16)&&!view.isSelected(14));
    rack.on(14,1);rack.off(14);CHECK(read()&&view.isSelected(14)&&!view.isSelected(12)&&!view.isSelected(16));
    std::cout<<"Keyboard key roles, layer selections, momentary states, gaps and atomic snapshots OK\n";
}
