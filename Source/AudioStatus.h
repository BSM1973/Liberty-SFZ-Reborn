#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>

namespace reborn {
class AudioStatus {
    using Millis=std::int64_t;
    static_assert(std::atomic<Millis>::is_always_lock_free);
    static_assert(std::atomic<double>::is_always_lock_free);

    static Millis nowMs(){
        return std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now().time_since_epoch()).count();
    }

    struct Pulse {
        int remaining=0; // Audio thread only.
        std::atomic<Millis> deadline{0};

        void clear(){remaining=0;deadline.store(0,std::memory_order_relaxed);}

        void advance(int frames,int lastFrame,int hold,double rate,Millis now){
            if(lastFrame<0 && remaining==0)return;
            if(lastFrame>=0)
                remaining=std::max(0,hold-std::max(0,frames-1-lastFrame));
            else
                remaining=std::max(0,remaining-frames);
            if(remaining==0){clear();return;}
            auto due=now+Millis(std::ceil(remaining*1000./rate));
            // An empty/slow callback must never extend the previous pulse.
            if(lastFrame<0)due=std::min(due,deadline.load(std::memory_order_relaxed));
            if(due<=now){clear();return;}
            deadline.store(due,std::memory_order_relaxed);
        }

        bool active(Millis now)const{
            return deadline.load(std::memory_order_relaxed)>now;
        }
    };
    Pulse midi,audio;
    int holdFrames=0;
    std::atomic<double> sampleRate{0};
    std::atomic<int> blockFrames{0};
public:
    struct Snapshot {
        bool prepared=false,midiActive=false,audioActive=false;
        double sampleRate=0;
        int blockFrames=0;
    };

    // Host lifecycle and processing are serialized by the host. The UI only reads.
    void prepare(double rate){
        midi.clear();audio.clear();
        blockFrames.store(0,std::memory_order_relaxed);
        if(!std::isfinite(rate)||rate<=0)rate=0;
        holdFrames=std::max(1,int(std::lround(.160*rate)));
        sampleRate.store(rate,std::memory_order_release);
    }
    void reset(){prepare(0);}

    // Offsets are relative to the current callback; -1 means no activity.
    void finishBlock(int frames,int lastMidiFrame,int lastAudioFrame){
        const double rate=sampleRate.load(std::memory_order_relaxed);
        if(rate<=0)return;
        blockFrames.store(frames,std::memory_order_relaxed);
        if(lastMidiFrame<0 && lastAudioFrame<0 && !midi.remaining && !audio.remaining)return;
        const auto now=nowMs();
        midi.advance(frames,lastMidiFrame,holdFrames,rate,now);
        audio.advance(frames,lastAudioFrame,holdFrames,rate,now);
    }

    Snapshot read()const{
        const double rate=sampleRate.load(std::memory_order_acquire);
        if(rate<=0)return {};
        const auto now=nowMs();
        return {true,midi.active(now),audio.active(now),rate,blockFrames.load(std::memory_order_relaxed)};
    }
};
}
