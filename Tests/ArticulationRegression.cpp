#include "../Source/ExpressionMap.h"
#include "../Source/DawArticulationExport.h"
#include "../Source/KeyswitchEditor.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
static Sample sample(string name){
    Sample s;const float amplitude=name=="a"?.08f:name=="b"?.16f:name=="c"?.24f:.32f;
    for(int i=0;i<8192;++i)s.l.push_back(amplitude*float(std::sin(i*.1)));
    return s;
}
static int hits(const Engine& e,int z){
    return int(std::count_if(std::begin(e.voice),std::end(e.voice),[&](const Voice& v){return v.key>=0&&v.region==z;}));
}
int main(){
    for(const auto* bad:{"","junk","14junk","0x10","1.5"," 14","14 ","999999999999999999999","-999999999999999999999"})
        CHECK(articulationInteger(bad,-999)==-999);
    CHECK(articulationInteger("0",-999)==0&&articulationInteger("-1",-999)==-1&&articulationInteger("127",-999)==127);
    const auto source="<master> sw_lokey=0 sw_hikey=2 sw_default=0 "
        "<region> key=60 sw_last=0 sample=a "
        "<region> key=60 sw_last=2 sample=b "
        "<region> key=60 sw_last=0 trigger=release_key sample=a "
        "<region> key=60 sw_last=0 trigger=release sample=a "
        "<region> key=60 sw_last=2 trigger=release_key sample=b "
        "<region> key=60 sw_last=2 trigger=release sample=b "
        "<master> sw_lokey=125 sw_hikey=127 sw_default=125 "
        "<region> key=60 sw_last=125 sample=c "
        "<region> key=60 sw_last=127 sample=d";
    // Exercise every layer and slot, at each rate and block size, against
    // real sample playback driven by independently authored physical switches.
    auto rack=std::make_unique<Layers>();auto reference=std::make_unique<Layers>();
    ArticulationAutomation routes;std::array<std::uint32_t,4> generation{1,2,3,4};
    for(int layer=0;layer<4;++layer){
        rack->part[layer].bank=parse(source,sample);
        CHECK(routes.configureCC(layer,20+layer));
        for(int slot=1;slot<=16;++slot){
            CHECK(routes.bind(*rack,layer,slot,{0,slot&1?2:0}));
            CHECK(routes.add(*rack,layer,slot,{1,slot&2?127:125}));
        }
    }
    int cases=0;
    for(int rate:{44100,48000,96000,192000})for(int count:{32,64,127,512,1024}){
        rack->prepare(rate);reference->prepare(rate);
        for(int layer=0;layer<4;++layer){
            auto& e=rack->part[layer];auto& r=reference->part[layer];r.bank=e.bank;
            for(int slot=1;slot<=16;++slot){
                e.reset();r.reset();
                const int a=slot&1?2:0,b=slot&2?127:125;
                CHECK(routes.controller(*rack,generation,20+layer,slot));
                r.on(a,1);r.off(a);r.on(b,1);r.off(b);
                CHECK(!e.notes[a].down&&!e.notes[b].down&&e.previousNote==-1);
                e.on(60,.7f);r.on(60,.7f);
                CHECK(hits(e,a==2?1:0)==1&&hits(e,b==127?7:6)==1);
                float left[1024],right[1024],expectedL[1024],expectedR[1024];
                e.render(left,right,count);r.render(expectedL,expectedR,count);
                double energy=0;
                for(int i=0;i<count;++i){
                    CHECK(std::isfinite(left[i])&&std::isfinite(right[i]));
                    CHECK(std::abs(left[i]-expectedL[i])<1e-6f&&std::abs(right[i]-expectedR[i])<1e-6f);
                    energy+=std::abs(left[i]);
                }
                CHECK(energy>0);
                // After a new articulation selection, release samples still
                // belong to the note-on snapshot, including deferred pedal off.
                e.pedal(true);
                CHECK(routes.select(*rack,generation,layer,slot%2?2:1));
                e.off(60);CHECK(hits(e,a==2?4:2)==1&&hits(e,a==2?2:4)==0);
                CHECK(hits(e,3)==0&&hits(e,5)==0);
                e.pedal(false);CHECK(hits(e,a==2?5:3)==1&&hits(e,a==2?3:5)==0);
                ++cases;
            }
        }
    }
    // Old v1 maps and new v2 maps are deterministic. Failed imports leave all
    // existing routes untouched, including combinations on unrelated layers.
    ExpressionMap map;map.signature=expressionSignature(rack->part[0].bank);map.route=routes.layers[0];
    const auto bytes=encodeExpressionMap(map);
    ExpressionMap decoded;CHECK(decodeExpressionMap(bytes,decoded)&&encodeExpressionMap(decoded)==bytes);
    CHECK(!applyExpressionMap(*rack,routes,1,decoded)); // CC already owned
    for(int i=0;i<4;++i)for(int slot=1;slot<=16;++slot)CHECK(routes.layers[i].targetCount(slot)==2);
    auto malformed=bytes;malformed.insert(malformed.find("end\n"),"add 1 1 125\n");
    CHECK(!decodeExpressionMap(malformed,decoded)&&encodeExpressionMap(decoded)==bytes);
    map.route.extras={};const auto legacy=encodeExpressionMap(map);
    CHECK(legacy.find("MAP 1\n")!=std::string::npos&&decodeExpressionMap(legacy,decoded)&&encodeExpressionMap(decoded)==legacy);
    CHECK(decoded.route.targetCount(16)==1);
    // Saturation and stale revision: no lost/partial command at wraparound.
    ArticulationQueue queue;
    for(int repeat=0;repeat<3;++repeat){
        for(int i=0;i<64;++i)CHECK(queue.push({1,0,0,i%2?2:0}));
        CHECK(!queue.push({1,0,0,2}));
        for(int i=0;i<64;++i){ArticulationCommand c;CHECK(queue.pop(c)&&c.note==(i%2?2:0));}
        ArticulationCommand c;CHECK(!queue.pop(c));
    }
    CHECK(queue.push({1,0,0,2}));++generation[0];ArticulationCommand stale;
    CHECK(queue.pop(stale)&&!applyArticulationCommand(*rack,generation,stale));
    std::cout<<cases<<" audio equivalence and release cases across 4 layers, 16 slots, 4 sample rates, 5 block sizes; legacy maps, strict integers and queue OK\n";
}
