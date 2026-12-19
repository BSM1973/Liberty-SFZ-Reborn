#include "../Source/ExpressionMap.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(){
    Layers rack;
    auto sample=[](string){Sample s;s.l.resize(128);return s;};
    const std::string source="<global> sw_lokey=12 sw_hikey=28 sw_default=12 "
        "<region> key=60 sw_last=12 sw_label=Soft sample=a "
        "<region> key=60 sw_last=14 sw_label=Bright sample=b";
    rack.part[0].bank=parse(source,sample);
    rack.part[1].bank=parse(source,sample);
    rack.part[2].bank=parse("<region> key=60 sw_last=14 sw_label=Different sample=b",sample);
    ExpressionMap m;m.signature=expressionSignature(rack.part[0].bank);
    m.route.cc=22;m.route.slots[0]={0,12};m.route.slots[15]={0,14};
    m.names[0]=u8"Doux \"été é\"";m.names[15]="=danger\nBank 1 1";
    auto bytes=encodeExpressionMap(m);
    ExpressionMap restored;
    CHECK(decodeExpressionMap(bytes,restored)&&restored.signature==m.signature&&restored.route.cc==22);
    CHECK(restored.route.slots[15].note==14&&restored.names[0]==m.names[0]&&restored.names[15]=="=danger Bank 1 1");
    CHECK(expressionCompatible(rack.part[0].bank,restored)&&expressionCompatible(rack.part[1].bank,restored));
    CHECK(!expressionCompatible(rack.part[2].bank,restored));
    CHECK(encodeExpressionMap(restored)==bytes);
    std::string crlf;for(char c:bytes){if(c=='\n')crlf+='\r';crlf+=c;}
    CHECK(decodeExpressionMap(crlf,restored));
    CHECK(decodeExpressionMap("\xef\xbb\xbf"+bytes,restored));
    const auto replace=[&](std::string from,std::string to){auto copy=bytes;copy.replace(copy.find(from),from.size(),to);return copy;};
    CHECK(!decodeExpressionMap(replace("MAP 1","MAP 3"),restored));
    CHECK(!decodeExpressionMap(replace("cc 22","cc 64"),restored));
    CHECK(!decodeExpressionMap(replace("slot 16","slot 1"),restored));
    CHECK(!decodeExpressionMap(replace("slot 16 0 14","slot 16 128 14"),restored));
    CHECK(!decodeExpressionMap(replace("slot 16 0 14","slot 16 0 128"),restored));
    CHECK(!decodeExpressionMap(bytes+"junk",restored)&&!decodeExpressionMap(bytes.substr(0,bytes.size()-4),restored));
    CHECK(!decodeExpressionMap(std::string(ExpressionMap::maxBytes+1,'x'),restored));
    CHECK(restored.route.slots[15].note==14);
    ArticulationAutomation routes;
    CHECK(applyExpressionMap(rack,routes,0,restored)&&routes.layers[0].cc==22);
    CHECK(!applyExpressionMap(rack,routes,1,restored)&&routes.layers[1].cc==-1);
    auto bad=restored;bad.route.cc=23;bad.route.slots[15]={0,13};
    CHECK(!applyExpressionMap(rack,routes,0,bad)&&routes.layers[0].cc==22);
    CHECK(!applyExpressionMap(rack,routes,2,restored));
    CHECK(routes.configureCC(0,-1)&&applyExpressionMap(rack,routes,1,restored));
    ArticulationAutomation::Layer route;route.slots[4]={0,12};
    auto fill=fillExpressionSlots(rack.part[0].bank,route);
    CHECK(fill.added==1&&fill.remaining==0&&route.slots[4].note==12&&route.slots[0].note==14);
    CHECK(fillExpressionSlots(rack.part[0].bank,route).added==0);
    const auto csv=expressionCSV(restored,1),reabank=expressionReabank(restored,"Bank\nname");
    CHECK(csv.find("Articulation B,16")!=std::string::npos&&csv.find("'=danger")!=std::string::npos);
    CHECK(reabank.find("Bank * * Bank name\n")!=std::string::npos);
    CHECK(reabank.find("//! o=cc:22,16\n16 =danger Bank 1 1")!=std::string::npos);
    auto midi=expressionMidi(restored);
    CHECK(midi.size()>22&&std::string(midi.begin(),midi.begin()+4)=="MThd");
    CHECK(std::string(midi.begin()+14,midi.begin()+18)=="MTrk");
    const unsigned size=(unsigned(midi[18])<<24)|(unsigned(midi[19])<<16)|(unsigned(midi[20])<<8)|midi[21];
    CHECK(size==midi.size()-22);
    const std::vector<std::uint8_t> cc1{0,0xb0,22,1},cc16{0,0xb0,22,16};
    CHECK(std::search(midi.begin(),midi.end(),cc1.begin(),cc1.end())!=midi.end());
    CHECK(std::search(midi.begin(),midi.end(),cc16.begin(),cc16.end())!=midi.end());
    restored.route.cc=-1;CHECK(expressionReabank(restored,"Bank").empty()&&expressionMidi(restored).empty());
    std::cout<<"Portable maps, malformed input, CC conflicts, auto assignment, CSV/Reaticulate/SMF exports OK\n";
}
