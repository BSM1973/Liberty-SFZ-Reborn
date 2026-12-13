#pragma once
#include <algorithm>
#include <cmath>
#include <vector>
#include <string>
#include <sstream>
#include <map>
#include <regex>
#include <stdexcept>
namespace reborn {
using std::string;
constexpr double tau=6.283185307179586;
struct Sample { std::vector<float> l,r; double rate=44100; };
struct Region {
    int sample=0,lo=0,hi=127,root=60,lv=0,hv=127,offset=0,end=-1,ls=0,le=-1;
    double tuning=0,gain=1,pan=0;
    bool loop=false,one=false,sustain=false;
};
struct Bank { std::vector<Sample> samples; std::vector<Region> zones; };
inline int key(string s) {
    auto i=string("C D EF G A B").find(char(std::toupper((unsigned char)s.at(0))));
    if(i==string::npos || s[0]==' ') return std::stoi(s);
    int d=s.at(1)=='#'?1:s[1]=='b'?-1:0;
    return int(i)+d+12*(1+std::stoi(s.substr(d?2:1)));
}
// Parse inherited opcode sets. The caller supplies file access and decoding.
template<class Read> Bank parse(string src,Read read) {
    Bank b;
    std::map<string,int> cache;
    using Set=std::map<string,string>;
    Set global,master,group,current;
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
        auto mode=current["loop_mode"];
        z.one=mode=="one_shot"; z.sustain=mode=="loop_sustain";
        z.loop=z.sustain||mode=="loop_continuous";
        z.offset=get("offset",0); z.end=get("end",-1);
        z.ls=get("loop_start",0);z.le=get("loop_end",-1);
        auto file=path+current.at("sample");
        std::replace(file.begin(),file.end(),'\\','/');
        if(!cache.count(file)) { cache[file]=int(b.samples.size()); b.samples.push_back(read(file)); }
        z.sample=cache.at(file);
        b.zones.push_back(z);
    };
    src=std::regex_replace(src,std::regex("//[^\\n]*"),"");
    if(src.find("#include")!=string::npos) throw std::runtime_error("SFZ #include unsupported");
    std::regex token(R"(<(\w+)>|(\w+)\s*=)");
    for(std::sregex_iterator i(src.begin(),src.end(),token),end;i!=end;) {
        auto m=*i; ++i;
        if(m[1].matched) {
            finish();tag=m[1].str();
            if(tag=="global") current.clear();
            else if(tag=="master") current=global;
            else if(tag=="group") current=master;
            else current=group;
            if(tag=="global") global=master=group=current;
            if(tag=="master") master=group=current;
            if(tag=="group") group=current;
        } else {
            auto a=m.position()+m.length();
            string value=src.substr(a,(i==end?src.size():i->position())-a);
            value.erase(value.find_last_not_of(" \t\r\n\"")+1);
            value.erase(0,value.find_first_not_of(" \t\r\n\""));
            auto op=m[2].str();
            if(op=="default_path") path=value;
            current[op]=value;
            if(tag=="global") global=master=group=current;
            if(tag=="master") master=group=current;
            if(tag=="group") group=current;
        }
    }
    finish();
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
