#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <thread>
#include <vector>

namespace reborn {
// Three fixed slots per read head. Only the worker calls the decoder. A slot's
// payload may be touched only by the thread holding its atomic flag.
class StreamCache {
public:
    static constexpr int page=8192;
    static constexpr int auditionLane=128; // Following the two groups of 64 synthesis heads.
    using Decode=std::function<bool(int,int,float*,float*)>;
    std::atomic<unsigned> misses{0},errors{0};
private:
    using Id=std::uint64_t;
    struct Slot {
        std::atomic<Id> wanted{0},done{0};
        std::atomic_flag busy=ATOMIC_FLAG_INIT;
        bool good=false;
        float l[page+1],r[page+1];
    };
    std::vector<Slot> slots{(auditionLane+1)*3};
    std::atomic<bool> stop{false};
    Decode decode;
    std::thread worker;
    Slot& request(int lane,int file,int block){
        Slot& slot=slots[lane*3+block%3];
        const Id id=(Id(file+1)<<32)|unsigned(block);
        if(slot.wanted.load(std::memory_order_relaxed)!=id)slot.wanted.store(id);
        return slot;
    }
    void run(){
        while(!stop.load()){
            bool work=false;
            for(auto& slot:slots){
                if(stop.load())return;
                auto id=slot.wanted.load();
                if(!id||slot.done.load()==id||slot.busy.test_and_set(std::memory_order_acquire))continue;
                work=true;
                try{slot.good=decode(int(id>>32)-1,int(id&0xffffffffu)*page,slot.l,slot.r);}
                catch(...){slot.good=false;}
                if(!slot.good)++errors;
                slot.done.store(id);
                slot.busy.clear(std::memory_order_release);
            }
            if(!work)std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
public:
    explicit StreamCache(Decode fn):decode(std::move(fn)),worker([this]{run();}){}
    ~StreamCache(){stop=true;worker.join();}
    void prime(int lane,int file,int frame,int size){
        if(frame>=page&&frame<size-page)request(lane,file,frame/page);
    }
    void ahead(int lane,int file,int frame,int size,int direction){
        int next=frame/page+direction;
        if(next>0&&next*page<size-page)request(lane,file,next);
    }
    bool get(int lane,int file,int frame,double f,bool offline,double& left,double& right,bool probe=false){
        auto& slot=request(lane,file,frame/page);
        const auto id=slot.wanted.load();
        do {
            if(slot.done.load()==id&&!slot.busy.test_and_set(std::memory_order_acquire)){
                const bool valid=slot.good&&slot.done.load()==id;
                if(valid){
                    int j=frame%page;
                    left=slot.l[j]+(slot.l[j+1]-slot.l[j])*f;
                    right=slot.r[j]+(slot.r[j+1]-slot.r[j])*f;
                }
                slot.busy.clear(std::memory_order_release);
                return valid;
            }
            if(!offline){if(!probe)++misses;return false;}
            std::this_thread::sleep_for(std::chrono::microseconds(100));
        }while(!stop.load());
        return false;
    }
};
}
