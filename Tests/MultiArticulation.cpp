#include "../Source/ExpressionMap.h"
#include "../Source/DawArticulationExport.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(){
    Layers rack;rack.prepare(48000);
    auto sample=[](string){Sample s;s.l.resize(4096);return s;};
    rack.part[0].bank=parse("<master> sw_lokey=12 sw_hikey=16 sw_default=12 "
        "<region> key=60 sw_last=12 sample=a "
        "<region> key=60 sw_last=14 sample=b "
        "<master> sw_lokey=14 sw_hikey=18 sw_default=18 "
        "<region> key=61 sw_last=14 sample=c "
        "<region> key=61 sw_last=18 sample=d "
        "<master> <region> key=62 sw_last=20 sample=e",sample);
    rack.part[1].bank=parse("<region> key=65 sw_last=14 sample=f",sample);
    rack.reset();std::array<std::uint32_t,4> generation{3,4,5,6};
    ArticulationAutomation routes;
    CHECK(routes.bind(rack,0,1,{0,14}));
    CHECK(routes.add(rack,0,1,{1,14}));
    CHECK(routes.add(rack,0,1,{-1,20}));
    CHECK(routes.add(rack,0,1,{1,14})); // duplicate no-op
    CHECK(routes.layers[0].targetCount(1)==3);
    CHECK(!routes.add(rack,0,1,{0,12})); // same-domain conflict
    CHECK(!routes.add(rack,0,1,{1,17})); // unassigned
    CHECK(routes.configureCC(0,22));
    rack.on(60,.8f);
    CHECK(routes.controller(rack,generation,22,1));
    CHECK(rack.part[0].domainSelection[0]==15&&rack.part[0].domainSelection[1]==15&&rack.part[0].legacyArticulation==20);
    CHECK(rack.part[0].notes[60].down&&!rack.part[0].notes[14].down&&!rack.part[0].notes[20].down);
    CHECK(rack.part[1].legacyArticulation!=14);
    rack.off(60);
    ArticulationCommand bad{3,0,0,12};bad.extras[0]={1,17};
    CHECK(!applyArticulationCommand(rack,generation,bad)&&rack.part[0].domainSelection[0]==15);
    bad.extras[0]={0,14};CHECK(!applyArticulationCommand(rack,generation,bad)&&rack.part[0].domainSelection[0]==15);
    ArticulationCommand combo{3,0,0,12};combo.extras[0]={1,18};
    ArticulationQueue q;CHECK(q.push(combo));ArticulationCommand read;CHECK(q.pop(read));
    CHECK(applyArticulationCommand(rack,generation,read));
    CHECK(rack.part[0].domainSelection[0]==13&&rack.part[0].domainSelection[1]==19);
    ++generation[0];CHECK(!applyArticulationCommand(rack,generation,read));
    // Portable map v2 round-trip, v1 remains readable, rejection is atomic.
    ExpressionMap map;map.signature=expressionSignature(rack.part[0].bank);map.route=routes.layers[0];map.names[0]="Legato + Mute + Color";
    const auto encoded=encodeExpressionMap(map);CHECK(encoded.find("MAP 2")!=std::string::npos);
    ExpressionMap decoded;CHECK(decodeExpressionMap(encoded,decoded)&&decoded.route.targetCount(1)==3);
    CHECK(expressionCompatible(rack.part[0].bank,decoded));
    const auto end=encoded.find("end\n");
    CHECK(!decodeExpressionMap(encoded.substr(0,end)+"add 1 1 18\nend\n",decoded));
    CHECK(decoded.route.targetCount(1)==3);
    auto before=decoded;before.route.extras[0][0]={1,17};
    CHECK(!applyExpressionMap(rack,routes,0,before)&&routes.layers[0].targetCount(1)==3);
    ArticulationAutomation restored;restored.restore(rack,routes);CHECK(restored.layers[0].targetCount(1)==3);
    auto corrupted=routes;corrupted.layers[0].extras[0][0]={1,17};restored.restore(rack,corrupted);
    CHECK(restored.layers[0].targetCount(1)==0);
    CHECK(expressionLogic(decoded,"Combo").find("Legato + Mute + Color")!=std::string::npos);
    CHECK(expressionCubase(decoded,"Combo").find("name=\"data2\" value=\"1\"")!=std::string::npos);
    CHECK(routes.remove(0,1,0)&&routes.layers[0].targetCount(1)==2&&routes.layers[0].slots[0].domain==1);
    CHECK(routes.bind(rack,0,1,{0,12})&&routes.layers[0].targetCount(1)==1);
    CHECK(routes.clear(0,1)&&routes.layers[0].targetCount(1)==0);
    // Capacity (and no allocation when dispatching): a ninth domain is refused.
    auto& bank=rack.part[2].bank;
    for(int i=0;i<9;++i){SwitchDomain d{20+i,20+i,20+i};d.assigned.set(20+i);bank.switchDomains.push_back(d);}
    for(int i=0;i<8;++i)CHECK(routes.add(rack,2,16,{i,20+i}));
    CHECK(!routes.add(rack,2,16,{8,28})&&routes.layers[2].targetCount(16)==8);
    CHECK(routes.select(rack,generation,2,16));
    for(int i=0;i<8;++i)CHECK(rack.part[2].domainSelection[i]==21+i);
    CHECK(rack.part[2].domainSelection[8]==0);
    std::cout<<"Atomic multi-domain slots, CC, queue, rollback, v2 maps, legacy compatibility, eight-target capacity OK\n";
}
