#include "Preprocess.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#include "Layers.h"
#include "MidiTools.h"
#include "DiskFiles.h"
#include "OutputSpectrum.h"
#include "WaveformPreview.h"
using namespace juce;
namespace reborn {
const StringArray names{"Aurora Felt","Glass Atlas","Nocturne Air","Signal Bloom","Sub Meridian"};
const StringArray cats{"FELT PIANO","GRANULAR TEXTURE","ATMOSPHERIC PAD","HYBRID TEXTURE","ANALOG BASS","SFZ"};
class Plugin final: public AudioProcessor {
public:
 Layers rack;
 SpectrumTap outputTap;
 std::atomic<double> playSampleRate{44100};
 Pattern pattern,publishedPattern;
 MidiTools player;
 std::atomic<int> playingStep{-1},hostTempo{0};
 std::atomic<bool> panic{false};
 Engine& engine=rack.part[0];
 Settings audioSettings;
 Mix mix,publishedMix;
 bool french=true;
 using Paths=std::array<String,4>;
 Paths paths{names[0]},requested=paths;
 RangedAudioParameter* xy[2]{};
 struct Recall {
    Pattern pattern;
    Mix mix;
    Settings settings;
    float values[Count]{};
    bool french=true;
    float xy[2]{.5f,.5f};
 };
 MidiKeyboardState keys;
 StringArray library=names,favs;
 int selected=0;
 std::uint64_t waveformRevision=0;
 String status="READY";
 std::atomic<int> currentSwitch{-1},zone{0},generation{0};
 static_assert(sizeof(KeyVelocity)==4 && std::atomic<KeyVelocity>::is_always_lock_free);
 std::atomic<KeyVelocity> performanceKey{KeyVelocity{}};
 struct Marker {
    std::atomic<float> pos{0},power{0},pan{0};
 };
 Marker grainMarkers[16];
 std::atomic<int> grainCount{0};
 void publishPlayhead(){
    performanceKey.store(engine.performanceKey(),std::memory_order_relaxed);
    const auto& region=engine.bank.zones[engine.region];
    const auto range=region.sourceRange(engine.bank.samples[region.sample].size());
    position=range.proportion(engine.cursorFrame);
    int n=0;
    for(const auto& v:engine.voice){
        if(!v.granular||v.key<0||v.region!=engine.region)continue;
        for(const auto& g:v.grains.head){
            auto& marker=grainMarkers[n++];
            marker.pos.store(range.proportion(g.pos),std::memory_order_relaxed);
            marker.pan.store(float(g.pan),std::memory_order_relaxed);
            marker.power.store(float(g.weight*v.env),std::memory_order_relaxed);
        }
        if(n==16)break;
    }
    grainCount.store(n,std::memory_order_release);
 }
 std::atomic<float> position{0},pitch{0},wheel{0};
 RangedAudioParameter* params[Count]{};
 Settings settings;
 CriticalSection ui;
 SpinLock control;
 Settings published;
 ThreadPool worker{1};
 Plugin():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)){
    auto addDial=[this](int i){
        auto s=specs[i];float step=1.f;
        if(i==Rate||i==ChorusRate||i==PhaserRate||i==FlangerRate||
           (i>=EqGain0&&i<=EqGain7)||i==CompThreshold||i==CompRatio)step=.01f;
        if(i==CompAttack)step=.1f;
        NormalisableRange<float> scale(s.min,s.max,step);
        if (i >= EqGain0 && i <= EqGain7) {
            // Anchor the hundredth-dB grid at 0. A fused lo + interval * steps
            // can otherwise turn a flat EQ band into a small negative gain.
            using Remap = NormalisableRange<float>::ValueRemapFunction;
            scale = NormalisableRange<float>(s.min, s.max, Remap{}, Remap{},
                [](float low, float high, float db) {
                    if (!std::isfinite(db)) return 0.f;
                    const long cents = std::lround(100.0 * jlimit(low, high, db));
                    return static_cast<float>(cents) / 100.f;
                });
            scale.interval = step;
        }
        if(i==Cutoff||i==Rate||i==Attack||i==Release||i==Decay)scale.setSkewForCentre(i==Cutoff?1500.f:i==Rate?2.f:450.f);
        addParameter(params[i]=new AudioParameterFloat(ParameterID("param"+String(i),1),s.name,scale,s.def));
    };
    for(int i=0;i<GranularOn;i++)addDial(i);
    for(int i=0;i<2;i++)addParameter(xy[i]=new AudioParameterFloat(
        ParameterID(i?"morphY":"morphX",1),i?"Morph Y":"Morph X",0.f,1.f,.5f));
    for(int i=GranularOn;i<Count;i++)addDial(i);
    engine.bank=demo(0);
 }
 ~Plugin() override {++generation;worker.removeAllJobs(true,-1);}
 String label(int i)const{return i<5?names[i]:File(library[i]).getFileNameWithoutExtension();}
 void publish(){SpinLock::ScopedLockType guard(control);published=settings;publishedMix=mix;publishedPattern=pattern;}
 Bank readBank(String path,int ticket){
            if(path.isEmpty())return {};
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
                        s.streamPath=f.getFullPathName().toStdString();
                        s.frames=n;s.file=int(disk->files.size());disk->files.push_back(f);
                    }
                    return s;
                });
                if(!disk->files.empty())next.stream=std::make_shared<StreamCache>(
                    [disk](int id,int at,float* l,float* r){return disk->read(id,at,l,r);});
            }
            return next;
 }
 void load(String path,int index=0){
    auto wanted=requested;wanted[index]=path;loadSet(wanted,{});
 }
 void loadSet(Paths wanted,std::shared_ptr<Recall> recall){
    requested=wanted;
    const auto previous=paths;
    int ticket=++generation;status="LOADING";
    worker.addJob([this,wanted,previous,ticket,recall](){
        try{
            std::array<Bank,4> next;
            for(int i=0;i<4;i++){
                if(ticket!=generation)return;
                if(previous[i]!=wanted[i])next[i]=readBank(wanted[i],ticket);
            }
            ScopedLock guard(ui);if(ticket!=generation)return;
            for(auto& path:wanted)if(path.isNotEmpty())library.addIfNotAlreadyThere(path);
            paths=wanted;selected=library.indexOf(paths[0]);
            {
                ScopedLock audio(getCallbackLock());
                if(previous[0]!=wanted[0])++waveformRevision;
                for(int i=0;i<4;i++){
                    if(previous[i]!=wanted[i])std::swap(rack.part[i].bank,next[i]);
                    if(recall||previous[i]!=wanted[i])rack.part[i].reset();
                }
                currentSwitch=engine.articulation;zone=0;position=0;grainCount=0;
                performanceKey.store(engine.performanceKey(),std::memory_order_relaxed);
                if(recall){player.clear();apply(*recall);}
            }
            status="READY";
        }catch(const std::exception& e){
            ScopedLock guard(ui);
            if(ticket==generation){requested=paths;status=String::fromUTF8(e.what());}
        }
    });
 }
 void apply(const Recall& state){
    settings=state.settings;pattern=state.pattern;mix=state.mix;french=state.french;publish();
    for(int i=0;i<Count;i++)params[i]->setValueNotifyingHost(state.values[i]);
    for(int i=0;i<2;i++)xy[i]->setValueNotifyingHost(state.xy[i]);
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
 void prepareToPlay(double fs,int)override{
    player=MidiTools{};rack.prepare(fs);outputTap.prepare(fs);
    playSampleRate.store(fs,std::memory_order_relaxed);
    performanceKey.store(KeyVelocity{});
 }
 void releaseResources()override{rack.reset();player.clear();performanceKey.store(KeyVelocity{});}
 void processBlock(AudioBuffer<float>& out,MidiBuffer& midi)override{
    ScopedNoDenormals no;
    {SpinLock::ScopedTryLockType guard(control);if(guard.isLocked()){audioSettings=published;rack.mix=publishedMix;player.cfg=publishedPattern;}}
    for(int i=0;i<Count;i++)audioSettings.p[i]=params[i]->convertFrom0to1(params[i]->getValue());
    rack.mix.x=xy[0]->getValue();rack.mix.y=xy[1]->getValue();
    rack.update(audioSettings,isNonRealtime());
    for(auto& e:rack.part){e.bend=pitch;e.mod=wheel;}
    double bpm=0,ppq=std::numeric_limits<double>::quiet_NaN();
    bool transport=false;
    if(auto* host=getPlayHead())if(auto positionInfo=host->getPosition()){
        if(auto tempo=positionInfo->getBpm())bpm=*tempo;
        if(auto offset=positionInfo->getPpqPosition())ppq=*offset;
        transport=positionInfo->getIsPlaying();
    }
    hostTempo.store(std::isfinite(bpm)&&bpm>0?roundToInt(jmin(999.,bpm)*10.):0);
    if(panic.exchange(false)){player.clear();rack.reset();}
    player.begin(rack,engine.sr,bpm,transport,ppq);
    int pos=0,n=out.getNumSamples();
    keys.processNextMidiBuffer(midi,0,n,true);
    auto render=[&](int stop){
        stop=jlimit(pos,n,stop);
        player.advance(rack,stop-pos,[&](int size){
            rack.render(out.getWritePointer(0,pos),out.getWritePointer(1,pos),size);
            pos+=size;
        });
    };
    for(auto ev:midi){
        render(ev.samplePosition);auto m=ev.getMessage();
        if(m.isNoteOn())player.down(rack,m.getNoteNumber(),m.getFloatVelocity());
        else if(m.isNoteOff())player.up(rack,m.getNoteNumber());
        else if(m.isAllNotesOff()||m.isAllSoundOff()){player.clear();rack.reset();}
        else for(auto& e:rack.part){
            if(m.isPitchWheel()){e.bend=(m.getPitchWheelValue()-8192)/8192.;pitch=float(e.bend);}
            else if(m.isControllerOfType(1)){e.mod=m.getControllerValue()/127.;wheel=float(e.mod);}
            else if(m.isControllerOfType(64))e.pedal(m.getControllerValue()>=64);
            else if(m.isChannelPressure())e.pressure=m.getChannelPressureValue()/127.;
            else if(m.isAftertouch())e.pressure=m.getAfterTouchValue()/127.;
        }
    }
    render(n);
    if (n > 0) outputTap.push(out.getReadPointer(0),out.getReadPointer(1),n);
    publishPlayhead();playingStep=player.current;currentSwitch=engine.articulation;zone=engine.region;midi.clear();
 }
 void getStateInformation(MemoryBlock& dest)override{writeState(dest,false);}
 void writeState(MemoryBlock& dest,bool preset){
    ScopedLock guard(ui);XmlElement x("Reborn");
    x.setAttribute("bank",paths[0]);
    x.setAttribute("midi",String(pattern.serialise()));
    x.setAttribute("fr",int(french));x.setAttribute("morph",int(mix.morph));
    x.setAttribute("fxv",1);
    x.setAttribute("x",double(xy[0]->getValue()));x.setAttribute("y",double(xy[1]->getValue()));
    for(int i=0;i<4;i++){
        auto* el=x.createNewChildElement("layer");const auto& ch=mix.layer[i];
        el->setAttribute("path",paths[i]);el->setAttribute("low",ch.lo);el->setAttribute("high",ch.hi);
        el->setAttribute("db",double(ch.db));el->setAttribute("pan",double(ch.pan));el->setAttribute("cents",double(ch.cents));
        el->setAttribute("mute",int(ch.mute));el->setAttribute("solo",int(ch.solo));
    }
    if(!preset){
    for(auto path:library)if(!names.contains(path))x.createNewChildElement("file")->setAttribute("path",path);
    for(auto path:favs)x.createNewChildElement("fav")->setAttribute("path",path);
    }
    for(int i=0;i<Count;i++)x.setAttribute("p"+String(i),double(params[i]->getValue()));
    auto& s=settings;
    std::ostringstream o;
    o<<s.filter<<' '<<s.shape<<' '<<s.curve<<' '<<s.voices<<' '<<s.mode<<' '<<s.legato<<' '<<s.loop<<' '<<s.reverse<<' '<<s.mute<<' '<<s.routes;
    for(int i=0;i<FxCount;i++)o<<' '<<s.order[i]<<' '<<s.fx[s.order[i]];
    for(auto r:s.route)o<<' '<<r.src<<' '<<r.dst<<' '<<r.amount<<' '<<r.active;
    x.setAttribute("options",String(o.str()));copyXmlToBinary(x,dest);
 }
 void setStateInformation(const void* data,int bytes)override{readState(data,bytes,false);}
 void readState(const void* data,int bytes,bool preset){
    ScopedLock lock(ui);
    if(preset)status="Invalid preset";
    auto x=getXmlFromBinary(data,bytes);if(!x||!x->hasTagName("Reborn"))return;
    Settings s;std::istringstream in(x->getStringAttribute("options").toStdString());
    in>>s.filter>>s.shape>>s.curve>>s.voices>>s.mode>>s.legato>>s.loop>>s.reverse>>s.mute>>s.routes;
    const bool extended=x->getIntAttribute("fxv",0)>=1;
    const int count=extended?FxCount:3;
    bool seen[FxCount]{};
    for(int i=0;i<count;i++){
        int id=0;bool enabled=false;in>>id>>enabled;
        if(!in||!isPositiveAndBelow(id,extended?FxCount:3)||seen[id])return;
        s.order[i]=id;if(extended)s.fx[id]=enabled;else s.fx[i]=enabled;seen[id]=true;
    }
    for(auto& r:s.route){
        in>>r.src>>r.dst>>r.amount>>r.active;
        if(!isPositiveAndBelow(r.src,4)||!isPositiveAndBelow(r.dst,5)||r.amount < -100||r.amount>100)return;
    }
    if(!in||!isPositiveAndBelow(s.routes,5)||s.voices<1||s.voices>64||!isPositiveAndBelow(s.filter,4)||!isPositiveAndBelow(s.curve,4)||!isPositiveAndBelow(s.shape,4)||!isPositiveAndBelow(s.mode,3))return;
    auto state=std::make_shared<Recall>();state->settings=s;
    if(x->hasAttribute("midi")&&!state->pattern.parse(x->getStringAttribute("midi").toStdString()))return;
    auto bounded=[](double v,double lo,double hi){return float(std::isfinite(v)?jlimit(lo,hi,v):lo);};
    for(int i=0;i<Count;i++)
        state->values[i]=bounded(x->getDoubleAttribute("p"+String(i),params[i]->getDefaultValue()),0,1);
    state->french=preset?french:x->getBoolAttribute("fr",true);
    state->mix.morph=x->getBoolAttribute("morph");
    state->xy[0]=bounded(x->getDoubleAttribute("x",.5),0,1);
    state->xy[1]=bounded(x->getDoubleAttribute("y",.5),0,1);
    Paths wanted{x->getStringAttribute("bank")};
    int index=0;
    StringArray stars;
    for(auto* c:x->getChildIterator()){
        auto path=c->getStringAttribute("path");
        if(c->hasTagName("fav"))stars.addIfNotAlreadyThere(path);
        if(!preset&&c->hasTagName("file")&&File::isAbsolutePath(path))library.addIfNotAlreadyThere(path);
        if(!c->hasTagName("layer"))continue;
        if(index>=4)return;
        wanted[index]=path;
        auto& ch=state->mix.layer[index++];
        ch.lo=jlimit(0,127,c->getIntAttribute("low"));
        ch.hi=jlimit(ch.lo,127,c->getIntAttribute("high",127));
        ch.db=bounded(c->getDoubleAttribute("db"),-60,12);
        ch.pan=bounded(c->getDoubleAttribute("pan"),-100,100);
        ch.cents=bounded(c->getDoubleAttribute("cents"),-2400,2400);
        ch.mute=c->getBoolAttribute("mute");ch.solo=c->getBoolAttribute("solo");
    }
    if(wanted[0].isEmpty()||(index!=0&&index!=4))return;
    for(auto& path:wanted)if(path.isNotEmpty()&&!names.contains(path)&&
        (!File::isAbsolutePath(path)||!path.endsWithIgnoreCase(".sfz")))return;
    if(!preset){favs=stars;apply(*state);panic=true;state.reset();}
    loadSet(wanted,state);
 }
 bool hasEditor()const override{return true;}
 AudioProcessorEditor* createEditor()override;
};
#include "Editor.h"
AudioProcessorEditor* Plugin::createEditor(){return new Editor(*this);}
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new reborn::Plugin();}
