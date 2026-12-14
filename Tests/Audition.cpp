#include "../Source/Audition.h"
#include "../Source/MidiTools.h"
#include <iostream>

using namespace reborn;
#define CHECK(test) do { if (!(test)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #test << '\n'; return false; } } while (false)

static Sample sample(string) {
    Sample s;
    s.l.assign(2048,.5f);
    return s;
}

static bool playableKeys() {
    Layers rack;
    Settings settings;
    auto& bank=rack.part[0].bank;
    bank=parse("<region> lokey=60 hikey=69 pitch_keycenter=65 sample=keys",sample);
    auto choose=[&]{return chooseAudition(rack,rack.mix,settings,0);};
    CHECK(choose().note==65 && choose().velocity==102);
    CHECK(!chooseAudition(rack,rack.mix,settings,-1).playable());
    CHECK(!chooseAudition(rack,rack.mix,settings,1).playable());

    // A keyswitch in D would claim the audition across the entire instrument.
    rack.part[3].bank=parse("<region> key=44 sw_last=65 sample=flute",sample);
    CHECK(choose().note==64);
    rack.mix.layer[0].lo=65;
    CHECK(choose().note==66);
    rack.mix.layer[0].hi=65;
    CHECK(!choose().playable());
    rack.mix.layer[0].lo=70;
    rack.mix.layer[0].hi=90;
    CHECK(!choose().playable());
    rack.mix.layer[0]=Layer{};
    bank.zones[0].root=0;
    CHECK(choose().note==60);
    bank.zones[0].root=127;
    CHECK(choose().note==69);
    for(const int key:{0,127}){
        bank.zones[0].lo=bank.zones[0].hi=key;
        CHECK(choose().note==key);
    }
    return true;
}

static bool velocityLayers() {
    Layers rack;
    auto& e=rack.part[0];
    e.bank=parse("<region> key=67 sample=keys",sample);
    rack.prepare(48000);
    MidiTools player;
    Settings settings;
    auto& z=e.bank.zones[0];
    for(int curve:{0,1,2,3}){
        settings.curve=curve;
        for(float sensitivity:{0.f,72.f,100.f}){
            settings.p[Sensitivity]=sensitivity;
            rack.update(settings,false);
            z.lv=1;
            z.hv=127;
            // Learn which layers are reachable by actually feeding all 127
            // input velocities through MIDI Direct and the sampler's curve.
            std::array<bool,128> reachable{};
            for(int raw=1;raw<=127;++raw){
                player.down(rack,67,float(raw)/127);
                const auto played=e.performanceKey();
                CHECK(played.note==67 && played.input==raw && played.output>0);
                reachable[played.output]=true;
                player.up(rack,67);
            }
            for(int target=1;target<=127;++target){
                z.lv=z.hv=target;
                const auto choice=chooseAudition(rack,rack.mix,settings,0);
                CHECK(choice.playable()==reachable[target]);
                if(!choice.playable())continue;
                CHECK(choice.note==67 && choice.velocity>=1 && choice.velocity<=127);
                player.down(rack,choice.note,float(choice.velocity)/127);
                const auto played=e.performanceKey();
                CHECK(played.note==67 && played.output==target && played.input==choice.velocity);
                player.up(rack,choice.note);
            }
        }
    }
    return true;
}

static bool mappedArticulations() {
    Layers rack;
    auto& e=rack.part[0];
    e.bank=parse("<group> key=74 lovel=1 hivel=62 "
                 "<region> seq_length=2 seq_position=1 sample=first "
                 "<region> seq_length=2 seq_position=2 sample=second "
                 "<region> trigger=release_key sample=keyoff",sample);
    rack.prepare(44100);
    Settings settings;
    rack.update(settings,false);
    MidiTools player;
    const auto release=chooseAudition(rack,rack.mix,settings,2);
    CHECK(release.playable());
    for(int take=0;take<2;++take){
        player.down(rack,release.note,float(release.velocity)/127);
        const auto played=e.performanceKey();
        CHECK(e.region==take && played.note==74 && (played.output==31 || played.output==32));
        player.up(rack,release.note);
        CHECK(e.region==2);
    }
    return true;
}

int main() {
    if(!playableKeys() || !velocityLayers() || !mappedArticulations())return 1;
    std::cout<<"Audition pitch, layer splits, keyswitches, velocity curves, round robin and key-up verified\n";
}
