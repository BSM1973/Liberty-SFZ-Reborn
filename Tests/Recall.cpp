#include "../Source/Plugin.cpp"
#include <iostream>

namespace reborn {
struct EditorTest {
    static bool run(Plugin& proc){
        Editor editor(proc);
        for(bool fr:{true,false}){
            proc.french=fr;
            editor.words();
            for(int page=0;page<6;page++){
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
        src->writeState(preset,true);src->getStateInformation(session);
    }
    auto dest=std::make_unique<Plugin>();
    auto& p=*dest;p.prepareToPlay(48000,512);
    p.readState(preset.getData(),int(preset.getSize()),true);
    CHECK(waitLoad(p)&&p.paths==paths&&p.french&&p.mix.morph&&p.settings.loop);
    CHECK(p.mix.layer[1].lo==40&&p.mix.layer[2].db==-4.5f&&p.mix.layer[3].cents==7);
    CHECK(std::abs(p.xy[0]->getValue()-.3f)<.001f);
    AudioBuffer<float> out(2,512);MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1,60,.75f),0);
    p.processBlock(out,midi);
    CHECK(out.getMagnitude(0,512)>.0001f);
    for(auto& part:p.rack.part)CHECK(part.voice[0].key==60);
    p.setStateInformation(session.getData(),int(session.getSize()));
    CHECK(waitLoad(p)&&p.paths==paths&&!p.french);
    CHECK(EditorTest::run(p));
    auto invalid=paths;invalid[0]=names[1];invalid[3]=examples.getChildFile("Missing.sfz").getFullPathName();
    p.loadSet(invalid,std::make_shared<Plugin::Recall>());
    CHECK(!waitLoad(p)&&p.paths==paths&&p.mix.morph&&p.requested==paths);
    std::cout<<"Preset/session restore, MIDI, 12 page renders and missing file recovery OK\n";
}
