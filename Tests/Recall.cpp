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
#define UI_EXPECT(condition) do { if (!(condition)) { std::cerr << __FILE__ << ':' << __LINE__ << ": " #condition << '\n'; return false; } } while (false)
struct EditorTest {
    static bool sampleLab(const File& previews);
    static bool performance(const File& previews);
    static bool modulation(const File& previews);
    static bool play(const File& previews);
    static bool libraryBrowser(const File& previews);
    static bool librarySearch(const File& previews);
    static bool libraryHostChanges(const File& examples);
    static bool portablePreset(const File& examples);
    static bool combinedRelink(const File& examples);
    static bool combinedRelinkUI(const File& examples,const File& previews);
    static bool sampleRelink(const File& examples);
    static bool sampleRelinkUI(const File& examples,const File& previews);
    static bool streamedSampleRelink();
    static bool relinkFolder(const File& examples);
    static bool relinkFolderUI(const File& examples,const File& previews);
    static bool relinkRecall(const File& examples);
    static bool relinkUI(const File& examples,const File& previews);
    static bool portableExample(const File& examples,const File& destination);
    static bool keyboardPanel(const File& previews);
    static bool articulationPanel(const File& previews);
    static bool regionSource(const File& examples,const File& previews);
    static bool loopOverview(const File& examples,const File& previews);
    static bool regionBrowser(const File& examples,const File& previews);
    static bool audition(const File& examples,const File& previews);
    static bool audioStatus(const File& previews);
    static bool masterPanel(const File& previews);
    static bool macroPanel(const File& previews);
    static bool screenshot(Editor& editor,const File& dir,const String& name) {
        if (dir == File{}) return true;
        if (dir.createDirectory().failed()) return false;
        const auto image=editor.createComponentSnapshot(editor.getLocalBounds());
        FileOutputStream stream(dir.getChildFile(name+".png"));
        if (!stream.openedOk() || !stream.setPosition(0) || stream.truncate().failed()) return false;
        return PNGImageFormat().writeImageToStream(image,stream);
    }
    static void gesture(Editor& editor,Point<int> start,Point<int> end,int clicks=1) {
        const auto time=juce::Time::getCurrentTime();
        const auto down=start.toFloat()*editor.scale();
        const auto moved=end.toFloat()*editor.scale();
        auto event=[&](Point<float> pt,bool dragging) {
            return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys::leftButtonModifier,
                              1,0,0,0,0,&editor,&editor,time,down,time,clicks,dragging);
        };
        editor.mouseDown(event(down,false));
        if (start!=end) editor.mouseDrag(event(moved,true));
        editor.mouseUp(event(moved,start!=end));
    }
    static bool fx(const File& previews) {
        Plugin proc;
        proc.prepareToPlay(48000,512);
        Editor editor(proc);
        editor.setSize(1866,1252);
        auto mouse=[&](Point<int> a,Point<int> b,int clicks=1){gesture(editor,a,b,clicks);};
        auto click=[&](Point<int> point){gesture(editor,point,point);};
        click({1040,176});
        UI_EXPECT(editor.tab==4 && editor.fxSelected==-1);
        UI_EXPECT(screenshot(editor,previews,"FX-01-Francais"));
        click({1750,177});
        UI_EXPECT(!proc.french && editor.effects[FxCompressor]=="Compressor");
        UI_EXPECT(screenshot(editor,previews,"FX-02-English"));
        click(editor.cardPower(1).getCentre());
        UI_EXPECT(proc.published.fx[FxDelay]);
        click(editor.cardMove(2,1).getCentre());
        UI_EXPECT(editor.fxPage==1 && proc.published.order[3]==FxReverb && proc.published.order[2]==FxEq);
        click(editor.cardMove(0,-1).getCentre());
        UI_EXPECT(editor.fxPage==0 && proc.published.order[3]==FxEq);
        click(editor.pageMove(1).getCentre());
        click(editor.cardName(0).getCentre());
        UI_EXPECT(editor.fxSelected==FxEq);
        click(editor.detailPower().getCentre());
        UI_EXPECT(proc.published.fx[FxEq]);
        const auto graph=editor.spectrumBox();
        const int x=editor.bandX(3), top=graph.getY()+graph.getHeight()/4;
        mouse({x,graph.getCentreY()},{x,top});
        UI_EXPECT(std::abs(editor.val(EqGain3)-6)<=.2 && editor.drag==-1);
        mouse({x,top},{x,top},2);
        UI_EXPECT(editor.val(EqGain3)==0);
        mouse({editor.bandX(1),graph.getCentreY()},{editor.bandX(1),top});
        mouse({editor.bandX(5),graph.getCentreY()},{editor.bandX(5),graph.getCentreY()+30});
        click({1610,176});
        editor.spectrum.update(proc.outputTap,0);
        AudioBuffer<float> audio(2,512);
        MidiBuffer notes;
        int n=0;
        for (int key : {48,55,60,64}) notes.addEvent(MidiMessage::noteOn(1,key,.85f),n++);
        for(int block=0;block<16;++block) {
            proc.processBlock(audio,notes);
            editor.spectrum.update(proc.outputTap,block*11.);
        }
        UI_EXPECT(*std::max_element(editor.spectrum.levels.begin(),editor.spectrum.levels.end())>-65);
        UI_EXPECT(screenshot(editor,previews,"FX-03-Egaliseur"));
        click(editor.chainButton().getCentre());
        click(editor.pageMove(1).getCentre());
        click(editor.pageMove(1).getCentre());
        UI_EXPECT(editor.fxPage==3);
        click(editor.cardName(0).getCentre());
        UI_EXPECT(editor.fxSelected==FxCrusher);
        click(editor.chainButton().getCentre());
        click(editor.outputButton().getCentre());
        click(editor.detailPower().getCentre());
        UI_EXPECT(editor.fxSelected==FxCount && editor.val(LimiterOn)==0);
        return true;
    }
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
static bool midiModulation(){
    auto proc=std::make_unique<Plugin>();
    proc->prepareToPlay(48000,256);
    auto& settings=proc->settings;
    std::fill_n(settings.fx,FxCount,false);
    settings.routes=1;
    settings.route[0]={2,4,100,true};
    proc->publish();
    MidiBuffer midi;
    AudioBuffer<float> audio(2,256);
    auto output=[&]{
        // Let the stereo filter tails settle after changing the route.
        for(int i=0;i<8;++i)proc->processBlock(audio,midi);
        return std::array<float,2>{audio.getMagnitude(0,0,256),audio.getMagnitude(1,0,256)};
    };
    auto centred=[](const auto& p){return p[0]>.001f && std::abs(p[0]-p[1])<.00001f;};
    auto hardRight=[](const auto& p){return p[1]>.001f && p[0]<p[1]*.001f;};
    midi.addEvent(MidiMessage::noteOn(1,60,.8f),0);
    UI_EXPECT(centred(output()));
    midi.addEvent(MidiMessage::controllerEvent(1,1,127),0);
    UI_EXPECT(hardRight(output()));
    settings.route[0].amount=-100;proc->publish();
    const auto left=output();
    UI_EXPECT(left[0]>.001f && left[1]<left[0]*.001f);
    settings.route[0]={3,4,100,true};proc->publish();
    UI_EXPECT(centred(output()));
    midi.addEvent(MidiMessage::channelPressureChange(1,127),0);
    UI_EXPECT(hardRight(output()));
    settings.route[0].active=false;proc->publish();
    UI_EXPECT(centred(output()));
    return true;
}
bool EditorTest::performance(const File& previews){
    Plugin proc;proc.prepareToPlay(48000,128);
    Editor editor(proc);editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    click({825,176});click({820,879});
    UI_EXPECT(editor.tab==3 && proc.published.legato);
    gesture(editor,{598,857},{598,800});
    const float glide=editor.val(Glide);
    UI_EXPECT(glide>30);
    AudioBuffer<float> audio(2,128);MidiBuffer midi;
    auto render=[&]{proc.processBlock(audio,midi);};
    auto down=[&](int n,int velocity){midi.addEvent(MidiMessage::noteOn(1,n,juce::uint8(velocity)),0);render();};
    auto up=[&](int n){midi.addEvent(MidiMessage::noteOff(1,n),0);render();};
    down(60,73);const double first=proc.engine.voice[0].pos;
    down(62,107);
    UI_EXPECT(proc.engine.voice[0].key==62 && proc.engine.voice[0].pos>first && proc.engine.voice[0].slide<0);
    up(62);
    const auto key=proc.performanceKey.load();
    UI_EXPECT(key.note==60 && key.input==73 && key.output==std::lround(127*proc.audioSettings.velocity(73./127)));
    UI_EXPECT(audio.getMagnitude(0,128)>.0001f);
    UI_EXPECT(screenshot(editor,previews,"01-Jeu-Legato"));
    click({1750,177});
    UI_EXPECT(!proc.french && screenshot(editor,previews,"02-Performance-Legato"));
    up(60);UI_EXPECT(proc.performanceKey.load().note<0);
    midi.addEvent(MidiMessage::allSoundOff(1),0);render();

    // Drag continuously from C4 to D4 on the faceplate. The dividing line
    // belongs to a white key, and mouse release still sends the final note-off.
    const auto time=juce::Time::getCurrentTime();
    const Point<float> c(float(editor.keyBox(24).getCentreX()),1174.f);
    const Point<float> d(float(editor.keyBox(26).getCentreX()),1174.f);
    auto eventAt=[&](Point<float> pt,bool dragging){
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),pt,ModifierKeys::leftButtonModifier,
                          1,0,0,0,0,&editor,&editor,time,c,time,1,dragging);
    };
    UI_EXPECT(editor.hit(editor.keyBox(24).getRight()+1,1174)>=0);
    UI_EXPECT(editor.hit(editor.keyBox(25).getCentreX(),1090)==61);
    editor.mouseDown(eventAt(c,false));render();render();
    const double held=proc.engine.voice[0].pos;
    editor.mouseDrag(eventAt(d,true));render();
    UI_EXPECT(proc.performanceKey.load().note==62 && proc.engine.voice[0].pos>held);
    editor.mouseUp(eventAt(d,true));render();
    UI_EXPECT(proc.performanceKey.load().note<0 && !proc.engine.notes[60].down && !proc.engine.notes[62].down);

    MemoryBlock saved;proc.writeState(saved,true);
    click({820,879});editor.set(Glide,0);
    proc.readState(saved.getData(),int(saved.getSize()),true);
    UI_EXPECT(waitLoad(proc) && proc.published.legato && editor.val(Glide)==glide);
    down(65,73);down(60,98);up(60);UI_EXPECT(proc.performanceKey.load().note==65);
    midi.addEvent(MidiMessage::allSoundOff(1),0);render();
    UI_EXPECT(proc.performanceKey.load().note<0 && proc.engine.mostRecentHeld()<0);
    return true;
}
static bool legacyFx() {
    Plugin p;
    XmlElement xml("Reborn");
    xml.setAttribute("bank",names[0]);
    xml.setAttribute("options","0 0 0 32 0 0 0 0 0 2 2 1 0 0 1 1 0 0 36 1 1 1 22 1 0 0 36 1 0 0 36 1");
    MemoryBlock data;
    AudioProcessor::copyXmlToBinary(xml,data);
    p.readState(data.getData(),int(data.getSize()),true);
    if (!waitLoad(p) || p.settings.order[0]!=FxReverb || p.settings.order[1]!=FxSaturator
        || p.settings.order[2]!=FxDelay || !p.settings.fx[FxSaturator]
        || p.settings.fx[FxDelay] || !p.settings.fx[FxReverb]) return false;
    for (int i=3;i<FxCount;++i)
        if (p.settings.order[i]!=i || p.settings.fx[i]) return false;
    return true;
}
static bool stereoSpectrum() {
    SpectrumTap tap;
    SpectrumView view;
    tap.prepare(48000);
    view.update(tap,0);
    std::array<float,128> left{},right{};
    for (int offset=0;offset<SpectrumTap::length;offset+=128) {
        for (int i=0;i<128;++i) {
            left[i]=float(.25*std::sin(fx::twoPi*1500*(offset+i)/48000.));
            right[i]=-left[i];
        }
        tap.push(left.data(),right.data(),128);
    }
    view.update(tap,50);
    const auto peak=std::max_element(view.levels.begin(),view.levels.end());
    const double hz=view.frequency((peak-view.levels.begin()+.5)/view.levels.size());
    if (std::abs(*peak+12.04f)>.5f || hz<1350 || hz>1650) return false;
    left.fill(0);right.fill(0);
    for (int i=0;i<SpectrumTap::length;i+=128) tap.push(left.data(),right.data(),128);
    view.update(tap,100);
    return *std::max_element(view.levels.begin(),view.levels.end())==-72;
}
}
#include "SampleLab.h"
#include "ModulationUI.h"
#include "PlayUI.h"
#include "LibraryRecall.h"
#include "LibraryUI.h"
#include "LibrarySearchUI.h"
#include "LibraryHostChanges.h"
#include "PortablePreset.h"
#include "RelinkRecall.h"
#include "RelinkUI.h"
#include "RelinkFolder.h"
#include "RelinkFolderUI.h"
#include "SampleRelink.h"
#include "SampleRelinkUI.h"
#include "CombinedRelink.h"
#include "CombinedRelinkUI.h"
#include "PortableExample.h"
#include "KeyboardMidi.h"
#include "KeyboardUI.h"
#include "ArticulationUI.h"
#include "MacroRecall.h"
#include "MacroUI.h"
#include "MasterUI.h"
#include "AudioStatusUI.h"
#include "AuditionUI.h"
#include "RegionBrowserUI.h"
#include "RegionSourceUI.h"
#include "LoopOverviewUI.h"
#if JUCE_MAC
int testLibraryAU(const juce::File& bundle);
#endif
#define CHECK(x) do{if(!(x)){std::cerr<<"Check failed at line "<<__LINE__<<"\n";return 1;}}while(false)
int main(int argc,char** argv){
    using namespace reborn;
    ScopedJuceInitialiser_GUI gui;
    if(argc==3 && String(argv[1])=="--multi-articulation-recall"){
        const auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("LibertyMultiArticulation","",false);
        CHECK(dir.createDirectory().wasOk());
        const auto sample=File(String::fromUTF8(argv[2])).getChildFile("Soft.wav");
        CHECK(sample.copyFileTo(dir.getChildFile("Soft.wav")));
        const auto bank=dir.getChildFile("Multi.sfz");
        CHECK(bank.replaceWithText("<master> sw_lokey=12 sw_hikey=16 sw_default=12 "
           "<region> key=60 sw_last=12 sample=Soft.wav "
           "<region> key=60 sw_last=14 sample=Soft.wav "
           "<master> sw_lokey=14 sw_hikey=18 sw_default=18 "
           "<region> key=61 sw_last=14 sample=Soft.wav "
           "<region> key=61 sw_last=18 sample=Soft.wav"));
        {
            auto instance=std::make_unique<Plugin>();auto& p=*instance;
            p.prepareToPlay(48000,512);p.loadSet(Plugin::Paths{bank.getFullPathName()},{});CHECK(waitLoad(p));
            CHECK(p.editAutomation(0,4,{0,14})&&p.addAutomationTarget(0,4,{1,14}));
            CHECK(p.configureAutomationCC(0,24));
            p.setHostAutomationValue(0,4);
            MemoryBlock session,preset;p.getStateInformation(session);p.writeState(preset,true);
            CHECK(p.editAutomation(0,4,{},true));p.setHostAutomationValue(0,0);
            CHECK(p.readState(preset.getData(),int(preset.getSize()),true)&&waitLoad(p));
            CHECK(p.automation.layers[0].targetCount(4)==2&&p.hostAutomationValue(0)==4);
            AudioBuffer<float> audio(2,512);MidiBuffer midi;p.processBlock(audio,midi);
            CHECK(p.engine.domainSelection[0]==15&&p.engine.domainSelection[1]==15&&!p.engine.notes[14].down);
            CHECK(p.editAutomation(0,4,{},true));p.setHostAutomationValue(0,0);
            p.setStateInformation(session.getData(),int(session.getSize()));CHECK(waitLoad(p));
            CHECK(p.automation.layers[0].targetCount(4)==2&&p.automation.layers[0].cc==24);
            const auto map=p.expressionMap(0);const auto mapFile=dir.getChildFile("Combined.libertymap");
            CHECK(Plugin::writeExpressionFile(mapFile,map,0,0,"Combined"));
            ExpressionMap read;CHECK(Plugin::readExpressionFile(mapFile,read)&&read.route.targetCount(4)==2);
            CHECK(p.editAutomation(0,4,{},true)&&p.importExpressionMap(0,p.articulationBankRevision[0],read));
            midi.addEvent(MidiMessage::controllerEvent(1,24,4),64);p.processBlock(audio,midi);
            CHECK(p.engine.domainSelection[0]==15&&p.engine.domainSelection[1]==15&&!p.engine.notes[14].down);
            CHECK(p.removeAutomationTarget(0,4,0)&&p.automation.layers[0].targetCount(4)==1);
            CHECK(p.automation.layers[0].slots[3].domain==1);
            // Old single-target state remains readable. Malformed or repeated
            // rows invalidate only their slot, without poisoning other routes.
            for(int scenario=0;scenario<4;++scenario){
                auto xml=AudioProcessor::getXmlFromBinary(session.getData(),int(session.getSize()));
                CHECK(xml!=nullptr);
                auto* layer=xml->getChildByName("layer");CHECK(layer!=nullptr);
                auto* slot=layer->getChildByName("articulationSlot");CHECK(slot!=nullptr);
                auto* other=layer->createNewChildElement("articulationSlot");
                other->setAttribute("slot",5);other->setAttribute("domain",0);other->setAttribute("note",12);
                if(scenario==0)slot->deleteAllChildElements(); // v0.10.5–7
                if(scenario==1){
                    auto* extra=slot->getChildByName("additional");CHECK(extra!=nullptr);
                    extra->setAttribute("note","14junk");
                }
                if(scenario==2){
                    auto* duplicate=layer->createNewChildElement("articulationSlot");
                    duplicate->setAttribute("slot",4);duplicate->setAttribute("domain",1);duplicate->setAttribute("note",18);
                }
                if(scenario==3){
                    slot->setAttribute("domain","junk");
                    layer->setAttribute("articulationValue","4junk");
                }
                MemoryBlock altered;AudioProcessor::copyXmlToBinary(*xml,altered);
                p.setStateInformation(altered.getData(),int(altered.getSize()));CHECK(waitLoad(p));
                CHECK(p.automation.layers[0].targetCount(4)==(scenario==0?1:0));
                CHECK(p.automation.layers[0].targetCount(5)==1&&p.automation.layers[0].cc==24);
                if(scenario==3)CHECK(p.hostAutomationValue(0)==0);
                p.processBlock(audio,midi);
                if(scenario!=0)CHECK(p.engine.domainSelection[0]==0&&p.engine.domainSelection[1]==0);
            }
        }
        CHECK(dir.deleteRecursively());return 0;
    }
    if(argc==3 && String(argv[1])=="--keyswitch-recall"){
        auto instance=std::make_unique<Plugin>();auto& p=*instance;
        p.prepareToPlay(48000,512);
        const auto example=File(String::fromUTF8(argv[2])).getChildFile("Articulations.sfz");
        Plugin::Paths bankPaths{example.getFullPathName()};
        p.loadSet(bankPaths,{});CHECK(waitLoad(p));
        const int from=key("D2"),to=10;
        CHECK(p.assignSwitch(from,to));p.renameSwitch(0,from,"Brillant");
        CHECK(p.editAutomation(0,3,{0,from})&&p.configureAutomationCC(0,22));
        p.setHostAutomationValue(0,3);
        MemoryBlock session,preset;p.getStateInformation(session);p.writeState(preset,true);
        CHECK(p.assignSwitch(from,from));p.renameSwitch(0,from,{});
        CHECK(p.editAutomation(0,3,{},true)&&p.configureAutomationCC(0,-1));p.setHostAutomationValue(0,0);
        CHECK(p.readState(preset.getData(),int(preset.getSize()),true)&&waitLoad(p));
        CHECK(p.switchMapping.target[from]==to&&p.switchNames[0][from]=="Brillant");
        CHECK(p.automation.layers[0].cc==22&&p.automation.layers[0].slots[2].note==from&&p.hostAutomationValue(0)==3);
        CHECK(p.assignSwitch(from,from));p.renameSwitch(0,from,{});
        p.setStateInformation(session.getData(),int(session.getSize()));CHECK(waitLoad(p));
        CHECK(p.switchMapping.target[from]==to&&p.switchNames[0][from]=="Brillant");
        CHECK(p.automation.layers[0].cc==22&&p.automation.layers[0].slots[2].note==from&&p.hostAutomationValue(0)==3);
        AudioBuffer<float> audio(2,512);MidiBuffer midi;
        p.processBlock(audio,midi);CHECK(p.engine.articulation==from);
        midi.addEvent(MidiMessage::noteOn(1,key("C2"),juce::uint8(100)),0);p.processBlock(audio,midi);
        midi.addEvent(MidiMessage::noteOff(1,key("C2")),0);p.processBlock(audio,midi);
        CHECK(p.engine.articulation==key("C2"));
        midi.addEvent(MidiMessage::controllerEvent(1,22,3),64);p.processBlock(audio,midi);
        CHECK(p.engine.articulation==from&&!p.engine.notes[from].down);
        midi.addEvent(MidiMessage::noteOn(1,to,juce::uint8(100)),0);p.processBlock(audio,midi);
        CHECK(p.engine.articulation==from);
        midi.addEvent(MidiMessage::noteOff(1,to),0);p.processBlock(audio,midi);
        CHECK(!p.engine.notes[from].down);
        const auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("LibertyExpressionMap","",false);
        CHECK(dir.createDirectory().wasOk());
        const auto map=p.expressionMap(0);
        const auto native=dir.getChildFile("Map.libertymap"),csv=dir.getChildFile("Map.csv"),
                   reabank=dir.getChildFile("Map.reabank"),clip=dir.getChildFile("Map.mid"),
                   logic=dir.getChildFile("Map.plist"),cubase=dir.getChildFile("Map.expressionmap");
        CHECK(Plugin::writeExpressionFile(native,map,0,0,"Articulations"));
        CHECK(Plugin::writeExpressionFile(csv,map,0,1,"Articulations"));
        CHECK(Plugin::writeExpressionFile(reabank,map,0,2,"Articulations"));
        CHECK(Plugin::writeExpressionFile(clip,map,0,3,"Articulations"));
        CHECK(Plugin::writeExpressionFile(logic,map,0,4,"Articulations"));
        CHECK(Plugin::writeExpressionFile(cubase,map,0,5,"Articulations"));
        const auto logicXml=XmlDocument::parse(logic.loadFileAsString());
        const auto cubaseXml=XmlDocument::parse(cubase.loadFileAsString());
        CHECK(logicXml&&logicXml->hasTagName("plist")&&logicXml->getChildByName("dict"));
        CHECK(cubaseXml&&cubaseXml->hasTagName("InstrumentMap"));
        int events=0;
        std::function<void(const XmlElement&)> visit=[&](const XmlElement& node){
            if(node.hasTagName("obj")&&node.getStringAttribute("class")=="POutputEvent"){
                int status=-1,cc=-1,value=-1;
                for(auto* field:node.getChildIterator()){
                    const auto key=field->getStringAttribute("name");
                    if(key=="status")status=field->getIntAttribute("value");
                    if(key=="data1")cc=field->getIntAttribute("value");
                    if(key=="data2")value=field->getIntAttribute("value");
                }
                if(status==176&&cc==22&&value==3)++events;else events=-1000;
            }
            for(auto* child:node.getChildIterator())visit(*child);
        };
        visit(*cubaseXml);CHECK(events==1);
        CHECK(logic.loadFileAsString().contains("<key>ValueLow</key><integer>3</integer>"));
        CHECK(csv.loadFileAsString().contains("Brillant")&&reabank.loadFileAsString().contains("o=cc:22,3"));
        ExpressionMap read;
        CHECK(Plugin::readExpressionFile(native,read)&&read.route.slots[2].note==from);
        const auto revision=p.articulationBankRevision[0];
        CHECK(!p.importExpressionMap(0,revision+1,read));
        CHECK(p.editAutomation(0,3,{},true)&&p.configureAutomationCC(0,-1));
        CHECK(p.importExpressionMap(0,revision,read)&&p.hostAutomationValue(0)==0);
        CHECK(p.automation.layers[0].cc==22&&p.automation.layers[0].slots[2].note==from);
        {
            FileInputStream stream(clip);MidiFile smf;
            CHECK(stream.openedOk()&&smf.readFrom(stream)&&smf.getNumTracks()==1&&smf.getTimeFormat()==480);
            bool ccFound=false;
            const auto* track=smf.getTrack(0);
            CHECK(track!=nullptr);
            for(int i=0;i<track->getNumEvents();++i){
                const auto& message=track->getEventPointer(i)->message;
                CHECK(!message.isNoteOnOrOff());
                if(message.isControllerOfType(22)&&message.getControllerValue()==3)ccFound=true;
            }
            CHECK(ccFound);
        }
        CHECK(dir.deleteRecursively());
        return 0;
    }
    if(argc==2 && String(argv[1])=="--preset-identity"){
        Plugin proc;proc.prepareToPlay(48000,512);CHECK(waitLoad(proc));
        const auto dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("RebornPresetIdentity","",false);
        CHECK(dir.createDirectory().wasOk());
        const auto first=dir.getChildFile("Piano Analog.reborn"), second=dir.getChildFile("Variation.reborn");
        CHECK(proc.savePreset(first) && proc.currentPresetFile==first && !proc.presetDirty());
        const auto old=proc.params[Character]->getValue();
        proc.params[Character]->setValueNotifyingHost(old<.5f?.9f:.1f);
        CHECK(proc.presetDirty());
        CHECK(proc.savePreset(first) && !proc.presetDirty());
        proc.params[Character]->setValueNotifyingHost(old);
        CHECK(proc.presetDirty());
        CHECK(proc.savePreset(second) && proc.currentPresetFile==second && !proc.presetDirty());
        CHECK(proc.loadPreset(first) && waitLoad(proc));
        CHECK(proc.currentPresetFile==first && !proc.presetDirty());
        CHECK(!proc.loadPreset(dir.getChildFile("Missing.reborn")) && proc.currentPresetFile==first);
        MemoryBlock session;proc.getStateInformation(session);
        proc.setStateInformation(session.getData(),int(session.getSize()));
        CHECK(waitLoad(proc)&&proc.currentPresetFile==File{});
        CHECK(dir.deleteRecursively());return 0;
    }
#if JUCE_MAC
    if(argc==3 && String(argv[1])=="--library-au")
        return testLibraryAU(File(String::fromUTF8(argv[2])));
#endif
    if(argc==4 && String(argv[1])=="--region-source")
        return EditorTest::regionSource(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==4 && String(argv[1])=="--portable-example")
        return EditorTest::portableExample(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==4 && String(argv[1])=="--relink-folder-ui")
        return EditorTest::relinkFolderUI(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==2 && String(argv[1])=="--streamed-sample-relink")
        return EditorTest::streamedSampleRelink() ? 0 : 1;
    if(argc==4 && String(argv[1])=="--combined-relink-ui")
        return EditorTest::combinedRelinkUI(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==4 && String(argv[1])=="--sample-relink-ui")
        return EditorTest::sampleRelinkUI(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==4 && String(argv[1])=="--relink-ui")
        return EditorTest::relinkUI(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==4 && String(argv[1])=="--loop-overview")
        return EditorTest::loopOverview(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==4 && String(argv[1])=="--region-browser")
        return EditorTest::regionBrowser(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    if(argc==4 && String(argv[1])=="--audition")
        return EditorTest::audition(File(String::fromUTF8(argv[2])),File(String::fromUTF8(argv[3]))) ? 0 : 1;
    CHECK(argc==2 || argc==3);
    if(argc==2 && String(argv[1])=="--macro-recall")
        return macroRecall() ? 0 : 1;
    if(argc==3 && String(argv[1])=="--audio-status")
        return EditorTest::audioStatus(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--master")
        return EditorTest::masterPanel(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--macros")
        return EditorTest::macroPanel(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==2 && String(argv[1])=="--keyboard-midi")
        return keyboardMidi() ? 0 : 1;
    if(argc==3 && String(argv[1])=="--articulations")
        return EditorTest::articulationPanel(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--keyboard")
        return EditorTest::keyboardPanel(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==2 && String(argv[1])=="--library-recall")
        return libraryRecall() ? 0 : 1;
    if(argc==3 && String(argv[1])=="--library")
        return EditorTest::libraryBrowser(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--library-search")
        return EditorTest::librarySearch(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--library-host-changes")
        return EditorTest::libraryHostChanges(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--portable-preset")
        return EditorTest::portablePreset(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--relink-folder")
        return EditorTest::relinkFolder(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--combined-relink")
        return EditorTest::combinedRelink(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--sample-relink")
        return EditorTest::sampleRelink(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--relink-recall")
        return EditorTest::relinkRecall(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--sample-lab")
        return EditorTest::sampleLab(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--performance")
        return EditorTest::performance(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--play")
        return EditorTest::play(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    if(argc==3 && String(argv[1])=="--modulation"){
        CHECK(midiModulation());
        return EditorTest::modulation(File(String::fromUTF8(argv[2]))) ? 0 : 1;
    }
    CHECK(legacyFx());
    CHECK(stereoSpectrum());
    CHECK(EditorTest::fx(argc==3?File(String::fromUTF8(argv[2])):File{}));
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
        std::swap(src->settings.order[1],src->settings.order[9]);
        src->settings.fx[FxCrusher]=true;src->settings.fx[FxReverb]=false;
        src->params[PhaserRate]->setValueNotifyingHost(src->params[PhaserRate]->convertTo0to1(2.5f));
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
    CHECK(p.settings.order[1]==FxCrusher && p.settings.order[9]==FxDelay);
    CHECK(p.settings.fx[FxCrusher] && !p.settings.fx[FxReverb]);
    CHECK(std::abs(p.params[PhaserRate]->convertFrom0to1(p.params[PhaserRate]->getValue())-2.5f)<.001f);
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
    std::cout<<"Preset/session restore, MIDI, native FX controls, stereo spectrum, page renders and missing file recovery OK\n";
}

