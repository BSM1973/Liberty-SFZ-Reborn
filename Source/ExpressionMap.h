#pragma once
#include "ArticulationAutomation.h"
#include <iomanip>
#include <locale>
#include <sstream>

namespace reborn {
// Versioned, sample-path-free exchange for one layer. The signature is a
// compatibility check, not a cryptographic signature or licensing mechanism.
struct ExpressionMap {
    static constexpr size_t maxBytes=65536;
    std::uint64_t signature=0;
    ArticulationAutomation::Layer route;
    std::array<std::string,ArticulationAutomation::count> names{};
};
inline std::uint64_t expressionSignature(const Bank& b){
    std::uint64_t h=14695981039346656037ull;
    auto byte=[&](unsigned char value){h^=value;h*=1099511628211ull;};
    auto number=[&](int value){auto v=std::uint32_t(value);for(int i=0;i<4;++i){byte(v&255);v>>=8;}};
    auto label=[&](const std::string& value){number(int(value.size()));for(unsigned char c:value)byte(c);};
    number(int(b.switchDomains.size()));number(b.legacyInitial);
    for(const auto& d:b.switchDomains){
        number(d.lo);number(d.hi);number(d.initial);
        for(int n=0;n<128;++n)byte(d.assigned.test(n));
    }
    for(int n=0;n<128;++n)byte(b.legacySticky[n]);
    number(int(b.articulations.size()));
    for(const auto& a:b.articulations){
        number(a.domain);number(a.select);number(a.down);number(a.up);number(a.previous);
        number(a.lowKey);number(a.highKey);number(a.regions);number(a.attacks);number(a.keyUps);number(a.releases);
        number(int(a.labels.size()));for(const auto& name:a.labels)label(name);
    }
    return h;
}
// Labels are single-line metadata, never interpreted as commands. Preserve
// UTF-8 bytes but remove control characters to prevent text-format injection.
inline std::string expressionLabel(std::string name){
    for(auto& c:name)if(static_cast<unsigned char>(c)<32||static_cast<unsigned char>(c)==127)c=' ';
    if(name.size()>512){
        size_t end=512;
        while(end>0&&(static_cast<unsigned char>(name[end])&0xc0)==0x80)--end;
        name.resize(end);
    }
    return name;
}
inline bool expressionEmpty(const ExpressionMap& m){
    for(const auto& s:m.route.slots)if(s.valid())return false;
    return true;
}
inline bool expressionCompatible(const Bank& b,const ExpressionMap& m){
    if(m.signature!=expressionSignature(b)||(m.route.cc!=-1&&!ArticulationAutomation::allowedCC(m.route.cc)))return false;
    for(int i=0;i<ArticulationAutomation::count;++i){
        const auto primary=m.route.slots[i];const auto& extra=m.route.extras[i];
        if(primary.empty()){
            for(const auto& target:extra)if(!target.empty())return false;
        }else if(!validArticulationCombination(b,primary,extra))return false;
    }
    return true;
}
inline std::string encodeExpressionMap(const ExpressionMap& m){
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"LIBERTY_EXPRESSION_MAP "<<(m.route.combined()?2:1)<<"\n"<<"bank "<<std::hex<<std::setw(16)<<std::setfill('0')<<m.signature
       <<std::dec<<"\ncc "<<m.route.cc<<"\n";
    for(int i=0;i<ArticulationAutomation::count;++i){
        const auto s=m.route.slots[i];
        if(s.valid()){
            out<<"slot "<<i+1<<" "<<s.domain<<" "<<s.note<<" "<<std::quoted(expressionLabel(m.names[i]))<<"\n";
            for(const auto& target:m.route.extras[i])if(target.valid())
                out<<"add "<<i+1<<" "<<target.domain<<" "<<target.note<<"\n";
        }
    }
    out<<"end\n";return out.str();
}
inline bool decodeExpressionMap(const std::string& source,ExpressionMap& result){
    if(source.empty()||source.size()>ExpressionMap::maxBytes)return false;
    std::istringstream input(source);input.imbue(std::locale::classic());
    ExpressionMap candidate;std::string line,word,hash;int version=0;
    auto clean=[](std::string& s){if(!s.empty()&&s.back()=='\r')s.pop_back();};
    auto onlyEnd=[](std::istringstream& stream){stream>>std::ws;return stream.eof();};
    if(!std::getline(input,line))return false;clean(line);
    if(line.size()>=3&&line.compare(0,3,"\xef\xbb\xbf")==0)line.erase(0,3);
    std::istringstream header(line);header.imbue(std::locale::classic());
    if(!(header>>word>>version)||word!="LIBERTY_EXPRESSION_MAP"||(version!=1&&version!=2)||!onlyEnd(header))return false;
    if(!std::getline(input,line))return false;clean(line);
    std::istringstream bank(line);bank.imbue(std::locale::classic());
    if(!(bank>>word>>hash)||word!="bank"||hash.size()!=16||!onlyEnd(bank))return false;
    for(char c:hash){
        int n=c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:c>='A'&&c<='F'?c-'A'+10:-1;
        if(n<0)return false;candidate.signature=(candidate.signature<<4)|std::uint64_t(n);
    }
    if(!std::getline(input,line))return false;clean(line);
    std::istringstream cc(line);cc.imbue(std::locale::classic());
    if(!(cc>>word>>candidate.route.cc)||word!="cc"||!onlyEnd(cc)||
       (candidate.route.cc!=-1&&!ArticulationAutomation::allowedCC(candidate.route.cc)))return false;
    bool ended=false;
    while(std::getline(input,line)){
        clean(line);
        if(ended){if(line.find_first_not_of(" \t")!=std::string::npos)return false;continue;}
        if(line=="end"){ended=true;continue;}
        std::istringstream row(line);row.imbue(std::locale::classic());int slot=0;ArticulationSlot target;std::string name;
        if(!(row>>word>>slot>>target.domain>>target.note)||!ArticulationAutomation::validSlot(slot)||
           target.domain<-1||target.domain>=maxSwitchDomains||!target.valid())return false;
        if(word=="add"){
            const int before=candidate.route.targetCount(slot);
            if(version!=2||before==0||!onlyEnd(row)||!candidate.route.add(slot,target)||
               candidate.route.targetCount(slot)!=before+1)return false;
            continue;
        }
        if(word!="slot"||candidate.route.slots[slot-1].valid())return false;
        row>>std::ws;if(row.peek()!='"'||!(row>>std::quoted(name))||!onlyEnd(row)||name.size()>512||name!=expressionLabel(name))return false;
        candidate.route.slots[slot-1]=target;candidate.names[slot-1]=std::move(name);
    }
    if(!ended)return false;result=std::move(candidate);return true;
}
// Transactional, single-layer import. No changes on mismatch or CC conflict.
inline bool applyExpressionMap(const Layers& rack,ArticulationAutomation& automation,int layer,const ExpressionMap& map){
    if(!ArticulationAutomation::validLayer(layer)||!expressionCompatible(rack.part[layer].bank,map))return false;
    auto next=automation;
    if(!next.configureCC(layer,map.route.cc))return false;
    next.layers[layer]=map.route;automation=next;return true;
}
struct ExpressionFill {int added=0,remaining=0;};
inline ExpressionFill fillExpressionSlots(const Bank& bank,ArticulationAutomation::Layer& route){
    ExpressionFill result;
    std::array<std::bitset<128>,maxSwitchDomains+1> seen{};
    auto mark=[&](ArticulationSlot s){if(ArticulationAutomation::exists(bank,s))seen[s.domain+1].set(s.note);};
    for(int i=0;i<ArticulationAutomation::count;++i){
        mark(route.slots[i]);for(const auto& target:route.extras[i])mark(target);
    }
    for(const auto& a:bank.articulations){
        const ArticulationSlot target{a.domain,a.select};
        if(!ArticulationAutomation::exists(bank,target)||seen[target.domain+1].test(target.note))continue;
        seen[target.domain+1].set(target.note);
        auto it=std::find_if(route.slots.begin(),route.slots.end(),[](auto s){return !s.valid();});
        if(it==route.slots.end())++result.remaining;
        else{*it=target;++result.added;}
    }
    return result;
}
inline std::string expressionName(const ExpressionMap& map,int slot){
    const auto name=expressionLabel(map.names[slot-1]);
    return name.empty()?"Slot "+std::to_string(slot):name;
}
inline std::string expressionCSV(const ExpressionMap& map,int layer){
    auto csv=[](std::string s){
        // Guard formula injection if opened in spreadsheet software.
        const auto first=s.find_first_not_of(" \t");
        if(first!=std::string::npos&&std::string("=+-@").find(s[first])!=std::string::npos)s.insert(0,"'");
        std::string result="\"";for(char c:s){result+=c;if(c=='"')result+='"';}return result+'"';
    };
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"Slot,Articulation,SFZ domain,SFZ MIDI note,CC,CC value,DAW parameter,DAW value\r\n";
    for(int s=1;s<=ArticulationAutomation::count;++s){
        const auto target=map.route.slots[s-1];if(!target.valid())continue;
        auto row=[&](ArticulationSlot part){
            out<<s<<","<<csv(expressionName(map,s))<<","<<part.domain<<","<<part.note<<",";
            if(map.route.cc>=0)out<<map.route.cc<<","<<s;else out<<",";
            out<<",Articulation "<<char('A'+layer)<<","<<s<<"\r\n";
        };
        row(target);for(const auto& extra:map.route.extras[s-1])if(extra.valid())row(extra);
    }
    return out.str();
}
// Documented Reaticulate syntax: let Reaticulate generate the persistent bank ID.
inline std::string expressionReabank(const ExpressionMap& map,std::string bankName){
    if(!ArticulationAutomation::allowedCC(map.route.cc)||expressionEmpty(map))return {};
    bankName=expressionLabel(std::move(bankName));if(bankName.empty())bankName="Liberty SFZ Reborn";
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"//! g=\"Liberty Music Software/SFZ Reborn\"\nBank * * "<<bankName<<"\n";
    for(int s=1;s<=ArticulationAutomation::count;++s)if(map.route.slots[s-1].valid())
        out<<"//! o=cc:"<<map.route.cc<<","<<s<<"\n"<<s<<" "<<expressionName(map,s)<<"\n";
    return out.str();
}
// SMF format 0, 480 PPQN, single channel-1 CC event per beat with a marker.
// The file is a reference/automation clip, not a performance with notes.
inline std::vector<std::uint8_t> expressionMidi(const ExpressionMap& map){
    if(!ArticulationAutomation::allowedCC(map.route.cc)||expressionEmpty(map))return {};
    std::vector<std::uint8_t> track;
    auto vlq=[&](unsigned value){
        std::uint8_t bytes[4];int n=0;bytes[n++]=value&127;
        while((value>>=7)!=0)bytes[n++]=std::uint8_t((value&127)|128);
        while(n)track.push_back(bytes[--n]);
    };
    auto str=[&](const std::string& s){track.insert(track.end(),s.begin(),s.end());};
    vlq(0);track.insert(track.end(),{0xff,0x51,3,7,0xa1,0x20}); // 120 BPM
    bool first=true;
    for(int s=1;s<=ArticulationAutomation::count;++s)if(map.route.slots[s-1].valid()){
        const auto name=expressionName(map,s);
        vlq(first?0:480);first=false;track.insert(track.end(),{0xff,0x06});vlq(unsigned(name.size()));str(name);
        vlq(0);track.insert(track.end(),{0xb0,std::uint8_t(map.route.cc),std::uint8_t(s)});
    }
    vlq(480);track.insert(track.end(),{0xff,0x2f,0});
    std::vector<std::uint8_t> file{'M','T','h','d',0,0,0,6,0,0,0,1,1,0xe0,'M','T','r','k'};
    const auto length=std::uint32_t(track.size());
    for(int shift=24;shift>=0;shift-=8)file.push_back(std::uint8_t(length>>shift));
    file.insert(file.end(),track.begin(),track.end());return file;
}
}
