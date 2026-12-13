#pragma once
#include "Granular.h"
#include "FxRack.h"
#include <array>
namespace reborn {
enum Param { Master,Character,Motion,Space,Texture,Attack,Decay,Sustain,Release,Cutoff,Resonance,
 Start,End,Fade,Transpose,Rate,Depth,Phase,Lag,Sensitivity,Pressure,Bend,Glide,
 Drive,Tilt,Wet,Time,Feedback,Echo,Size,Damping,Room,GranularOn,GrainFreeze,GrainSize,Stretch,GrainPitch,Scatter,Spread,
 EqGain0,EqGain1,EqGain2,EqGain3,EqGain4,EqGain5,EqGain6,EqGain7,
 CompThreshold,CompRatio,CompAttack,CompRelease,CompMakeup,CompSidechain,
 ChorusRate,ChorusDepth,ChorusMix,ChorusWidth,
 PhaserRate,PhaserDepth,PhaserFeedback,PhaserMix,
 FlangerRate,FlangerDepth,FlangerFeedback,FlangerMix,
 ShimmerPitch,ShimmerFeedback,ShimmerMix,
 CrusherBits,CrusherRate,CrusherMix,
 LimiterOn,LimiterThreshold,LimiterRelease,Count };
enum FxId { FxSaturator=0,FxDelay,FxReverb,FxEq,FxCompressor,FxChorus,FxPhaser,FxFlanger,FxShimmer,FxCrusher,FxCount };
struct Spec {const char* name; float min,max,def;};
constexpr Spec specs[]={
 {"Master",-60,12,0},{"Character",0,100,64},{"Motion",0,100,38},{"Space",0,100,52},{"Texture",0,100,26},
 {"Attack",0,5000,24},{"Decay",1,5000,370},{"Sustain",0,100,72},{"Release",1,8000,1160},
 {"Cutoff",30,20000,3810},{"Resonance",0,100,24},{"Start",0,99,0},{"End",1,100,100},
 {"Fade out",0,2000,60},{"Transpose",-36,36,0},{"Rate",.05,20,2},{"Depth",0,100,48},{"Phase",0,360,0},
 {"Lag",0,1000,60},{"Sensitivity",0,100,72},{"Pressure",0,100,48},{"Bend range",1,48,24},
 {"Glide",0,1000,30},{"Saturator drive",0,100,30},{"Saturator tilt",0,100,50},{"Saturator mix",0,100,25},
 {"Delay time",0,100,36},{"Delay feedback",0,100,44},{"Delay mix",0,100,25},
 {"Reverb size",0,100,64},{"Reverb damping",0,100,40},{"Reverb mix",0,100,25},
 {"Granular",0,1,0},{"Freeze",0,1,0},{"Grain size",10,250,80},{"Stretch",25,400,100},
 {"Grain pitch",-24,24,0},{"Random position",0,200,0},{"Stereo spread",0,100,0},
 {"EQ band 1", -12,12,0},{"EQ band 2",-12,12,0},{"EQ band 3",-12,12,0},{"EQ band 4",-12,12,0},
 {"EQ band 5",-12,12,0},{"EQ band 6",-12,12,0},{"EQ band 7",-12,12,0},{"EQ band 8",-12,12,0},
 {"Compressor threshold",-48,0,-18},{"Compressor ratio",1,20,4},{"Compressor attack",.1,100,10},{"Compressor release",10,1000,120},
 {"Compressor makeup",0,24,3},{"Compressor sidechain",0,100,0},
 {"Chorus rate",.05,10,.7},{"Chorus depth",0,100,45},{"Chorus mix",0,100,25},{"Chorus width",0,100,70},
 {"Phaser rate",.05,10,.35},{"Phaser depth",0,100,65},{"Phaser feedback",-95,95,20},{"Phaser mix",0,100,25},
 {"Flanger rate",.05,10,.25},{"Flanger depth",0,100,45},{"Flanger feedback",-95,95,35},{"Flanger mix",0,100,25},
 {"Shimmer pitch",0,12,12},{"Shimmer feedback",0,100,35},{"Shimmer mix",0,100,18},
 {"Crusher bits",4,16,12},{"Crusher rate",1,100,35},{"Crusher mix",0,100,25},
 {"Master limiter",0,1,1},{"Limiter threshold",-12,0,-1},{"Limiter release",10,500,80}};
static_assert(sizeof(specs)/sizeof(Spec)==Count);
struct Route {int src=0,dst=0,amount=36;bool active=true;};
struct Settings {
 float p[Count];
 int filter=0,shape=0,curve=0,voices=32,mode=0,order[FxCount]{},routes=2;
 bool legato=false,loop=false,reverse=false,mute=false,fx[FxCount]{};
 Settings(){for(int i=0;i<Count;i++)p[i]=specs[i].def;
    for(int i=0;i<FxCount;i++)order[i]=i;
    fx[FxSaturator]=true;fx[FxReverb]=true;
 }

 Route route[4]={{0,0,36,true},{1,1,22,true}};
 double velocity(double v)const {
    return std::pow(v,(curve==0?1.:curve==1?.55:curve==2?1.7:0.)*(1.55-p[Sensitivity]*.01));
 }
 double wave(double x)const {
    x+=p[Phase]/360.; x-=std::floor(x);
    return shape==0?std::sin(tau*x):shape==1?1-4*std::abs(x-.5):shape==2?2*x-1:x<.5?1:-1;
 }
};
struct Ring {
 std::vector<float> data;
 int pos=0;
 double lp=0;
 void prepare(double sr){data.assign(int(sr*1.1)+8,0);pos=0;lp=0;}
 double tick(double in,int len,double fb,double damp){
    int n=int(data.size()),j=(pos+n-std::clamp(len,1,n-1))%n;
    lp+=(data[j]-lp)*(1-damp);
    data[pos]=float(in+fb*lp);pos=(pos+1)%n;return lp;
 }
};
struct Voice {
 GrainPair grains;
 bool granular=false,frozen=false,insideLoop=false;
 double travel=0;
 unsigned event=0;
 int key=-1,region=0;
 double pos=0,age=0,velocity=0,env=0,drop=0,slide=0,step=0,amp=0,pan=0;
 double attack=0,decay=0,level=1,release=0;
 int a=0,b=0;
 bool released=false,pedal=false,looping=false;
};
struct Engine {
 Bank bank;
 Settings cfg;
 double sr=44100,bend=0,mod=0,pressure=0,phase=0,lfo=0;
 bool sustain=false,offline=false;
 int articulation=-1;
 unsigned rng=1234567,event=0;
 Voice voice[64];
 FxProcessor fxProcessor;
 double state[2][4]{};
 struct KeyState {
    unsigned next=0,step=0;
    struct Selection {double random=0;int sw=-1;} selection,pendingSelection;
    double velocity=0,pendingVelocity=0;
    unsigned pendingStep=0;
    bool down=false,pending=false;
 };
 std::array<KeyState,128> notes{};
 int last=-1,region=0;
 double cursor=0;
 void reset(){articulation=bank.initial;notes={};for(auto& v:voice)v=Voice{};last=-1;region=0;cursor=0;sustain=false;}
 void prepare(double fs){
    sr=fs;reset();fxProcessor.prepare(sr);
    for(auto& ch:state)for(auto& x:ch)x=0;
 }
 void off(int n){
    if(n<0||n>127||!notes[n].down)return;
    auto& key=notes[n];
    key.down=false;
    if(bank.switches[n])return;
    for(auto& v:voice)if(v.key==n && !bank.zones[v.region].one && cfg.mode!=1){
        if(sustain)v.pedal=true;else v.released=true;
    }
    fire(n,key.velocity,key.step,key.selection,Trigger::keyUp);
    if(sustain){key.pending=true;key.pendingSelection=key.selection;key.pendingVelocity=key.velocity;key.pendingStep=key.step;}
    else fire(n,key.velocity,key.step,key.selection,Trigger::release);
 }
 void pedal(bool down){
    if(sustain==down)return;
    sustain=down;
    if(down)return;
    for(auto& v:voice)if(v.pedal){v.released=true;v.pedal=false;}
    for(int n=0;n<128;n++)if(notes[n].pending){
        auto& key=notes[n];key.pending=false;
        fire(n,key.pendingVelocity,key.pendingStep,key.pendingSelection,Trigger::release);
    }
 }
 void on(int n,float velocity){
    if(n<0||n>127)return;
    auto& key=notes[n];
    if(bank.switches[n]){
        key.down=true;
        if(bank.sticky[n])articulation=n;
        return;
    }
    if(articulation<0)articulation=bank.initial;
    rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;
    key.selection={rng/4294967296.,articulation};
    key.velocity=cfg.velocity(velocity);
    key.step=key.next++;
    key.down=true;
    fire(n,key.velocity,key.step,key.selection,Trigger::attack);
 }
 void fire(int n,double vel,unsigned step,KeyState::Selection selection,Trigger trigger){
    ++event;
    int level=std::max(1,int(std::round(vel*127)));
    double carry=0;bool overlap=false;
    bool first=true;
    for(int i=0;i<int(bank.zones.size());++i){
        auto& z=bank.zones[i];
        if(z.trigger!=trigger||int(step%unsigned(z.length))+1!=z.position)continue;
        if(n<z.lo||n>z.hi||level<z.lv||level>z.hv)continue;
        if((z.sw>=0&&z.sw!=selection.sw)||(z.down>=0&&!notes[z.down].down)||(z.up>=0&&notes[z.up].down))continue;
        if(selection.random<z.lowRand||selection.random>=z.highRand)continue;
        int len=bank.samples[z.sample].size();
        int a=std::clamp(z.offset,0,len),b=z.end<0?len:std::min(len-1,z.end)+1;
        if(b-a<2)continue;
        int start=a+int(double(b-a)*cfg.p[Start]/100.),end=a+int(double(b-a)*cfg.p[End]/100.);
        if(end<=start+1)continue;
        if(first&&trigger==Trigger::attack){
            first=false;
            for(auto& v:voice)if(v.key>=0&&!v.released&&bank.zones[v.region].trigger==Trigger::attack){
                overlap=true;
                if(cfg.legato){carry=std::max(carry,v.env);v.key=-1;}
            }
        }
        if(z.group>0)for(auto& old:voice){
            if(old.key<0||old.event==event)continue;
            auto& prev=bank.zones[old.region];
            if(prev.offBy!=z.group)continue;
            old.released=true;old.pedal=false;
            if(prev.fastOff)old.drop=std::max(1e-10,old.env/(.006*sr));
        }
        Voice* slot=voice;
        for(int k=0;k<cfg.voices;k++){
            if(voice[k].key<0){slot=voice+k;break;}
            if(voice[k].age>slot->age)slot=voice+k;
        }
        auto& v=*slot;v=Voice{};v.event=event;v.key=n;v.a=start;v.b=end;v.region=region=i;
        v.grains.seed=event*2654435761u+unsigned(i)+1u;
        v.pos=cfg.reverse?end-1:start;v.velocity=vel;v.env=carry;
        if(overlap&&last>=0)v.slide=last-n;
        if(carry>0)v.age=z.attack<0?cfg.p[Attack]*.001:z.attack*cfg.p[Attack]/specs[Attack].def;
        if(trigger==Trigger::attack)last=n;
    }
 }
 double filter(double x,int c,double g,double k){
    for(int j=0;j<(cfg.filter==0?4:2);j+=2){
        auto* s=state[c]+j;
        double h=(x-(k+g)*s[0]-s[1])/(1+g*(g+k)),bp=g*h+s[0],lp=g*bp+s[1];
        s[0]=g*h+bp;s[1]=g*bp+lp;
        x=cfg.filter==2?h:cfg.filter==3?bp:lp;
    }
    return x;
 }
 void render(float* l,float* r,int count,bool raw=false){
    auto p=cfg.p;
    fxProcessor.update(p,sr);
    const int halfLength=std::max(2,int(std::round(sr*p[GrainSize]*.0005)));
    for(int j=cfg.voices;j<64;j++)voice[j].key=-1;
    while(count>0){
        int frames=std::min(count,16);count-=frames;
        double dt=frames/sr;
        phase+=dt*p[Rate];phase-=std::floor(phase);
        lfo+=(cfg.wave(phase)*p[Depth]*.01-lfo)*dt/(dt+.001*p[Lag]);
        int active[64],used=0;
        double cut=0,texture=p[Texture]*.01;
        for(int i=0;i<cfg.voices;i++){
            auto& v=voice[i];if(v.key<0)continue;
            active[used++]=i;
            auto& z=bank.zones[v.region];auto& s=bank.samples[z.sample];
            double src[]={lfo,v.velocity,mod,pressure},dest[5]{};
            for(int q=0;q<cfg.routes;q++){
                auto& a=cfg.route[q];if(a.active)dest[a.dst]+=a.amount*.01*src[a.src];
            }
            cut=dest[0];texture=std::clamp(.01*p[Texture]+dest[1],0.,1.);
            v.pan=std::clamp(z.pan+dest[4],-1.,1.);
            v.amp=z.gain*v.velocity*.45*std::clamp(1+dest[3]+pressure*p[Pressure]*.01,0.,3.);
            v.slide*=p[Glide]>0?std::exp(-dt*1000/p[Glide]):0.;
            double pitch=v.key-z.root+z.tuning+p[Transpose]+bend*p[Bend]+v.slide+dest[2]*12+lfo*(mod+.002*p[Motion]);
            bool granular=p[GranularOn]>=.5f&&z.trigger==Trigger::attack;
            if(granular!=v.granular)v.grains.hop=0;
            v.granular=granular;
            v.frozen=granular&&p[GrainFreeze]>=.5f&&!z.one&&cfg.mode!=1&&(notes[v.key].down||v.pedal||v.released);
            double direction=s.rate/sr*(cfg.reverse?-1:1);
            v.step=std::exp2((pitch+(granular?p[GrainPitch]:0))/12)*direction;
            v.travel=granular?(v.frozen?0.:direction*100/p[Stretch]):v.step;
            if(s.file>=0&&!granular)bank.stream->ahead(i,s.file,int(std::clamp(v.pos,0.,double(s.frames-1))),s.frames,v.step>0?1:-1);
            // Region times are expressed in seconds. Panel controls scale
            // authored values relative to their initial settings.
            v.attack=z.attack<0?p[Attack]*.001:z.attack*p[Attack]/specs[Attack].def;
            v.decay=z.decay<0?p[Decay]*.001:z.decay*p[Decay]/specs[Decay].def;
            v.level=z.sustainLevel<0?p[Sustain]*.01:std::min(1.,z.sustainLevel*.01*p[Sustain]/specs[Sustain].def);
            v.release=z.release<0?p[Release]*.001:z.release*p[Release]/specs[Release].def;
            v.looping=z.trigger==Trigger::attack && cfg.mode!=1 && (cfg.loop||cfg.mode==2||(z.loop&&(!z.sustain||!v.released)));
        }
        double hz=p[Cutoff]*std::exp2(4*cut+(p[Character]-64)*.023+mod*2);
        double g=std::tan(tau*.5*std::clamp(hz/sr,.0001,.45)),k=1.6-.015*p[Resonance];
        double gain=cfg.mute?0:std::pow(10.,p[Master]/20.);
        for(int j=0;j<frames;j++){
            double y[2]{};
            for(int index=0;index<used;index++){
                int i=active[index];auto& v=voice[i];if(v.key<0)continue;
                auto& z=bank.zones[v.region];auto& s=bank.samples[z.sample];
                int a=v.a,b=v.b;
                if(z.loop&&v.looping){
                    a=std::clamp(z.ls,a,b-1);
                    if(z.le>=a)b=std::min(b-1,z.le)+1;
                }
                if((v.step>0?v.pos>=b:v.pos<a)){
                    if(!v.looping){v.key=-1;continue;}
                    v.insideLoop=true;
                    v.pos=a+std::fmod(std::fmod(v.pos-a,b-a)+(b-a),b-a);
                }
                // A direction change can occur between a step and the next boundary check.
                if(v.pos<v.a||v.pos>=v.b)v.pos=v.step>0?v.a:v.b-1;

                if(v.released){
                    if(!v.drop)v.drop=std::max(1e-10,v.env/std::max(1.,sr*v.release));
                    v.env-=v.drop;if(v.env<=0){v.key=-1;continue;}
                }else if(v.age<v.attack)v.env=std::min(1.,v.env+1/(sr*v.attack));
                else v.env=v.decay<=0?v.level:1-(1-v.level)*std::min(1.,(v.age-v.attack)/v.decay);
                double fade=1;
                if(!v.looping&&p[Fade]>0&&v.travel!=0)
                    fade=std::min(1.,(v.step>0?b-v.pos:v.pos-a)/std::abs(v.travel)*1000/(sr*p[Fade]));
                SourceView source{s,bank.stream.get(),i,v.a,v.b,offline};
                StereoFrame output;
                if(v.granular){
                    int low=v.a,high=v.b;
                    if(v.looping&&z.loop){
                        if(v.insideLoop||v.step<0)low=a;
                        if(v.insideLoop||v.step>0)high=b;
                    }
                    output=v.grains.tick(source,v.pos,v.step,halfLength,p[Scatter]*.001*s.rate,
                                         p[Spread]*.01,low,high,v.looping);
                }else source.read(v.pos,0,output);
                const double gainVoice=v.env*v.amp*fade;
                y[0]+=output.l*gainVoice*(1-v.pan);
                y[1]+=output.r*gainVoice*(1+v.pan);
                if(v.region==region)cursor=v.pos/s.size();
                v.age+=1/sr;v.pos+=v.travel;
            }
            double left=filter(y[0],0,g,k);
            double right=filter(y[1],1,g,k);
            left+=texture*(std::tanh(3*left)*.55-left);
            right+=texture*(std::tanh(3*right)*.55-right);
            fxProcessor.process(left,right,p,cfg.fx,cfg.order);
            l[j]=float(raw?left*gain:std::tanh(left*gain));
            r[j]=float(raw?right*gain:std::tanh(right*gain));
        }
        l+=frames;r+=frames;
    }
 }
};
}
