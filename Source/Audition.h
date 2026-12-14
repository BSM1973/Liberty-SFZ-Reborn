#pragma once
#include "Layers.h"

namespace reborn {
struct AuditionChoice {
    enum class Problem { none, noRegion, noKey, noVelocity };
    int note=-1;
    int velocity=0; // Input MIDI velocity, before performance processing.
    Trigger trigger=Trigger::attack;
    Problem problem=Problem::noRegion;

    bool playable() const { return note>=0; }
};

inline AuditionChoice chooseAudition(const Layers& rack,const Mix& mix,const Settings& settings,int regionIndex){
    const auto& zones=rack.part[0].bank.zones;
    if(regionIndex<0 || size_t(regionIndex)>=zones.size())return {};
    const auto& region=zones[size_t(regionIndex)];
    const auto& layer=mix.layer[0];
    const int low=std::max({0,layer.lo,region.lo});
    const int high=std::min({127,layer.hi,region.hi});
    int note=-1;
    if(low<=high){
        const int centre=std::clamp(region.root,low,high);
        for(int distance=0;distance<=std::max(centre-low,high-centre);++distance){
            const int below=centre-distance,above=centre+distance;
            if(below>=low && !rack.reserved(below)){note=below;break;}
            if(above<=high && !rack.reserved(above)){note=above;break;}
        }
    }
    if(note<0)return {-1,0,region.trigger,AuditionChoice::Problem::noKey};

    const int soft=std::max(1,region.lv),loud=std::min(127,region.hv);
    constexpr int usual=102; // Preserve the original preview dynamics when playable.
    auto level=[&](int input){
        return std::max(1,int(std::round(settings.velocity(float(input)/127.f)*127.)));
    };
    const int preferred=level(usual);
    if(preferred>=soft && preferred<=loud)
        return {note,usual,region.trigger,AuditionChoice::Problem::none};
    // Search MIDI's exact integer grid. A fixed or steep response can skip a
    // velocity layer entirely. The middle of a reachable layer leaves headroom
    // for the humanisation and modulation in the normal performance path.
    int best=0,bestDistance=255;
    for(int input=1;soft<=loud && input<=127;++input){
        const int mapped=level(input);
        if(mapped<soft || mapped>loud)continue;
        const int distance=std::abs(2*mapped-soft-loud);
        if(distance<bestDistance ||
           (distance==bestDistance && std::abs(input-usual)<std::abs(best-usual))){
            best=input;bestDistance=distance;
        }
    }
    if(best==0)return {-1,0,region.trigger,AuditionChoice::Problem::noVelocity};
    return {note,best,region.trigger,AuditionChoice::Problem::none};
}
}
