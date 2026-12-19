#pragma once
#include "ArticulationManager.h"

namespace reborn {
struct ArticulationSlot {
    int domain=-1,note=-1;
    bool valid()const{return note>=0&&note<128;}
};
struct ArticulationAutomation {
    static constexpr int count=16;
    struct Layer {
        int cc=-1; // disabled; 0 is not a selectable slot
        std::array<ArticulationSlot,count> slots{};
    };
    std::array<Layer,4> layers{};
    // Only general-purpose undefined MIDI CCs are exposed. Avoid bank select,
    // pedals, mod wheel, data entry, channel mode and RPN/NRPN.
    static bool allowedCC(int cc){return (cc>=20&&cc<=31)||(cc>=102&&cc<=119);}
    static bool validLayer(int layer){return layer>=0&&layer<4;}
    static bool validSlot(int slot){return slot>=1&&slot<=count;}
    static bool exists(const Bank& b,ArticulationSlot target){
        if(!target.valid())return false;
        if(target.domain==-1)return b.legacySticky[target.note];
        return target.domain>=0&&size_t(target.domain)<b.switchDomains.size()&&
               b.switchDomains[target.domain].assigned.test(target.note);
    }
    bool configureCC(int layer,int cc){
        if(!validLayer(layer)||(cc!=-1&&!allowedCC(cc)))return false;
        if(cc!=-1)for(int i=0;i<4;++i)if(i!=layer&&layers[i].cc==cc)return false;
        layers[layer].cc=cc;return true;
    }
    bool bind(const Layers& rack,int layer,int slot,ArticulationSlot target){
        if(!validLayer(layer)||!validSlot(slot)||!exists(rack.part[layer].bank,target))return false;
        layers[layer].slots[slot-1]=target;return true;
    }
    bool clear(int layer,int slot){
        if(!validLayer(layer)||!validSlot(slot))return false;
        layers[layer].slots[slot-1]={};return true;
    }
    bool select(Layers& rack,const std::array<std::uint32_t,4>& revisions,int layer,int slot)const{
        if(!validLayer(layer)||!validSlot(slot))return false;
        const auto target=layers[layer].slots[slot-1];
        return applyArticulationCommand(rack,revisions,{revisions[layer],layer,target.domain,target.note});
    }
    bool controller(Layers& rack,const std::array<std::uint32_t,4>& revisions,int cc,int value)const{
        if(!allowedCC(cc))return false;
        for(int i=0;i<4;++i)if(layers[i].cc==cc)return select(rack,revisions,i,value);
        return false;
    }
    // Restore only routes that still refer to declared persistent switches.
    void restore(const Layers& rack,const ArticulationAutomation& saved){
        *this={};
        for(int i=0;i<4;++i){
            configureCC(i,saved.layers[i].cc);
            for(int s=1;s<=count;++s)bind(rack,i,s,saved.layers[i].slots[s-1]);
        }
    }
};
// Block-rate host parameters are command selectors, not a continuous override.
// A stable value never overwrites a later physical keyswitch or MIDI CC.
struct ArticulationAutomationCursor {
    std::array<int,4> last{};
    void forget(int layer){last[layer]=-1;}
    void forget(){last.fill(-1);}
    bool change(int layer,int slot){
        if(last[layer]==slot)return false;
        last[layer]=slot;return ArticulationAutomation::validSlot(slot);
    }
};
}
