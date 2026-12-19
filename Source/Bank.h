#pragma once
#include "Stream.h"
#include <memory>
#include <algorithm>
#include <cmath>
#include <cctype>
#include <vector>
#include <string>
#include <sstream>
#include <map>
#include <tuple>
#include <bitset>
#include <regex>
#include <stdexcept>
namespace reborn {
using std::string;
constexpr double tau=6.283185307179586;
struct Sample {
    std::vector<float> l,r,tailL,tailR;
    string streamPath;
    string sourceName;
    double rate=44100;
    int file=-1,frames=0;
    int size()const{return file<0?int(l.size()):frames;}
};
enum class Trigger { attack, keyUp, release };
struct FrameRange {
    int first, limit;
    int length() const { return limit-first; }
    FrameRange trimmed(float startPercent,float endPercent) const {
        return {first+int(double(length())*startPercent/100.),
                first+int(double(length())*endPercent/100.)};
    }
    float proportion(double frame) const {
        return length() > 0 ? float(std::clamp((frame-first)/length(),0.,1.)) : 0.f;
    }
};
struct Region {
    int sw=-1,down=-1,up=-1,previous=-1,swDomain=-1,group=0,offBy=0;
    int articulationIndex=-1;
    double lowRand=0,highRand=1;
    bool fastOff=true;
    int length=1,position=1;
    Trigger trigger=Trigger::attack;
    double attack=-1,decay=-1,sustainLevel=-1,release=-1;
    int sample=0,lo=0,hi=127,root=60,lv=0,hv=127,offset=0,end=-1,ls=0,le=-1;
    double tuning=0,gain=1,pan=0;
    bool loop=false,one=false,sustain=false;
    FrameRange sourceRange(int frames) const {
        const int first = std::clamp(offset,0,frames);
        const int limit = end < 0 ? frames : std::min(frames-1,end)+1;
        return {first,std::max(first,limit)};
    }
};
// Independent explicitly declared switch ranges; indices are stable after parsing.
struct SwitchDomain { int lo,hi,initial=-1; std::bitset<128> assigned{}; };
enum KeyboardRole : std::uint8_t { keyboardPersistent=1,keyboardDown=2,keyboardUp=4,keyboardPrevious=8 };
constexpr int maxSwitchDomains=128;
// Metadata describes the actual conjunction of SFZ conditions, never guessed
// from a sample filename. Built once by the loader, not by the audio callback.
struct Articulation {
    int domain=-1,select=-1,down=-1,up=-1,previous=-1;
    bool defaultLatch=false;
    int regions=0,attacks=0,keyUps=0,releases=0;
    int lowKey=128,highKey=-1;
    std::vector<string> labels; // All distinct author-provided labels, in source order.
    bool hasConflictingLabels() const { return labels.size()>1; }
};
inline string midiNoteName(int note){
    static constexpr const char* names[]={"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    if(note<0||note>127)return {};
    return string(names[note%12])+std::to_string(note/12-1);
}
inline string articulationName(const Articulation& a,bool french=true){
    if(a.labels.size()==1)return a.labels.front();
    string result;
    auto append=[&](const char* description,int note){
        if(note<0)return;
        if(!result.empty())result+=" / ";
        result+=description;
        result+=midiNoteName(note)+" ("+std::to_string(note)+")";
    };
    append("KS ",a.select);
    append(french?"Maintenir ":"Hold ",a.down);
    append(french?u8"Rel\u00e2ch\u00e9e ":"Up ",a.up);
    append(french?u8"Apr\u00e8s ":"After ",a.previous);
    return result;
}
struct Bank {
    std::vector<Sample> samples;
    std::vector<Region> zones;
    std::shared_ptr<StreamCache> stream;
    // SFZ sample opcode -> file opened. A recall can validate resident sources
    // on the loader thread without retaining decoded audio or copying the bank.
    std::shared_ptr<const std::map<string,string>> sourceFiles;
    std::array<bool,128> switches{},sticky{},legacySticky{};
    std::vector<SwitchDomain> switchDomains;
    std::vector<Articulation> articulations;
    int legacyInitial=-1;
    std::array<string,128> labels{},selectionLabels{},keyboardLabels{};
    std::array<std::uint8_t,128> keyboardRoles{};
    int initial=-1;
    // The existing status bar can identify a persistent key only when all
    // matching metadata agree. Ambiguous selections use the note name.
    string selectionLabel(int note) const {
        if(note<0||note>127)return {};
        return selectionLabels[note].empty()?midiNoteName(note):selectionLabels[note];
    }
};
inline int key(string s) {
    auto i=string("C D EF G A B").find(char(std::toupper((unsigned char)s.at(0))));
    if(i==string::npos || s[0]==' ') return std::stoi(s);
    int d=s.at(1)=='#'?1:s[1]=='b'?-1:0;
    return int(i)+d+12*(1+std::stoi(s.substr(d?2:1)));
}
// Validate only switch opcodes here; legacy musical mapping keeps its own parser.
inline int switchKey(const string& value) {
    static const std::regex syntax(R"(([-+]?[0-9]+)|([A-Ga-g][#b]?-?[0-9]+))");
    if(!std::regex_match(value,syntax))throw std::runtime_error("Invalid SFZ keyswitch note");
    int n;
    if(std::isalpha(static_cast<unsigned char>(value.front()))){
        const auto accidental=value[1]=='#'?1:value[1]=='b'?-1:0;
        const int octave=std::stoi(value.substr(accidental?2:1));
        if(octave< -2||octave>10)throw std::runtime_error("Invalid SFZ keyswitch octave");
        n=int(string("C D EF G A B").find(char(std::toupper(static_cast<unsigned char>(value.front())))))
            +accidental+12*(octave+1);
    }else n=std::stoi(value);
    if(n< -1||n>127)throw std::runtime_error("Invalid SFZ keyswitch note");
    return n;
}
// Parse inherited opcode sets. The caller supplies file access and decoding.
template<class Read> Bank parse(string src,Read read) {
    Bank b;
    std::map<string,int> cache;
    using Set=std::map<string,string>;
    Set global,master,group,current;
    std::array<bool,128> momentaryOutside{};
    using ArticulationKey=std::tuple<int,int,int,int,int>;
    std::map<ArticulationKey,int> articulationIndices;
    string tag,path;
    auto finish=[&] {
        if(tag!="region") return;
        auto get=[&](string k,int v){return current.count(k)?std::stoi(current[k]):v;};
        auto note=[&](string k,int v){return current.count(k)?key(current[k]):v;};
        auto num=[&](string k){return current.count(k)?std::stod(current[k]):0.;};
        Region z;
        z.lo=note("lokey",note("key",0)); z.hi=note("hikey",note("key",127));
        z.root=note("pitch_keycenter",note("key",60));
        z.lv=get("lovel",0); z.hv=get("hivel",127);
        z.tuning=num("transpose")+num("tune")/100;
        z.gain=std::pow(10.,std::clamp(num("volume"),-120.,24.)/20);
        z.pan=std::clamp(num("pan")/100,-1.,1.);
        if(!std::isfinite(z.pan+z.tuning+z.gain)||std::abs(z.tuning)>240||z.root<0||z.root>127)
            throw std::runtime_error("Invalid region");
        z.group=get("group",0);z.offBy=get("off_by",0);
        z.fastOff=current["off_mode"]!="normal";
        auto swNote=[&](const string& op){return current.count(op)?switchKey(current.at(op)):-1;};
        z.sw=swNote("sw_last");z.down=swNote("sw_down");z.up=swNote("sw_up");
        z.previous=swNote("sw_previous");
        const int start=swNote("sw_default"), low=swNote("sw_lokey"), high=swNote("sw_hikey");
        const bool explicitRange=low>=0&&high>=0;
        if((low>=0)!=(high>=0)|| (explicitRange&&low>high))
            throw std::runtime_error("Invalid SFZ keyswitch range");
        if(explicitRange){
            if((z.sw>=0&&(z.sw<low||z.sw>high))||(start>=0&&(start<low||start>high)))
                throw std::runtime_error("SFZ keyswitch outside range");
            auto it=std::find_if(b.switchDomains.begin(),b.switchDomains.end(),[&](const SwitchDomain& d){
                return d.lo==low&&d.hi==high;
            });
            if(it==b.switchDomains.end()){
                if(b.switchDomains.size()>=maxSwitchDomains)throw std::runtime_error("Too many SFZ keyswitch ranges");
                b.switchDomains.push_back({low,high,start});
                z.swDomain=int(b.switchDomains.size())-1;
            }else{
                z.swDomain=int(it-b.switchDomains.begin());
                if(start>=0)it->initial=start;
            }
            for(int k=low;k<=high;++k)b.switches[k]=b.sticky[k]=true;
        }else{
            // Compatibility: banks without bounds reserve the explicitly named controls.
            if(start>=0)b.legacyInitial=start;
            if(z.sw>=0)b.legacySticky[z.sw]=b.sticky[z.sw]=b.switches[z.sw]=true;
        }
        if(start>=0)b.initial=start;
        for(int k:{z.down,z.up}){
            if(k<0)continue;
            if(explicitRange)momentaryOutside[k]=true;
            else b.switches[k]=true;
        }
        for(int k:{z.sw,z.down,z.up})
            if(k>=0&&current.count("sw_label"))b.labels[k]=current["sw_label"];
        z.lowRand=num("lorand");z.highRand=current.count("hirand")?num("hirand"):1.;
        if(!(z.lowRand>=0&&z.highRand<=1&&z.lowRand<=z.highRand))throw std::runtime_error("Invalid SFZ random range");
        z.length=std::max(1,get("seq_length",1));
        z.position=get("seq_position",1);
        if(z.position<1||z.position>z.length)throw std::runtime_error("Invalid seq_position");
        const auto trigger=current["trigger"];
        if(trigger=="release_key")z.trigger=Trigger::keyUp;
        if(trigger=="release")z.trigger=Trigger::release;
        auto env=[&](string name){
            if(!current.count(name))return -1.;
            double value=num(name);
            if(!std::isfinite(value)||value<0||value>1000)throw std::runtime_error("Invalid SFZ envelope");
            return value;
        };
        z.attack=env("ampeg_attack");z.decay=env("ampeg_decay");
        z.sustainLevel=std::min(100.,env("ampeg_sustain"));z.release=env("ampeg_release");
        auto mode=current["loop_mode"];
        z.one=mode=="one_shot"||z.trigger!=Trigger::attack; z.sustain=mode=="loop_sustain";
        z.loop=z.sustain||mode=="loop_continuous";
        z.offset=get("offset",0); z.end=get("end",-1);
        z.ls=get("loop_start",0);z.le=get("loop_end",-1);
        if(current["sample"].empty())throw std::runtime_error("SFZ region without sample");
        auto file=path+current.at("sample");
        std::replace(file.begin(),file.end(),'\\','/');
        if(!cache.count(file)){
            auto sample=read(file);
            const auto slash=file.find_last_of('/');
            sample.sourceName=slash==string::npos?file:file.substr(slash+1);
            cache[file]=int(b.samples.size());
            b.samples.push_back(std::move(sample));
        }
        z.sample=cache.at(file);
        if(z.sw>=0||z.down>=0||z.up>=0||z.previous>=0){
            // A domain only affects persistent selections. Identical momentary
            // or previous-note conditions in different groups remain one item.
            const int domain=z.sw>=0?z.swDomain:-1;
            const ArticulationKey k{domain,z.sw,z.down,z.up,z.previous};
            auto [it,inserted]=articulationIndices.emplace(k,int(b.articulations.size()));
            if(inserted){
                Articulation a;
                a.domain=domain;a.select=z.sw;a.down=z.down;a.up=z.up;a.previous=z.previous;
                b.articulations.push_back(std::move(a));
            }
            z.articulationIndex=it->second;
            auto& a=b.articulations[z.articulationIndex];
            ++a.regions;
            if(z.trigger==Trigger::attack)++a.attacks;
            else if(z.trigger==Trigger::keyUp)++a.keyUps;
            else ++a.releases;
            const int playableLow=std::max(z.lo,0),playableHigh=std::min(z.hi,127);
            if(playableLow<=playableHigh){
                a.lowKey=std::min(a.lowKey,playableLow);
                a.highKey=std::max(a.highKey,playableHigh);
            }
            const auto label=current.find("sw_label");
            if(label!=current.end()&&!label->second.empty()&&
               std::find(a.labels.begin(),a.labels.end(),label->second)==a.labels.end())
                a.labels.push_back(label->second);
        }
        b.zones.push_back(z);
    };
    src=std::regex_replace(src,std::regex("//[^\\n]*"),"");
    if(src.find("#include")!=string::npos) throw std::runtime_error("SFZ #include unsupported");
    std::regex token(R"(<(\w+)>|(\w+)\s*=)");
    for(std::sregex_iterator i(src.begin(),src.end(),token),end;i!=end;) {
        const bool header=(*i)[1].matched;
        auto name=(*i)[header?1:2].str();
        auto a=i->position()+i->length();
        ++i;
        if(header) {
            finish();tag=name;
            if(tag=="global") current.clear();
            else if(tag=="master") current=global;
            else if(tag=="group") current=master;
            else current=group;
            if(tag=="global") global=master=group=current;
            if(tag=="master") master=group=current;
            if(tag=="group") group=current;
        } else {
            string value=src.substr(a,(i==end?src.size():i->position())-a);
            value.erase(value.find_last_not_of(" \t\r\n\"")+1);
            value.erase(0,value.find_first_not_of(" \t\r\n\""));
            auto op=name;
            if(op=="default_path") path=value;
            current[op]=value;
            if(tag=="global") global=master=group=current;
            if(tag=="master") master=group=current;
            if(tag=="group") group=current;
        }
    }
    finish();
    // With an explicit range, momentary conditions may refer to a playable
    // note outside that range. Only standalone control notes are reserved.
    for(int k=0;k<128;++k)if(momentaryOutside[k]&&!b.switches[k]){
        const bool playable=std::any_of(b.zones.begin(),b.zones.end(),[&](const Region& z){
            return k>=z.lo&&k<=z.hi;
        });
        if(!playable)b.switches[k]=true;
    }
    std::array<bool,128> ambiguous{};
    for(auto& a:b.articulations)if(a.select>=0){
        const int initial=a.domain>=0?b.switchDomains[a.domain].initial:b.legacyInitial;
        a.defaultLatch=a.select==initial;
        auto& label=b.selectionLabels[a.select];
        if(a.labels.size()!=1)ambiguous[a.select]=true;
        else if(label.empty())label=a.labels.front();
        else if(label!=a.labels.front())ambiguous[a.select]=true;
    }
    for(int k=0;k<128;++k)if(ambiguous[k])b.selectionLabels[k].clear();
    // Build the immutable keyboard legend once, off the audio thread.
    std::array<bool,128> keyboardAmbiguous{};
    for(const auto& a:b.articulations){
        if(a.select>=0&&a.domain>=0)b.switchDomains[a.domain].assigned.set(a.select);
        auto mark=[&](int note,KeyboardRole role){
            if(note<0)return;
            b.keyboardRoles[note]|=role;
            auto& label=b.keyboardLabels[note];
            if(a.labels.size()!=1)keyboardAmbiguous[note]=true;
            else if(label.empty())label=a.labels.front();
            else if(label!=a.labels.front())keyboardAmbiguous[note]=true;
        };
        mark(a.select,keyboardPersistent);mark(a.down,keyboardDown);
        mark(a.up,keyboardUp);mark(a.previous,keyboardPrevious);
    }
    for(int k=0;k<128;++k)if(keyboardAmbiguous[k])b.keyboardLabels[k].clear();
    if(b.zones.empty()) throw std::runtime_error("No SFZ regions");
    return b;
}
inline Bank demo(int id) {
    Bank b;
    for(int n=24;n<=96;n+=12) {
        Sample s;
        for(int i=0;i<44100*4;++i) {
            double t=i/44100.,p=tau*t*440*std::exp2((n-69)/12.);
            double u=std::sin(p),v=std::sin(p*2.002),w=std::sin(p*3.007);
            double a[]={ (u+.32*v+.13*w*std::exp(-4*t))*std::exp(-1.45*t),
              (u+.42*std::sin(p*3.72)+.23*std::sin(p*7.3))*std::exp(-.85*t),
              (u+.6*std::sin(p*1.004)+.27*v)*(1-std::exp(-4*t)),
              std::sin(p+1.6*v*std::sin(t*3))+.3*w, std::tanh(2*u+.6*v)+.55*std::sin(.5*p)};
            s.l.push_back(float(a[id]*.42*std::min(1.,(4-t)*5)));
        }
        Region z;z.root=n;z.lo=n==24?0:n-6;z.hi=n==96?127:n+5;
        z.sample=int(b.samples.size()); b.samples.push_back(std::move(s));b.zones.push_back(z);
    }
    return b;
}
}

