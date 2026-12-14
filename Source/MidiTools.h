#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <sstream>
#include <string>

namespace reborn {
struct Step {
    bool active=true;
    int pitch=0,velocity=100;
};
struct Pattern {
    int mode=0,order=0,octaves=1,length=16,division=2,bpm=120,gate=70;
    int scale=0,root=0,chord=0,human=0;
    bool sync=true;
    std::array<Step,32> steps{};
    double interval()const{
        constexpr double beats[]={1,.5,.25,.125,1./3.,1./6.};
        return beats[division];
    }
    int quantise(int note)const{
        constexpr int mask[]={4095,2741,1453,661,1193,1709,2773};
        for(int d=0;d<=6;d++)for(int k:{note-d,note+d})
            if(k>=0&&k<=127&&(mask[scale]&(1<<((k+12-root)%12))))return k;
        return -1;
    }
    std::string serialise()const{
        std::ostringstream out;
        out<<mode<<' '<<order<<' '<<octaves<<' '<<length<<' '<<division<<' '<<bpm<<' '<<gate<<' '
           <<scale<<' '<<root<<' '<<chord<<' '<<human<<' '<<sync;
        for(auto step:steps)out<<' '<<step.active<<' '<<step.pitch<<' '<<step.velocity;
        return out.str();
    }
    bool parse(const std::string& data){
        std::istringstream in(data);
        Pattern x;
        if(!(in>>x.mode>>x.order>>x.octaves>>x.length>>x.division>>x.bpm>>x.gate
            >>x.scale>>x.root>>x.chord>>x.human>>x.sync))return false;
        if(x.mode<0||x.mode>2||x.order<0||x.order>3||x.octaves<1||x.octaves>4||
           x.length<1||x.length>32||x.division<0||x.division>5||x.bpm<30||x.bpm>300||
           x.gate<5||x.gate>100||x.scale<0||x.scale>6||x.root<0||x.root>11||
           x.chord<0||x.chord>7||x.human<0||x.human>100)return false;
        for(auto& step:x.steps){
            if(!(in>>step.active>>step.pitch>>step.velocity)||step.pitch< -24||step.pitch>24||
                step.velocity<1||step.velocity>127)return false;
        }
        *this=x;return true;
    }
    void vary(unsigned seed){
        auto pick=[&](unsigned n){seed=1664525u*seed+1013904223u;return int((seed>>8)%n);};
        constexpr int intervals[]={0,0,3,5,7,7,10,12,-5,-12};
        for(int i=0;i<length;i++){
            auto& step=steps[i];
            step.active=i%4==0||pick(100)<76;
            step.pitch=i%8?intervals[pick(10)]:0;
            step.velocity=(i%4?72:102)+pick(24);
        }
        gate=48+pick(41);
    }
};

// The clock is measured in quarter notes. MIDI and audio are interleaved at
// each event boundary, independent of the host's audio block size.
class MidiTools {
    struct Notes {int count=0;int keys[4]{};};
    struct Held {
        float velocity=0;
        bool control=false;
        Notes sent;
    };
    Held held[128]{};
    int refs[128]{};
    bool sounding[128]{};
    int heldCount=0;
    unsigned randomState=9567;
    double beat=0,perSample=0,next=0,gateEnd=0,jitter=0;
    bool playing=false,aligned=false,running=false,gateOpen=false;
    int previousMode=0,previousDivision=2;
    long long tick=0;
    double random(){
        randomState^=randomState<<13;randomState^=randomState>>17;randomState^=randomState<<5;
        return randomState/4294967296.;
    }
    float dynamic(float v){
        return std::clamp(float(v+(random()-.5)*.004*cfg.human),1.f/127,1.f);
    }
    Notes chord(int base)const{
        constexpr int shapes[][4]={{0,-1,-1,-1},{0,4,7,-1},{0,3,7,-1},{0,4,7,11},
            {0,3,7,10},{0,4,7,10},{0,5,7,-1},{0,7,12,-1}};
        Notes out;
        for(int d:shapes[cfg.chord]){
            if(d<0||base+d<0||base+d>127)continue;
            int k=cfg.quantise(base+d);
            if(k>=0&&(!out.count||out.keys[out.count-1]!=k))out.keys[out.count++]=k;
        }
        return out;
    }
    template<class Sink> void close(Sink& sink){
        if(gateOpen)for(int i=0;i<128;i++)if(sounding[i]){sink.off(i);sounding[i]=false;}
        gateOpen=false;
    }
    void start(){
        const double spacing=cfg.interval();
        tick=aligned?static_cast<long long>(std::ceil(beat/spacing-1e-7)):0;
        next=aligned?tick*spacing:beat;
        jitter=0;running=true;
    }
    template<class Sink> void pulse(Sink& sink){
        close(sink);
        const double spacing=cfg.interval();
        current=int((tick%cfg.length+cfg.length)%cfg.length);
        const Step& step=cfg.steps[current];
        if(step.active){
            float pool[128]{};
            for(int i=0;i<128;i++)if(held[i].velocity>0&&!held[i].control){
                auto notes=chord(i+step.pitch);
                for(int j=0;j<notes.count;j++)for(int oct=0;oct<(cfg.mode==1?cfg.octaves:1);oct++){
                    int k=notes.keys[j]+12*oct;
                    if(k<128&&!sink.reserved(k))pool[k]=std::max(pool[k],held[i].velocity);
                }
            }
            int keys[128],count=0;
            for(int i=0;i<128;i++)if(pool[i]>0)keys[count++]=i;
            int chosen=-1;
            if(cfg.mode==1&&count){
                int period=cfg.order==2&&count>1?2*count-2:count;
                int index=int((tick%period+period)%period);
                if(cfg.order==1)index=count-1-index;
                if(cfg.order==2&&index>=count)index=period-index;
                if(cfg.order==3)index=int(random()*count);
                chosen=keys[index];
            }
            for(int i=0;i<count;i++){
                int k=keys[i];
                if(chosen>=0&&k!=chosen)continue;
                sink.on(k,dynamic(pool[k]*step.velocity*.01f));sounding[k]=true;gateOpen=true;
            }
        }
        gateEnd=next+jitter+spacing*.01*cfg.gate;
        ++tick;next+=spacing;
        jitter=random()*cfg.human*std::min(.0012*spacing,.0004);
    }
public:
    Pattern cfg;
    int current=-1;
    void clear(){
        for(auto& h:held)h=Held{};
        std::fill_n(refs,128,0);std::fill_n(sounding,128,false);
        heldCount=0;gateOpen=running=false;current=-1;
    }
    template<class Sink> bool begin(Sink& sink,double rate,double hostBpm,bool transport,double ppq){
        bool reset=false;
        const bool synced=cfg.sync&&std::isfinite(hostBpm)&&hostBpm>0;
        const double tempo=synced?std::clamp(hostBpm,1.,999.):cfg.bpm;
        const bool lock=synced&&transport&&std::isfinite(ppq)&&std::abs(ppq)<1e10;
        if(cfg.mode!=previousMode|| (previousMode!=0 && ((playing&&!transport)||(aligned&&lock&&std::abs(ppq-beat)>.02)))){
            if(running||heldCount||playing){sink.reset();clear();reset=true;}
        }
        if(lock)beat=ppq;
        perSample=tempo/(60.*rate);
        bool rephase=aligned!=lock||cfg.division!=previousDivision;
        aligned=lock;playing=transport;previousMode=cfg.mode;previousDivision=cfg.division;
        if(running&&rephase){close(sink);start();}
        return reset;
    }
    template<class Sink> void down(Sink& sink,int n,float v){
        if(n<0||n>127)return;
        if(held[n].velocity>0)up(sink,n);
        auto& h=held[n];h.velocity=v;h.control=sink.reserved(n);
        if(h.control){sink.on(n,v);return;}
        ++heldCount;
        if(cfg.mode){if(!running)start();return;}
        h.sent=chord(n);
        for(int i=0;i<h.sent.count;i++){
            int k=h.sent.keys[i];
            if(sink.reserved(k)){h.sent.keys[i]=-1;continue;}
            if(++refs[k]==1)sink.on(k,dynamic(v));
        }
    }
    template<class Sink> void up(Sink& sink,int n){
        if(n<0||n>127||held[n].velocity==0)return;
        auto& h=held[n];
        if(h.control)sink.off(n);
        else{
            for(int i=0;i<h.sent.count;i++){
                int k=h.sent.keys[i];
                if(k>=0&&--refs[k]==0)sink.off(k);
            }
            if(--heldCount==0){close(sink);running=false;current=-1;}
        }
        h=Held{};
    }
    template<class Sink,class Render> void advance(Sink& sink,int count,Render render){
        while(count>0){
            int span=count;
            if(running){
                if(gateOpen&&gateEnd<=beat+1e-10)close(sink);
                if(next+jitter<=beat+1e-10)pulse(sink);
                double due=gateOpen?std::min(next+jitter,gateEnd):next+jitter;
                double frames=std::ceil((due-beat-1e-10)/perSample);
                if(frames<span)span=std::max(1,int(frames));
            }
            render(span);beat+=span*perSample;count-=span;
        }
    }
};
}
