#include "../Source/Plugin.cpp"
#include <iostream>

namespace reborn {
struct TestClock final:juce::AudioPlayHead {
    double ppq=0;
    bool running=true;
    juce::Optional<PositionInfo> getPosition()const override{
        PositionInfo info;info.setBpm(150.);info.setPpqPosition(ppq);info.setIsPlaying(running);return info;
    }
};
struct EditorTest {
    static bool run(Plugin& proc){
        Editor editor(proc);
        for(bool fr:{true,false}){
            proc.french=fr;
            editor.words();
            for(int page=0;page<7;page++){
                editor.tab=page;
                auto image=editor.createComponentSnapshot(editor.getLocalBounds());
                if(!image.isValid()||image.getPixelAt(20,20).getAlpha()==0)return false;
            }
        }
        return true;
    }
};
static bool waitLoad(Plugin& p){
    for(int i=0;i<1000;i++){
        {ScopedLock guard(p.ui);if(p.status!="LOADING")return p.status=="READY";}
        Thread::sleep(10);
    }
    return false;
}
}
#define CHECK(x) do{if(!(x)){std::cerr<<"Check failed at line "<<__LINE__<<"\n";return 1;}}while(false)
int main(int argc,char** argv){
    using namespace reborn;
    ScopedJuceInitialiser_GUI gui;
    CHECK(argc==2);
    File examples(String::fromUTF8(argv[1]));
    MemoryBlock preset,session;
    Plugin::Paths paths{names[0],examples.getChildFile("GlassKeys.sfz").getFullPathName(),
        examples.getChildFile("Alternance.sfz").getFullPathName(),examples.getChildFile("Articulations.sfz").getFullPathName()};
    {
        auto src=std::make_unique<Plugin>();
        src->prepareToPlay(48000,512);
        src->loadSet(paths,{});
        CHECK(waitLoad(*src));
        src->mix.layer[1].lo=40;src->mix.layer[2].db=-4.5f;src->mix.layer[3].cents=7;
        src->mix.morph=true;src->xy[0]->setValueNotifyingHost(.3f);
        src->settings.loop=true;src->french=false;
        src->pattern.length=32;src->pattern.steps[31]={false,-7,65};
        src->params[GranularOn]->setValueNotifyingHost(1);
        src->params[Stretch]->setValueNotifyingHost(src->params[Stretch]->convertTo0to1(175.f));
        src->params[GrainPitch]->setValueNotifyingHost(src->params[GrainPitch]->convertTo0to1(7.f));
        src->writeState(preset,true);src->getStateInformation(session);
    }
    auto dest=std::make_unique<Plugin>();
    auto& p=*dest;p.prepareToPlay(48000,512);
    p.readState(preset.getData(),int(preset.getSize()),true);
    CHECK(waitLoad(p)&&p.paths==paths&&p.french&&p.mix.morph&&p.settings.loop);
    CHECK(p.pattern.length==32&&!p.pattern.steps[31].active&&p.pattern.steps[31].pitch==-7&&p.pattern.steps[31].velocity==65);
    CHECK(p.mix.layer[1].lo==40&&p.mix.layer[2].db==-4.5f&&p.mix.layer[3].cents==7);
    CHECK(std::abs(p.xy[0]->getValue()-.3f)<.001f);
    AudioBuffer<float> out(2,512);MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1,60,.75f),0);
    p.processBlock(out,midi);
    CHECK(p.grainCount.load()==2&&p.engine.voice[0].granular);
    CHECK(p.audioSettings.p[Stretch]==175&&p.audioSettings.p[GrainPitch]==7);
    CHECK(out.getMagnitude(0,512)>.0001f);
    for(auto& part:p.rack.part)CHECK(part.voice[0].key==60);
    p.setStateInformation(session.getData(),int(session.getSize()));
    CHECK(waitLoad(p)&&p.paths==paths&&!p.french);
    CHECK(EditorTest::run(p));
    p.params[GranularOn]->setValueNotifyingHost(0);
    CHECK(EditorTest::run(p));
    TestClock clock;
    p.setPlayHead(&clock);
    p.pattern.mode=1;p.pattern.chord=1;p.pattern.gate=50;p.publish();
    midi.clear();midi.addEvent(MidiMessage::noteOn(1,60,.75f),0);
    for(int i=0;i<10;i++){
        clock.ppq=(i*512.)/19200.;
        p.processBlock(out,midi);
        if(!i)CHECK(p.hostTempo==1500&&p.playingStep==0&&p.engine.notes[60].down);
        if(i==5)CHECK(!p.engine.notes[60].down);
    }
    CHECK(p.playingStep==1&&p.engine.notes[64].down);
    clock.running=false;p.processBlock(out,midi);
    CHECK(p.playingStep==-1&&!p.engine.notes[64].down);
    p.setPlayHead(nullptr);
    auto invalid=paths;invalid[0]=names[1];invalid[3]=examples.getChildFile("Missing.sfz").getFullPathName();
    p.loadSet(invalid,std::make_shared<Plugin::Recall>());
    CHECK(!waitLoad(p)&&p.paths==paths&&p.mix.morph&&p.requested==paths);
    std::cout<<"Preset/session restore, MIDI, 28 page renders and missing file recovery OK\n";
}
