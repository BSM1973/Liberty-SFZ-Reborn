#include "Preprocess.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Engine.h"
#include "DiskFiles.h"
using namespace juce;
namespace reborn {
const StringArray names{"Aurora Felt","Glass Atlas","Nocturne Air","Signal Bloom","Sub Meridian"};
const StringArray cats{"FELT PIANO","GRANULAR TEXTURE","ATMOSPHERIC PAD","HYBRID TEXTURE","ANALOG BASS","SFZ"};
class Plugin final: public AudioProcessor {
public:
 Engine engine;
 MidiKeyboardState keys;
 StringArray library=names,favs;
 int selected=0;
 String status="READY";
 std::atomic<int> currentSwitch{-1},zone{0},generation{0};
 std::atomic<float> position{0},pitch{0},wheel{0};
 RangedAudioParameter* params[Count]{};
 Settings settings;
 CriticalSection ui;
 SpinLock control;
 Settings published;
 ThreadPool worker{1};
 Plugin():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)){
    for(int i=0;i<Count;i++){
        auto s=specs[i];NormalisableRange<float> scale(s.min,s.max,i==Rate?.01f:1.f);
        if(i==Cutoff||i==Rate||i==Attack||i==Release||i==Decay)scale.setSkewForCentre(i==Cutoff?1500.f:i==Rate?2.f:450.f);
        addParameter(params[i]=new AudioParameterFloat(ParameterID("param"+String(i),1),s.name,scale,s.def));
    }
    engine.bank=demo(0);
 }
 ~Plugin() override {++generation;worker.removeAllJobs(true,-1);}
 String label(int i)const{return i<5?names[i]:File(library[i]).getFileNameWithoutExtension();}
 void publish(){SpinLock::ScopedLockType guard(control);published=settings;}
 void load(String path){
    int ticket=++generation;status="LOADING";
    worker.addJob([this,path,ticket](){
        try{
            if(ticket!=generation)return;
            int id=names.indexOf(path);
            Bank next;
            if(id>=0)next=demo(id);
            else{
                File sfz(path);
                if(!sfz.existsAsFile()||sfz.getSize()>16000000)throw std::runtime_error("Missing or oversized SFZ");
                auto disk=std::make_shared<DiskFiles>();
                int64 total=0;
                next=parse(SfzSource::load(fs::u8path(path.toStdString())),[&](string file){
                    File f=sfz.getParentDirectory().getChildFile(String::fromUTF8(file.c_str()));
                    std::unique_ptr<AudioFormatReader> reader(disk->formats.createReaderFor(f));
                    if(!reader||reader->lengthInSamples<2||reader->lengthInSamples>120000000||reader->sampleRate<1000||reader->sampleRate>768000)
                        throw std::runtime_error("Cannot read "+file);
                    int n=int(reader->lengthInSamples);
                    int ch=reader->numChannels>1?2:1;
                    const bool stream=n>131072;
                    constexpr int page=StreamCache::page;
                    total+=int64(stream?2*page+1:n)*ch;
                    if(total>256000000||ticket!=generation)throw std::runtime_error("Bank too large or cancelled");
                    Sample s;s.rate=reader->sampleRate;
                    auto part=[&](int start,int count,auto& l,auto& r){
                        AudioBuffer<float> data(ch,count);
                        if(!reader->read(&data,0,count,start,true,true))throw std::runtime_error("Decode failed");
                        l.assign(data.getReadPointer(0),data.getReadPointer(0)+count);
                        if(ch==2)r.assign(data.getReadPointer(1),data.getReadPointer(1)+count);
                    };
                    part(0,stream?page+1:n,s.l,s.r);
                    if(stream){
                        part(n-page,page,s.tailL,s.tailR);
                        s.frames=n;s.file=int(disk->files.size());disk->files.push_back(f);
                    }
                    return s;
                });
                if(!disk->files.empty())next.stream=std::make_shared<StreamCache>(
                    [disk](int id,int at,float* l,float* r){return disk->read(id,at,l,r);});
            }
            ScopedLock guard(ui);if(ticket!=generation)return;
            {ScopedLock audio(getCallbackLock());std::swap(engine.bank,next);engine.reset();currentSwitch=engine.articulation;zone=0;position=0;}
            library.addIfNotAlreadyThere(path);selected=library.indexOf(path);status="READY";
        }catch(const std::exception& e){ScopedLock guard(ui);if(ticket==generation)status=String::fromUTF8(e.what());}
    });
 }
 const String getName()const override{return "Liberty SFZ Reborn";}
 bool acceptsMidi()const override{return true;}
 bool producesMidi()const override{return false;}
 double getTailLengthSeconds()const override{return 15;}
 int getNumPrograms()override{return 1;}
 int getCurrentProgram()override{return 0;}
 void setCurrentProgram(int)override{}
 const String getProgramName(int)override{return {};}
 void changeProgramName(int,const String&)override{}
 bool isBusesLayoutSupported(const BusesLayout& b)const override{return b.getMainOutputChannelSet()==AudioChannelSet::stereo();}
 void prepareToPlay(double fs,int)override{engine.prepare(fs);}
 void releaseResources()override{engine.reset();}
 void processBlock(AudioBuffer<float>& out,MidiBuffer& midi)override{
    ScopedNoDenormals no;
    {SpinLock::ScopedTryLockType guard(control);if(guard.isLocked())engine.cfg=published;}
    for(int i=0;i<Count;i++)engine.cfg.p[i]=params[i]->convertFrom0to1(params[i]->getValue());
    engine.offline=isNonRealtime();
    engine.bend=pitch;engine.mod=wheel;
    int pos=0,n=out.getNumSamples();
    keys.processNextMidiBuffer(midi,0,n,true);
    auto render=[&](int stop){
        stop=jlimit(pos,n,stop);
        if(stop>pos)engine.render(out.getWritePointer(0,pos),out.getWritePointer(1,pos),stop-pos);
        pos=stop;
    };
    for(auto ev:midi){
        render(ev.samplePosition);auto m=ev.getMessage();
        if(m.isNoteOn())engine.on(m.getNoteNumber(),m.getFloatVelocity());
        else if(m.isNoteOff())engine.off(m.getNoteNumber());
        else if(m.isAllNotesOff()||m.isAllSoundOff())engine.reset();
        else if(m.isPitchWheel()){engine.bend=(m.getPitchWheelValue()-8192)/8192.;pitch=float(engine.bend);}
        else if(m.isControllerOfType(1)){engine.mod=m.getControllerValue()/127.;wheel=float(engine.mod);}
        else if(m.isControllerOfType(64))engine.pedal(m.getControllerValue()>=64);
        else if(m.isChannelPressure())engine.pressure=m.getChannelPressureValue()/127.;
        else if(m.isAftertouch())engine.pressure=m.getAfterTouchValue()/127.;
    }
    render(n);currentSwitch=engine.articulation;zone=engine.region;position=float(engine.cursor);midi.clear();
 }
 void getStateInformation(MemoryBlock& dest)override{
    ScopedLock guard(ui);XmlElement x("Reborn");
    x.setAttribute("bank",library[selected]);
    for(auto path:library)if(!names.contains(path))x.createNewChildElement("file")->setAttribute("path",path);
    for(auto path:favs)x.createNewChildElement("fav")->setAttribute("path",path);
    for(int i=0;i<Count;i++)x.setAttribute("p"+String(i),double(params[i]->getValue()));
    auto& s=settings;
    std::ostringstream o;
    o<<s.filter<<' '<<s.shape<<' '<<s.curve<<' '<<s.voices<<' '<<s.mode<<' '<<s.legato<<' '<<s.loop<<' '<<s.reverse<<' '<<s.mute<<' '<<s.routes;
    for(int i=0;i<3;i++)o<<' '<<s.order[i]<<' '<<s.fx[i];
    for(auto r:s.route)o<<' '<<r.src<<' '<<r.dst<<' '<<r.amount<<' '<<r.active;
    x.setAttribute("options",String(o.str()));copyXmlToBinary(x,dest);
 }
 void setStateInformation(const void* data,int bytes)override{
    auto x=getXmlFromBinary(data,bytes);if(!x||!x->hasTagName("Reborn"))return;
    ScopedLock guard(ui);
    Settings s;std::istringstream in(x->getStringAttribute("options").toStdString());
    in>>s.filter>>s.shape>>s.curve>>s.voices>>s.mode>>s.legato>>s.loop>>s.reverse>>s.mute>>s.routes;
    for(int i=0;i<3;i++){in>>s.order[i]>>s.fx[i];if(!isPositiveAndBelow(s.order[i],3))return;}
    for(auto& r:s.route){
        in>>r.src>>r.dst>>r.amount>>r.active;
        if(!isPositiveAndBelow(r.src,4)||!isPositiveAndBelow(r.dst,5)||r.amount < -100||r.amount>100)return;
    }
    if(!in||!isPositiveAndBelow(s.routes,5)||s.voices<1||s.voices>64||!isPositiveAndBelow(s.filter,4)||!isPositiveAndBelow(s.curve,4)||!isPositiveAndBelow(s.shape,4)||!isPositiveAndBelow(s.mode,3))return;
    settings=s;publish();
    for(int i=0;i<Count;i++)params[i]->setValueNotifyingHost(float(jlimit(0.,1.,x->getDoubleAttribute("p"+String(i),params[i]->getDefaultValue()))));
    favs.clear();
    for(auto* c:x->getChildIterator()){
        auto path=c->getStringAttribute("path");
        if(c->hasTagName("fav"))favs.addIfNotAlreadyThere(path);
        if(c->hasTagName("file")&&File::isAbsolutePath(path))library.addIfNotAlreadyThere(path);
    }
    auto path=x->getStringAttribute("bank");if(library.contains(path))load(path);
 }
 bool hasEditor()const override{return true;}
 AudioProcessorEditor* createEditor()override;
};
#include "Editor.h"
AudioProcessorEditor* Plugin::createEditor(){return new Editor(*this);}
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new reborn::Plugin();}
