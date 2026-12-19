#pragma once
#include "Layers.h"

namespace reborn {
// Global MIDI input remapping for isolated, persistent SFZ control notes.
// No SFZ region or sample is modified; the synth still receives authored keys.
struct KeyswitchMapping {
    std::array<int,128> target{};
    KeyswitchMapping(){for(int n=0;n<128;++n)target[n]=n;}
    static bool valid(int n){return n>=0&&n<128;}
    static bool playable(const Bank& b,int n){
        if(b.switches[n])return false;
        for(const auto& z:b.zones)if(n>=z.lo&&n<=z.hi)return true;
        return false;
    }
    static bool editable(const Layers& rack,int source){
        if(!valid(source))return false;
        bool assigned=false;
        for(const auto& e:rack.part){
            const auto& b=e.bank;
            if((b.keyboardRoles[source]&~keyboardPersistent)||playable(b,source))return false;
            assigned|=(b.keyboardRoles[source]&keyboardPersistent)!=0;
        }
        return assigned&&rack.reserved(source);
    }
    bool assign(const Layers& rack,int source,int dest){
        if(!editable(rack,source)||!valid(dest))return false;
        if(dest!=source){
            for(const auto& e:rack.part){
                const auto& b=e.bank;
                if(b.switches[dest]||b.keyboardRoles[dest]||playable(b,dest))return false;
            }
            for(int n=0;n<128;++n)if(n!=source&&target[n]!=n&&target[n]==dest)return false;
        }
        target[source]=dest;return true;
    }
    int authored(int input)const{
        if(!valid(input))return -1;
        if(target[input]!=input)return -1; // original switch is disabled
        // At most 128 entries, no allocation or region traversal on audio thread.
        for(int n=0;n<128;++n)if(n!=input&&target[n]==input)return n;
        return input;
    }
    bool changed()const{for(int n=0;n<128;++n)if(target[n]!=n)return true;return false;}
};

// Physical note ownership is independent from mapping edits; even a consumed
// learn event retains its release route. -2 means no held physical key.
struct KeyswitchInput {
    std::array<std::array<int,128>,18> held{};
    KeyswitchInput(){clear();}
    void clear(){for(auto& channel:held)channel.fill(-2);}
    void clear(int owner){held[owner].fill(-2);}
    bool busy()const{for(const auto& channel:held)for(int note:channel)if(note>=0)return true;return false;}
    int down(int owner,int physical,int routed){
        auto& note=held[owner][physical];
        if(note==-2)note=routed;
        return note;
    }
    int up(int owner,int physical){
        auto& note=held[owner][physical];const int result=note;note=-2;return result;
    }
};
}
