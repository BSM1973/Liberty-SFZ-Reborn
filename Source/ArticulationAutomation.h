#pragma once
#include "ArticulationManager.h"
#include <charconv>
#include <string_view>

namespace reborn {
// XML attributes must be complete decimal integers. JUCE's permissive integer
// conversion can turn malformed input into note/domain 0, a valid target.
inline int articulationInteger(std::string_view text,int fallback){
    if(text.empty())return fallback;
    int value=0;
    const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);
    return parsed.ec==std::errc{}&&parsed.ptr==text.data()+text.size()?value:fallback;
}

struct ArticulationAutomation {
    static constexpr int count=16;
    struct Layer {
        int cc=-1; // disabled; 0 is not a selectable slot
        std::array<ArticulationSlot,count> slots{};
        std::array<ArticulationExtras,count> extras{};
        int targetCount(int slot)const{
            if(slot<1||slot>count||!slots[slot-1].valid())return 0;
            int n=1;for(const auto& target:extras[slot-1])if(target.valid())++n;return n;
        }
        bool combined()const{for(int slot=1;slot<=count;++slot)if(targetCount(slot)>1)return true;return false;}
        bool add(int slot,ArticulationSlot target){
            if(slot<1||slot>count||!target.valid()||target.domain<-1||target.domain>=maxSwitchDomains)return false;
            auto& primary=slots[slot-1];auto& secondary=extras[slot-1];
            if(primary.empty()){primary=target;return true;}
            // One target per domain: duplicate is a no-op, conflicting selection is refused.
            if(primary.domain==target.domain)return primary.note==target.note;
            for(const auto& current:secondary)if(!current.empty()&&current.domain==target.domain)return current.note==target.note;
            for(auto& current:secondary)if(current.empty()){current=target;return true;}
            return false;
        }
        bool remove(int slot,int domain){
            if(slot<1||slot>count||!slots[slot-1].valid())return false;
            auto& primary=slots[slot-1];auto& secondary=extras[slot-1];
            if(primary.domain==domain){
                primary={};
                for(auto& current:secondary)if(current.valid()){primary=current;current={};break;}
                return true;
            }
            for(auto& current:secondary)if(current.valid()&&current.domain==domain){current={};return true;}
            return false;
        }
    };
    std::array<Layer,4> layers{};
    // Only general-purpose undefined MIDI CCs are exposed. Avoid bank select,
    // pedals, mod wheel, data entry, channel mode and RPN/NRPN.
    static bool allowedCC(int cc){return (cc>=20&&cc<=31)||(cc>=102&&cc<=119);}
    static bool validLayer(int layer){return layer>=0&&layer<4;}
    static bool validSlot(int slot){return slot>=1&&slot<=count;}
    static bool exists(const Bank& b,ArticulationSlot target){return articulationTargetExists(b,target);}
    bool configureCC(int layer,int cc){
        if(!validLayer(layer)||(cc!=-1&&!allowedCC(cc)))return false;
        if(cc!=-1)for(int i=0;i<4;++i)if(i!=layer&&layers[i].cc==cc)return false;
        layers[layer].cc=cc;return true;
    }
    bool bind(const Layers& rack,int layer,int slot,ArticulationSlot target){
        if(!validLayer(layer)||!validSlot(slot)||!exists(rack.part[layer].bank,target))return false;
        layers[layer].slots[slot-1]=target;layers[layer].extras[slot-1]={};return true;
    }
    bool add(const Layers& rack,int layer,int slot,ArticulationSlot target){
        if(!validLayer(layer)||!validSlot(slot)||!exists(rack.part[layer].bank,target))return false;
        return layers[layer].add(slot,target);
    }
    bool remove(int layer,int slot,int domain){
        return validLayer(layer)&&validSlot(slot)&&layers[layer].remove(slot,domain);
    }
    bool clear(int layer,int slot){
        if(!validLayer(layer)||!validSlot(slot))return false;
        layers[layer].slots[slot-1]={};layers[layer].extras[slot-1]={};return true;
    }
    bool select(Layers& rack,const std::array<std::uint32_t,4>& revisions,int layer,int slot)const{
        if(!validLayer(layer)||!validSlot(slot))return false;
        const auto target=layers[layer].slots[slot-1];
        return applyArticulationCommand(rack,revisions,{revisions[layer],layer,target.domain,target.note,layers[layer].extras[slot-1]});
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
            for(int s=1;s<=count;++s){
                const auto& route=saved.layers[i];
                if(!validArticulationCombination(rack.part[i].bank,route.slots[s-1],route.extras[s-1]))continue;
                layers[i].slots[s-1]=route.slots[s-1];layers[i].extras[s-1]=route.extras[s-1];
            }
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
