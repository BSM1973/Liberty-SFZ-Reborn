#include "../Source/Engine.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
static int active(const Engine& e,int note){
    return int(std::count_if(std::begin(e.voice),std::end(e.voice),[note](const Voice& v){
        return v.key==note && !v.released;
    }));
}
static Sample constant(string){
    Sample s;s.l.assign(40000,.25f);return s;
}
static int phraseTest(double rate){
    Engine e;
    e.prepare(rate);
    e.bank=parse("<group> ampeg_attack=1 loop_mode=loop_continuous <region> sample=a <region> sample=b",constant);
    e.cfg.legato=true;e.cfg.p[Glide]=200;e.cfg.p[Motion]=0;
    float l[512],r[512];
    e.on(60,.7f);e.render(l,r,512);
    const auto position=e.voice[0].pos, level=e.voice[0].env, age=e.voice[0].age;
    e.on(67,.8f);
    for(int i=0;i<2;++i){
        CHECK(e.voice[i].pos==position && e.voice[i].env==level && e.voice[i].age==age);
        CHECK(e.voice[i].slide==-7);
    }
    e.render(l,r,128);
    CHECK(std::abs(e.voice[0].env-level-128/rate)<1e-8 && e.voice[1].env==e.voice[0].env);
    CHECK(e.voice[0].step==e.voice[1].step);
    const double pitch=67+e.voice[0].slide;
    CHECK(pitch>60 && pitch<62);
    e.on(64,.5f);
    CHECK(std::abs(64+e.voice[0].slide-pitch)<1e-9 && e.voice[0].slide==e.voice[1].slide);
    e.render(l,r,64);
    e.off(64);
    CHECK(e.performanceKey().note==67 && active(e,67)==2 && e.performanceKey().input==102);
    e.on(55,.6f);e.off(67);
    CHECK(e.performanceKey().note==55 && active(e,55)==2);
    e.off(55);
    CHECK(e.performanceKey().note==60 && active(e,60)==2 && e.notes[60].next==1);
    e.render(l,r,128);
    CHECK(std::any_of(l,l+128,[](float x){return std::isfinite(x) && std::abs(x)>.0001f;}));
    e.off(60);CHECK(e.performanceKey().note<0 && active(e,60)==0);
    e.cfg.p[Glide]=0;
    e.on(62,.7f);e.render(l,r,32);e.on(65,.7f);
    for(const auto& v:e.voice)if(v.key==65)CHECK(v.slide==0);
    e.reset();CHECK(e.performanceKey().note<0 && e.mostRecentHeld()<0);

    e.cfg.legato=false;
    e.on(60,.6f);e.render(l,r,128);e.on(62,.8f);
    CHECK(active(e,60)==2 && active(e,62)==2);
    auto cfg=e.cfg;cfg.legato=true;e.setSettings(cfg);
    CHECK(active(e,60)==0 && active(e,62)==2);
    e.off(62);CHECK(active(e,60)==2);
    cfg.legato=false;e.setSettings(cfg);e.on(67,.8f);
    CHECK(active(e,60)==2 && active(e,67)==2);
    return 0;
}
static int mappingTest(){
    Engine e;e.prepare(44100);e.cfg.legato=true;
    e.bank=parse("<region> key=60 seq_length=2 seq_position=1 ampeg_attack=1 sample=a "
                 "<region> key=60 seq_length=2 seq_position=2 sample=b "
                 "<region> key=67 offset=100 ampeg_attack=0 sample=c "
                 "<region> key=36 loop_mode=one_shot sample=d "
                 "<region> key=67 trigger=release sample=r "
                 "<region> key=60 trigger=release_key sample=s",constant);
    float l[128],r[128];
    e.on(60,.7f);e.render(l,r,128);
    const double before=e.voice[0].env;
    e.on(67,.8f);
    CHECK(e.voice[0].region==2 && e.voice[0].pos==100 && e.voice[0].env==before);
    e.render(l,r,32);
    CHECK(std::abs(e.voice[0].env-before-32/44100.)<1e-8);
    e.on(36,1);e.on(80,1);e.off(80);
    CHECK(active(e,67)==1 && active(e,36)==1 && e.performanceKey().note==36);
    e.pedal(true);e.off(67);
    CHECK(e.voice[0].key==60 && e.voice[0].region==0 && e.notes[60].next==1);
    CHECK(active(e,36)==1 && active(e,67)==0);
    e.off(36);e.off(60);
    CHECK(e.voice[0].pedal && !e.voice[0].released);
    CHECK(std::count_if(std::begin(e.voice),std::end(e.voice),[](const Voice& v){return v.key>=0 && v.region==5;})==1);
    e.pedal(false);e.pedal(false);
    CHECK(e.voice[0].released && active(e,67)==1);
    e.on(60,.7f);CHECK(e.region==1 && e.performanceKey().note==60);
    // At a one-voice limit an outgoing release sample cannot evict the resumed melodic note.
    e.cfg.voices=1;e.reset();e.on(60,.8f);e.on(67,.9f);e.off(67);
    CHECK(e.voice[0].region==0 && e.voice[0].key==60 && !e.voice[0].released);
    e.reset();e.pedal(true);e.on(60,.8f);e.render(l,r,100);e.off(60);
    CHECK(e.voice[0].region==0 && e.voice[0].pedal);
    e.on(67,.9f);
    CHECK(e.voice[0].region==2 && e.voice[0].age==0 && e.voice[0].slide==0);
    e.reset();e.cfg.mode=1;e.on(60,.6f);e.on(67,.8f);e.off(67);
    CHECK(e.voice[0].key==67 && e.notes[60].next==1);
    e.reset();e.cfg.mode=0;
    e.bank=parse("<region> key=60 sample=a <region> key=62 sw_down=36 sample=b <region> key=67 sample=c",constant);
    e.on(60,.7f);e.on(36,1);e.on(62,.8f);e.on(67,.8f);e.off(36);e.off(67);
    CHECK(e.performanceKey().note==60 && e.notes[62].down);
    e.off(62);CHECK(e.performanceKey().note==60);
    e.reset();
    e.bank=parse("<region> key=62 loop_mode=one_shot sample=noise <region> sample=melody",constant);
    e.on(60,.7f);e.render(l,r,100);const auto cursor=e.voice[0].pos;
    e.on(62,.8f);CHECK(e.voice[0].key==62 && e.voice[0].region==1 && e.voice[0].pos==cursor);
    e.off(62);CHECK(e.performanceKey().note==60);
    return 0;
}
int main(){
    for(double rate:{44100.,48000.,96000.})CHECK(phraseTest(rate)==0);
    CHECK(mappingTest()==0);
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
    std::cout<<"Legato priority, continuous envelopes and glide, round robin, pedal, switches and choke OK\n";
}
