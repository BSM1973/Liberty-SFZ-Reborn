#include "../Source/Engine.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(){
    Engine e;e.prepare(44100);
    auto sample=[](string){Sample s;s.l.assign(4000,.25f);return s;};
    e.bank=parse("<global> sw_default=C2 sw_lokey=C2 sw_hikey=D2 "
                 "<region> sw_last=C2 sw_label=Soft keys key=C4 sample=a "
                 "<region> sw_last=D2 key=C4 sample=b "
                 "<region> sw_down=F2 key=61 sample=c "
                 "<region> sw_up=F2 key=61 sample=d",sample);
    e.reset();CHECK(e.articulation==36&&e.bank.labels[36]=="Soft keys");
    e.on(60,.7f);CHECK(e.region==0&&e.voice[1].key==-1);
    e.on(38,1);e.off(38);e.on(60,.7f);CHECK(e.region==1&&e.voice[2].key==-1);
    e.on(41,1);e.on(61,1);CHECK(e.region==2);
    e.off(41);e.on(61,1);CHECK(e.region==3);
    e.bank=parse("<group> key=60 <region> hirand=0.5 sample=a "
                 "<region> lorand=0.5 sample=b",sample);
    int hits=0;
    for(int i=0;i<512;i++){
        e.reset();e.on(60,.8f);
        CHECK(e.voice[0].key==60&&e.voice[1].key==-1);
        hits+=e.region;
    }
    CHECK(hits>180&&hits<332);
    e.bank=parse("<group> loop_mode=one_shot <region> key=46 off_by=8 sample=open "
                 "<region> key=42 group=8 sample=closed "
                 "<region> key=42 group=8 off_by=8 sample=room",sample);
    e.reset();float l[512],r[512];
    e.on(46,1);e.render(l,r,512);e.on(42,1);e.render(l,r,512);
    CHECK(e.voice[0].key==-1&&e.voice[1].key==42&&e.voice[2].key==42);
    std::cout<<"Switches, random selection and drum choke OK\n";
}
