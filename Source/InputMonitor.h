#pragma once
#include <array>
#include <atomic>
#include <cstdint>

namespace reborn {
// The sampler has one omni note stream. Keep each input's ownership until
// its real key-up, then send just the final key-up to the chord/arp engine.
// Owners 0..15 are host channels, 16 is the on-screen keyboard, 17 is preview.
class InputMonitor {
public:
    enum class State : std::uint8_t { off, sustained, held };
    static_assert(std::atomic<State>::is_always_lock_free);

    struct Preview { std::uint32_t revision; int note; };
    static_assert(std::atomic<std::uint32_t>::is_always_lock_free);

    InputMonitor() { clear(); publishPreview(); }
    Preview previewSnapshot() const {
        const auto value=previewDisplay.load(std::memory_order_acquire);
        return {value>>8,int(value&255)-1};
    }
    // Publish once after all events in a block. A note-on after CC120 in that
    // same block must remain the active preview when the editor sees the reset.
    void publishPreview() {
        previewDisplay.store((revision<<8)|std::uint32_t(preview+1),std::memory_order_release);
    }
    State state(int note) const {
        return note>=0 && note<128 ? display[note].load(std::memory_order_relaxed) : State::off;
    }
    bool pedalDown() const { return pedalDisplay.load(std::memory_order_relaxed); }

    // Only the processor modifies the following state, under the callback lock.
    bool press(int owner,int note) {
        const auto bit=std::uint32_t(1)<<owner;
        auto& mask=owners[note];
        const bool attack=mask==0 || (mask&bit)!=0;
        mask|=bit;
        if(owner==17)preview=note;
        display[note].store(State::held,std::memory_order_relaxed);
        return attack;
    }

    bool release(int owner,int note) {
        const auto bit=std::uint32_t(1)<<owner;
        auto& mask=owners[note];
        if(!(mask&bit))return false;
        mask&=~bit;
        if(owner==17 && preview==note)preview=-1;
        if(mask)return false;
        display[note].store(pedals?State::sustained:State::off,std::memory_order_relaxed);
        return true;
    }

    // The rack models one sustain pedal. Releasing one controller while
    // another is down must not prematurely release the instrument.
    bool setPedal(int owner,bool down) {
        const auto bit=std::uint32_t(1)<<owner;
        const bool before=pedals!=0;
        if(down)pedals|=bit;else pedals&=~bit;
        if(before==(pedals!=0))return false;
        if(!pedals)for(int note=0;note<128;++note)
            if(!owners[note])display[note].store(State::off,std::memory_order_relaxed);
        pedalDisplay.store(pedals!=0,std::memory_order_relaxed);
        return true;
    }

    void clear() {
        owners.fill(0);pedals=0;
        preview=-1;++revision;
        for(auto& note:display)note.store(State::off,std::memory_order_relaxed);
        pedalDisplay.store(false,std::memory_order_relaxed);
    }
private:
    std::array<std::uint32_t,128> owners{};
    std::uint32_t pedals=0,revision=0;
    int preview=-1;
    std::atomic<std::uint32_t> previewDisplay{0};
    std::array<std::atomic<State>,128> display{};
    std::atomic<bool> pedalDisplay{false};
};
}
