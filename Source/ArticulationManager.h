#pragma once
#include "Layers.h"
#include <atomic>

namespace reborn {
// Bank metadata is immutable. This view describes conditions for the NEXT
// note, not whether a sample is currently sounding.
struct ArticulationLayerState {
    std::array<std::uint8_t,maxSwitchDomains> selections{}; // note+1, 0=none
    std::array<std::uint64_t,2> held{};
    int legacy=-1,previous=-1;
    bool down(int n)const{return n>=0&&n<128&&(held[n/64]&(std::uint64_t(1)<<(n%64)))!=0;}
    bool selected(const Articulation& a)const{
        if(a.select<0)return false;
        if(a.domain<0)return legacy==a.select;
        return a.domain<maxSwitchDomains&&int(selections[a.domain])-1==a.select;
    }
    bool ready(const Articulation& a)const{
        return (a.select<0||selected(a))&&(a.down<0||down(a.down))&&
               (a.up<0||!down(a.up))&&(a.previous<0||a.previous==previous);
    }
    void capture(const Engine& e){
        *this={};
        const auto& b=e.bank;
        if(b.articulations.empty())return;
        legacy=e.legacyArticulation>=0?e.legacyArticulation:b.legacyInitial;
        previous=e.previousNote;
        for(size_t i=0;i<b.switchDomains.size();++i){
            const auto v=e.domainSelection[i];
            selections[i]=v?v:std::uint8_t(b.switchDomains[i].initial+1);
        }
        for(int n=0;n<128;++n)if((b.keyboardRoles[n]&(keyboardDown|keyboardUp))&&e.notes[n].down)
            held[n/64]|=std::uint64_t(1)<<(n%64);
    }
};
class ArticulationDisplay {
    static constexpr int wordsPerLayer=19;
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    using Words=std::array<std::uint64_t,wordsPerLayer>;
    std::array<std::array<std::atomic<std::uint64_t>,wordsPerLayer>,4> data{};
    std::array<std::atomic<std::uint64_t>,4> revision{};
public:
    ArticulationDisplay(){
        for(auto& row:data)for(auto& word:row)word.store(0,std::memory_order_relaxed);
        for(auto& word:revision)word.store(0,std::memory_order_relaxed);
    }
    void publish(const Layers& rack){
        for(int i=0;i<4;++i){
            ArticulationLayerState s;s.capture(rack.part[i]);Words next{};
            for(int j=0;j<int(rack.part[i].bank.switchDomains.size());++j)next[j/8]|=std::uint64_t(s.selections[j])<<((j%8)*8);
            next[16]=s.held[0];next[17]=s.held[1];
            next[18]=std::uint64_t(s.legacy+1)|(std::uint64_t(s.previous+1)<<8);
            bool changed=false;
            for(int j=0;j<wordsPerLayer;++j)changed|=data[i][j].load(std::memory_order_relaxed)!=next[j];
            if(!changed)continue;
            revision[i].fetch_add(1,std::memory_order_seq_cst);
            for(int j=0;j<wordsPerLayer;++j)data[i][j].store(next[j],std::memory_order_seq_cst);
            revision[i].fetch_add(1,std::memory_order_seq_cst);
        }
    }
    bool read(int layer,ArticulationLayerState& state)const{
        if(layer<0||layer>=4)return false;
        for(int attempt=0;attempt<3;++attempt){
            const auto before=revision[layer].load(std::memory_order_seq_cst);
            if(before&1)continue;
            Words words{};
            for(int j=0;j<wordsPerLayer;++j)words[j]=data[layer][j].load(std::memory_order_seq_cst);
            if(before!=revision[layer].load(std::memory_order_seq_cst))continue;
            for(int j=0;j<128;++j)state.selections[j]=std::uint8_t(words[j/8]>>((j%8)*8));
            state.held={words[16],words[17]};
            state.legacy=int(words[18]&255)-1;state.previous=int((words[18]>>8)&255)-1;
            return true;
        }
        return false;
    }
};
// A command can select up to eight distinct SFZ domains atomically, on one
// layer. No note-on, voice retrigger, pedal or previous-note mutation.
struct ArticulationSlot {
    int domain=-1,note=-1;
    bool valid()const{return note>=0&&note<128;}
    bool empty()const{return domain==-1&&note==-1;}
};
static constexpr int maxCombinationTargets=8;
using ArticulationExtras=std::array<ArticulationSlot,maxCombinationTargets-1>;
struct ArticulationCommand {
    std::uint32_t bankRevision=0;
    int layer=-1,domain=-1,note=-1;
    ArticulationExtras extras{};
};
inline bool articulationTargetExists(const Bank& b,ArticulationSlot target){
    if(!target.valid())return false;
    if(target.domain==-1)return b.legacySticky[target.note];
    return target.domain>=0&&target.domain<maxSwitchDomains&&size_t(target.domain)<b.switchDomains.size()&&
           b.switchDomains[target.domain].assigned.test(target.note);
}
inline bool validArticulationCombination(const Bank& bank,ArticulationSlot primary,const ArticulationExtras& extra){
    if(!articulationTargetExists(bank,primary))return false;
    std::bitset<maxSwitchDomains+1> domains;domains.set(primary.domain+1);
    for(const auto& target:extra){
        if(target.empty())continue;
        if(!articulationTargetExists(bank,target)||domains.test(target.domain+1))return false;
        domains.set(target.domain+1);
    }
    return true;
}
inline bool applyArticulationCommand(Layers& rack,const std::array<std::uint32_t,4>& revisions,const ArticulationCommand& c){
    if(c.layer<0||c.layer>=4||revisions[c.layer]!=c.bankRevision)return false;
    auto& e=rack.part[c.layer];const ArticulationSlot primary{c.domain,c.note};
    // Validate the entire selection before any change, including stale targets.
    if(!validArticulationCombination(e.bank,primary,c.extras))return false;
    auto select=[&](ArticulationSlot target){
        if(target.domain==-1)e.legacyArticulation=target.note;
        else e.domainSelection[target.domain]=std::uint8_t(target.note+1);
    };
    select(primary);
    for(const auto& target:c.extras)if(target.valid())select(target);
    e.articulation=c.note;
    return true;
}
// One GUI producer, one callback/lifecycle consumer. Bounded and allocation-free.
class ArticulationQueue {
    static_assert(std::atomic<unsigned>::is_always_lock_free);
    static constexpr unsigned capacity=64;
    std::array<ArticulationCommand,capacity> buffer{};
    std::atomic<unsigned> written{0},read{0};
public:
    bool push(ArticulationCommand c){
        const auto w=written.load(std::memory_order_relaxed);
        if(w-read.load(std::memory_order_acquire)>=capacity)return false;
        buffer[w%capacity]=c;written.store(w+1,std::memory_order_release);return true;
    }
    bool pop(ArticulationCommand& c){
        const auto r=read.load(std::memory_order_relaxed);
        if(r==written.load(std::memory_order_acquire))return false;
        c=buffer[r%capacity];read.store(r+1,std::memory_order_release);return true;
    }
    void discard(){read.store(written.load(std::memory_order_acquire),std::memory_order_release);}
};
}
