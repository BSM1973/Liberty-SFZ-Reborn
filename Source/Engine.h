#pragma once
#include "Granular.h"
#include "FxRack.h"
#include "Modulation.h"
#include <array>
namespace reborn {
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
 LfoCurve lfoCurve()const{return {shape,p[Phase],p[Rate],p[Depth],p[Lag]};}
};
struct Voice {
 GrainPair grains;
 bool granular=false,frozen=false,insideLoop=false;
 double travel=0;
 std::uint64_t event=0;
 int key=-1,region=0,envelopeRegion=0;
 double pos=0,age=0,velocity=0,env=0,drop=0,slide=0,step=0,amp=0,pan=0;
 double attack=0,decay=0,level=1,release=0;
 int a=0,b=0;
 bool released=false,pedal=false,looping=false;
};
struct alignas(4) KeyVelocity {
 std::int16_t note=-1;
 std::uint8_t input=0,output=0;
};
struct Engine {
 Bank bank;
 Settings cfg;
 double sr=44100,bend=0,mod=0,pressure=0,phase=0,lfo=0;
 double phaseOrigin=0,clockRate=0;
 std::uint64_t clockSamples=0;
 int controlOffset=0;
 double controlLfo=0;
 bool sustain=false,offline=false;
 int articulation=-1;
 unsigned rng=1234567;
 std::uint64_t event=0;
 Voice voice[64];
 FxProcessor fxProcessor;
 double state[2][4]{};
 struct KeyState {
    unsigned next=0,step=0;
    std::uint64_t pressOrder=0;
    float inputVelocity=0;
    struct Selection {double random=0;int sw=-1;} selection,pendingSelection;
    double velocity=0,pendingVelocity=0;
    unsigned pendingStep=0;
    bool down=false,pending=false;
 };
 std::array<KeyState,128> notes{};
 int leadKey=-1,region=0;
 double cursorFrame=0;
 void reset(){fxProcessor.reset();for(auto& channel:state)std::fill_n(channel,4,0.);articulation=bank.initial;notes={};for(auto& v:voice)v=Voice{};leadKey=-1;region=0;cursorFrame=0;sustain=false;}
 void prepare(double fs){
    sr=fs;
    phase=phaseOrigin=clockRate=0;
    lfo=controlLfo=0;
    clockSamples=0;controlOffset=0;
    fxProcessor.prepare(sr);reset();
 }
 int mostRecentHeld(std::uint64_t before=UINT64_MAX)const{
    int latest=-1;
    std::uint64_t order=0;
    for(int n=0;n<128;++n){
        const auto& key=notes[n];
        if(key.down && key.pressOrder>order && key.pressOrder<before){
            latest=n;order=key.pressOrder;
        }
    }
    return latest;
 }
 bool melodic(const Voice& v)const{
    return v.key>=0 && !bank.zones[v.region].one && bank.zones[v.region].trigger==Trigger::attack;
 }
 void setSettings(const Settings& settings){
    const bool wasLegato=cfg.legato && cfg.mode!=1;
    cfg=settings;
    if(!wasLegato && cfg.legato && cfg.mode!=1 && leadKey>=0){
        for(auto& v:voice)
            if(melodic(v) && !v.released && v.key!=leadKey)v.key=-1;
    }
 }
 KeyVelocity performanceKey()const{
    const Voice* recent=nullptr;
    for(int i=0;i<cfg.voices;++i){
        const auto& v=voice[i];
        if(v.key>=0 && !v.released && notes[v.key].down && bank.zones[v.region].trigger==Trigger::attack
           && (!recent || v.event>recent->event))recent=&v;
    }
    if(!recent)return {};
    auto midi=[](double v){return std::uint8_t(std::clamp(std::lround(127*v),1L,127L));};
    return {std::int16_t(recent->key),midi(notes[recent->key].inputVelocity),midi(recent->velocity)};
 }
 void off(int n){
    if(n<0||n>127||!notes[n].down)return;
    auto& key=notes[n];
    key.down=false;
    if(bank.switches[n])return;
    if(n==leadKey){
        int next=mostRecentHeld();
        if(cfg.legato && cfg.mode!=1){
            while(next>=0){
                const auto& held=notes[next];
                if(fire(next,held.velocity,held.step,held.selection,Trigger::attack,true))break;
                next=mostRecentHeld(held.pressOrder);
            }
        }
        leadKey=next;
    }
    key.pressOrder=0;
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
    key.inputVelocity=velocity;
    key.velocity=cfg.velocity(velocity);
    key.step=key.next++;
    key.down=true;
    if(fire(n,key.velocity,key.step,key.selection,Trigger::attack)){
        key.pressOrder=event;leadKey=n;
    }
 }
 FrameRange trimmedRange(const Region& z)const{
    const auto range=z.sourceRange(bank.samples[z.sample].size());
    return {range.first+int(double(range.length())*cfg.p[Start]/100.),
            range.first+int(double(range.length())*cfg.p[End]/100.)};
 }
 struct Phrase {
    std::uint64_t event=0;
    int envelopeRegion=0;
    double pitch=0,age=0,env=0;
 };
 Phrase soundingPhrase(int leaving)const{
    Phrase from;
    for(int i=0;i<cfg.voices;++i){
        const auto& v=voice[i];
        if(!melodic(v) || v.released || v.pedal || (!notes[v.key].down && v.key!=leaving))continue;
        if(v.event>from.event || (v.event==from.event && v.env>from.env))
            from={v.event,v.envelopeRegion,v.key+v.slide,v.age,v.env};
    }
    return from;
 }
 template<class Matches>
 void connectVoices(const Phrase& from,int n,double vel,double slide,const Matches& matches){
    // Reserve shared regions before allocating any new voices. Their sample
    // cursors, envelope stages, loops and granular heads continue in place.
    for(int j=0;j<cfg.voices;++j){
        auto& v=voice[j];
        if(!melodic(v) || v.released)continue;
        const auto& previous=bank.zones[v.region];
        if(from.event && v.event==from.event && matches(previous)){
            const auto bounds=trimmedRange(previous);
            if(v.a==bounds.first && v.b==bounds.limit){
                v.key=n;v.velocity=vel;v.slide=slide;v.event=event;
                continue;
            }
        }
        v.key=-1;
    }
 }
 Voice* slotFor(int zone){
    Voice* available=nullptr;
    Voice* oldest=nullptr;
    for(int i=0;i<cfg.voices;++i){
        auto& v=voice[i];
        if(v.key<0){if(!available)available=&v;continue;}
        if(cfg.legato && cfg.mode!=1){
            if(v.event==event){
                if(v.region==zone)return &v;
                continue;
            }
            if(bank.zones[zone].one && melodic(v) && !v.released && (notes[v.key].down || v.pedal))continue;
        }
        if(!oldest || v.age>oldest->age)oldest=&v;
    }
    return available?available:oldest;
 }
 bool fire(int n,double vel,unsigned step,KeyState::Selection selection,Trigger trigger,bool returning=false){
    ++event;
    const int level=std::max(1,int(std::round(vel*127)));
    const auto matches=[&](const Region& z){
        return z.trigger==trigger && (!returning || !z.one)
            && int(step%unsigned(z.length))+1==z.position
            && n>=z.lo && n<=z.hi && level>=z.lv && level<=z.hv
            && (z.sw<0 || z.sw==selection.sw) && (z.down<0 || notes[z.down].down)
            && (z.up<0 || !notes[z.up].down) && selection.random>=z.lowRand && selection.random<z.highRand;
    };
    const bool pitchedAttack=trigger==Trigger::attack && cfg.mode!=1;
    const auto from=pitchedAttack && (cfg.legato || cfg.p[Glide]>0) ? soundingPhrase(returning?leadKey:-1) : Phrase{};
    const double slide=from.event && cfg.p[Glide]>0 ? from.pitch-n : 0.;
    const bool mono=cfg.legato && pitchedAttack;
    bool needsConnection=mono;
    bool playedMelodic=false;
    auto start=[&](int i){
        const auto& z=bank.zones[i];
        const auto bounds=trimmedRange(z);
        if(bounds.length()<2)return;
        const bool pitched=pitchedAttack && !z.one;
        if(pitched && needsConnection){
            connectVoices(from,n,vel,slide,matches);
            needsConnection=false;
        }
        if(z.group>0)for(auto& old:voice){
            if(old.key<0||old.event==event)continue;
            auto& prev=bank.zones[old.region];
            if(prev.offBy!=z.group)continue;
            old.released=true;old.pedal=false;
            if(prev.fastOff)old.drop=std::max(1e-10,old.env/(.006*sr));
        }
        auto* slot=slotFor(i);
        if(!slot)return;
        playedMelodic|=pitched;
        region=i;
        if(slot->key>=0 && slot->event==event && slot->region==i)return;
        auto& v=*slot;v=Voice{};v.event=event;v.key=n;v.a=bounds.first;v.b=bounds.limit;v.region=i;
        v.grains.seed=unsigned(event)*2654435761u+unsigned(i)+1u;
        v.pos=cfg.reverse?v.b-1:v.a;v.velocity=vel;v.envelopeRegion=i;
        if(pitched){
            v.slide=slide;
            if(cfg.legato && from.event){v.age=from.age;v.env=from.env;v.envelopeRegion=from.envelopeRegion;}
        }
    };
    bool oneShotsPending=false;
    for(int i=0;i<int(bank.zones.size());++i){
        const auto& z=bank.zones[i];
        if(!matches(z))continue;
        if(mono && z.one)oneShotsPending=true;
        else start(i);
    }
    if(oneShotsPending)for(int i=0;i<int(bank.zones.size());++i)
        if(bank.zones[i].one && matches(bank.zones[i]))start(i);
    return playedMelodic;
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
    fxProcessor.update(p,cfg.fx,cfg.order);
    const int halfLength=std::max(2,int(std::round(sr*p[GrainSize]*.0005)));
    for(int j=cfg.voices;j<64;j++)voice[j].key=-1;
    constexpr int quantum=16;
    if(clockRate!=p[Rate]){
        phaseOrigin=phase;clockSamples=0;clockRate=p[Rate];
    }
    const auto curve=cfg.lfoCurve();
    double periodic=curve.at(phase);
    const double fullRetention=curve.retention(quantum/sr);
    while(count>0){
        int frames=std::min(count,quantum-controlOffset);count-=frames;
        double dt=frames/sr;
        if(controlOffset==0)controlLfo=p[Lag]>0?lfo:periodic;
        const double residual=lfo-periodic;
        clockSamples+=frames;
        phase=LfoCurve::wrap(phaseOrigin+double(clockSamples)*clockRate/sr);
        periodic=curve.at(phase);
        lfo=periodic+residual*(frames==quantum?fullRetention:curve.retention(dt));
        controlOffset=(controlOffset+frames)%quantum;

        // All voices share the clock, wheel and channel pressure. Velocity is
        // applied per voice for pitch/level/pan and once for the shared filter/drive.
        const double source[]={controlLfo,0,mod,pressure};
        double base[5]{},velocityGain[5]{};
        for(int q=0;q<cfg.routes;++q){
            const auto& route=cfg.route[q];
            if(!route.active)continue;
            const double amount=.01*route.amount;
            if(route.src==1)velocityGain[route.dst]+=amount;
            else base[route.dst]+=amount*source[route.src];
        }
        int active[64],used=0;
        const Voice* globalVoice=nullptr;
        int globalPriority=-1;
        for(int i=0;i<cfg.voices;i++){
            auto& v=voice[i];if(v.key<0)continue;
            active[used++]=i;
            auto& z=bank.zones[v.region];auto& s=bank.samples[z.sample];
            // Held/sustained attacks take precedence over ringing attacks, then release regions.
            int priority=0;
            if(z.trigger==Trigger::attack)priority=(!v.released && (notes[v.key].down || v.pedal))?2:1;
            if(!globalVoice || priority>globalPriority || (priority==globalPriority && v.event>globalVoice->event)){
                globalVoice=&v;globalPriority=priority;
            }
            auto destination=[&](int id){return base[id]+v.velocity*velocityGain[id];};
            v.pan=std::clamp(z.pan+destination(4),-1.,1.);
            v.amp=z.gain*v.velocity*.45*std::clamp(1+destination(3)+pressure*p[Pressure]*.01,0.,3.);
            v.slide*=p[Glide]>0?std::exp(-dt*1000/p[Glide]):0.;
            double pitch=v.key-z.root+z.tuning+p[Transpose]+bend*p[Bend]+v.slide+destination(2)*12+controlLfo*(mod+.002*p[Motion]);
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
            const auto& envelope=bank.zones[v.envelopeRegion];
            v.attack=envelope.attack<0?p[Attack]*.001:envelope.attack*p[Attack]/specs[Attack].def;
            v.decay=envelope.decay<0?p[Decay]*.001:envelope.decay*p[Decay]/specs[Decay].def;
            v.level=envelope.sustainLevel<0?p[Sustain]*.01:std::min(1.,envelope.sustainLevel*.01*p[Sustain]/specs[Sustain].def);
            v.release=z.release<0?p[Release]*.001:z.release*p[Release]/specs[Release].def;
            v.looping=z.trigger==Trigger::attack && cfg.mode!=1 && (cfg.loop||cfg.mode==2||(z.loop&&(!z.sustain||!v.released)));
        }
        const double velocity=globalVoice?globalVoice->velocity:0.;
        const double cut=base[0]+velocity*velocityGain[0];
        const double texture=std::clamp(.01*p[Texture]+base[1]+velocity*velocityGain[1],0.,1.);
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
                if(v.region==region)cursorFrame=v.pos;
                v.age+=1/sr;v.pos+=v.travel;
            }
            double left=filter(y[0],0,g,k);
            double right=filter(y[1],1,g,k);
            left+=texture*(std::tanh(3*left)*.55-left);
            right+=texture*(std::tanh(3*right)*.55-right);
            fxProcessor.process(left,right);
            l[j]=float(raw?left*gain:std::tanh(left*gain));
            r[j]=float(raw?right*gain:std::tanh(right*gain));
        }
        l+=frames;r+=frames;
    }
 }
};
}
