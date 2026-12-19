#pragma once
#include "Layers.h"
#include <atomic>

namespace reborn {
// Two words per mask, fixed cost. The callback never reads labels or allocates.
struct KeyboardSwitchState {
    using Mask=std::array<std::uint64_t,2>;
    Mask selected{},held{};
    static void set(Mask& m,int n){if(n>=0&&n<128)m[n/64]|=std::uint64_t(1)<<(n%64);}
    static bool has(const Mask& m,int n){return n>=0&&n<128&&(m[n/64]&(std::uint64_t(1)<<(n%64)))!=0;}
    bool isSelected(int n)const{return has(selected,n);}
    bool isHeld(int n)const{return has(held,n);}
    void add(const Engine& e){
        const auto& b=e.bank;
        if(b.articulations.empty())return;
        const int legacy=e.legacyArticulation>=0?e.legacyArticulation:b.legacyInitial;
        if(legacy>=0&&legacy<128&&b.legacySticky[legacy])set(selected,legacy);
        for(size_t i=0;i<b.switchDomains.size();++i){
            const auto& d=b.switchDomains[i];
            const auto value=e.domainSelection[i];
            const int note=value?int(value)-1:d.initial;
            // A gap changes the latch but is not a mapped articulation.
            if(note>=0&&note<128&&d.assigned.test(note))set(selected,note);
        }
        for(int n=0;n<128;++n)
            if((b.keyboardRoles[n]&(keyboardDown|keyboardUp))&&e.notes[n].down)set(held,n);
    }
};
class KeyboardSwitchDisplay {
    static_assert(std::atomic<std::uint64_t>::is_always_lock_free);
    std::atomic<std::uint64_t> revision{0};
    std::array<std::atomic<std::uint64_t>,4> words{};
public:
    KeyboardSwitchDisplay(){for(auto& word:words)word.store(0,std::memory_order_relaxed);}
    // Single writer under processor callback/lifecycle serialization.
    // Avoid publishing unchanged states; readers get all layers as one snapshot.
    void publish(const Layers& rack){
        KeyboardSwitchState state;
        for(const auto& engine:rack.part)state.add(engine);
        const std::array<std::uint64_t,4> next{state.selected[0],state.selected[1],state.held[0],state.held[1]};
        bool changed=false;
        for(size_t i=0;i<next.size();++i)changed|=words[i].load(std::memory_order_relaxed)!=next[i];
        if(!changed)return;
        revision.fetch_add(1,std::memory_order_seq_cst);
        for(size_t i=0;i<next.size();++i)words[i].store(next[i],std::memory_order_seq_cst);
        revision.fetch_add(1,std::memory_order_seq_cst);
    }
    bool read(KeyboardSwitchState& state)const{
        for(int retry=0;retry<3;++retry){
            const auto before=revision.load(std::memory_order_seq_cst);
            if(before&1)continue;
            KeyboardSwitchState copy;
            copy.selected={words[0].load(std::memory_order_seq_cst),words[1].load(std::memory_order_seq_cst)};
            copy.held={words[2].load(std::memory_order_seq_cst),words[3].load(std::memory_order_seq_cst)};
            if(before==revision.load(std::memory_order_seq_cst)){state=copy;return true;}
        }
        return false;
    }
};
}
