#include "Preprocess.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include "BinaryData.h"
#if REBORN_FACTORY_ONLY
#include "FactoryContent.h"
#include "ExpansionContent.h"
#include "LibraryManagement.h"
#endif
#include "PresetPaths.h"
#include "FolderRelink.h"
#include "Layers.h"
#include "Audition.h"
#include "MidiTools.h"
#include "InputMonitor.h"
#include "KeyboardSwitchState.h"
#include "ArticulationManager.h"
#include "ArticulationAutomation.h"
#include "ExpressionMap.h"
#include "DawArticulationExport.h"
#include "KeyswitchEditor.h"
#include "DiskFiles.h"
#include "OutputSpectrum.h"
#include "OutputMeter.h"
#include "AudioStatus.h"
#include "WaveformPreview.h"
#include <optional>
using namespace juce;
namespace reborn {
const StringArray names{"Aurora Felt","Glass Atlas","Nocturne Air","Signal Bloom","Sub Meridian"};
const StringArray cats{"FELT PIANO","GRANULAR TEXTURE","ATMOSPHERIC PAD","HYBRID TEXTURE","ANALOG BASS","SFZ"};
class Plugin final: public AudioProcessor {
public:
 Layers rack;
 SpectrumTap outputTap;
 OutputMeter outputMeter;
 AudioStatus ioStatus;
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
 using SampleFolders=std::map<String,String>;
 using FolderMaps=std::array<SampleFolders,4>;
 FolderMaps sampleFolders;
 Paths paths{names[0]},requested=paths;
 bool recallPending=false;
 File currentPresetFile;
 MemoryBlock savedPresetState;
 RangedAudioParameter* xy[2]{};
 struct MacroBanks {
    // The active bank lives in the four automatable parameters.
    std::array<float,Texture-Character+1> inactive{};
    int active=0;
    bool hasAlternate=false;
 };
 MacroBanks macroBanks;
 // The UI lock protects the save target, including host saves triggered by a gesture.
 const float* macroSaveTarget=nullptr;
 std::atomic<std::uint32_t> macroRevision{0};
 std::array<float,Texture-Character+1> lastAudioMacros{
    specs[Character].def,specs[Motion].def,specs[Space].def,specs[Texture].def};
 #if REBORN_FACTORY_ONLY
 static constexpr bool factoryOnly=true;
 #else
 static constexpr bool factoryOnly=false;
 #endif
 static StringArray defaultLibrary(){
    auto files=names;
    #if REBORN_FACTORY_ONLY
    files.addArray(FactoryContent::ids());
    files.addArray(LibraryOrder::arrange(ExpansionContent::ids()));
    #endif
    return files;
 }
 #if REBORN_FACTORY_ONLY
 bool reorderLibrary(const String& packId,int direction){
    if(!LibraryOrder::move(ExpansionContent::ids(),packId,direction))return false;
    ScopedLock lock(ui);
    library=defaultLibrary();
    selected=library.indexOf(paths[0]);
    ++libraryRevision;
    return true;
 }
 std::shared_ptr<const ExpansionContent::Snapshot> refreshLibraries(){
    const auto snapshot=ExpansionContent::refresh();
    if(snapshot->scanFailed())return snapshot;
    ScopedLock lock(ui);
    auto files=names;
    files.addArray(FactoryContent::ids());
    files.addArray(LibraryOrder::arrange(snapshot->ids()));
    library=std::move(files);
    selected=library.indexOf(paths[0]);
    ++libraryRevision; // A pack update can change its name without changing the instrument IDs.
    return snapshot;
 }
 #endif
 static bool includedSound(const String& id){
    #if REBORN_FACTORY_ONLY
    if(FactoryContent::contains(id) || ExpansionContent::contains(id))return true;
    #endif
    return names.contains(id);
 }
 struct Catalogue {
    StringArray files=defaultLibrary(),stars;
 };
 using SwitchNames=std::array<std::array<String,128>,4>;
 struct Recall {
    KeyswitchMapping switchMapping;
    SwitchNames switchNames;
    ArticulationAutomation automation;
    std::array<int,4> automationValues{};
    Pattern pattern;
    Mix mix;
    Settings settings;
    MacroBanks macroBanks;
    float values[Count]{};
    bool french=true;
    float xy[2]{.5f,.5f};
    std::optional<Catalogue> catalogue; // Only a host session owns the library and language.
    FolderMaps sampleFolders;
    bool userRelink=false;
    File presetFile;
    std::array<bool,4> verifyBank{}; // Explicit replacements must be reopened even when already cached.
 };
 using FolderIssue=FolderRelink::Issue;
 struct RelinkRequest {std::uint64_t token;int layer;String path;FolderIssue issue;String sample;bool bankLocated=false;};
 struct Recovery {
    Paths wanted,origins; // Layer identities from the start of this recall or import.
    std::shared_ptr<Recall> recall;
    int layer;
    FolderIssue issue=FolderIssue::none;
    String sample;
    std::shared_ptr<const FolderMaps> directFolders;
    std::array<bool,4> located{};
 };
 // Preserve the host's session while a purchased library is missing. The live
 // rack remains playable; a successful bank or preset selection supersedes it.
 MemoryBlock pendingPackSession;
 std::optional<Recovery> recovery;
 bool repairing=false;
 std::uint64_t relinkSerial=0; // Guarded by ui. Each offer has its own chooser identity.
 std::optional<RelinkRequest> getRelinkRequest(){
    ScopedLock guard(ui);
    if(!recovery)return {};
    const int layer=recovery->layer;
    return RelinkRequest{relinkSerial,layer,recovery->wanted[layer],recovery->issue,recovery->sample,
                         recovery->sample.isNotEmpty() && recovery->located[layer]};
 }
 MidiKeyboardState keys; // Input queue for the on-screen keyboard and preview only.
 MidiBuffer panelMidi;
 InputMonitor inputMonitor;
 KeyboardSwitchDisplay keyboardSwitchDisplay;
 ArticulationDisplay articulationDisplay;
 ArticulationQueue articulationQueue;
 ArticulationAutomation automation;
 ArticulationAutomationCursor automationCursor;
 std::array<RangedAudioParameter*,4> automationParams{};
 // GUI edits and bank replacement take both ui and callback locks.
 bool editAutomation(int layer,int slot,ArticulationSlot target,bool remove=false){
    ScopedTryLock audio(getCallbackLock());
    if(!audio.isLocked()||status=="LOADING")return false;
    return remove?automation.clear(layer,slot):automation.bind(rack,layer,slot,target);
 }
 bool addAutomationTarget(int layer,int slot,ArticulationSlot target){
    ScopedTryLock audio(getCallbackLock());
    return audio.isLocked()&&status!="LOADING"&&automation.add(rack,layer,slot,target);
 }
 bool removeAutomationTarget(int layer,int slot,int domain){
    ScopedTryLock audio(getCallbackLock());
    return audio.isLocked()&&status!="LOADING"&&automation.remove(layer,slot,domain);
 }
 bool configureAutomationCC(int layer,int cc){
    ScopedTryLock audio(getCallbackLock());
    return audio.isLocked()&&status!="LOADING"&&automation.configureCC(layer,cc);
 }
 // Call with ui held. Fingerprinting and catalogue scans stay outside the callback lock.
 ExpressionMap expressionMap(int layer)const{
    ExpressionMap map;
    if(!ArticulationAutomation::validLayer(layer))return map;
    const auto& bank=rack.part[layer].bank;
    map.signature=expressionSignature(bank);map.route=automation.layers[layer];
    auto targetName=[&](ArticulationSlot target){
        if(switchNames[layer][target.note].isNotEmpty())return switchNames[layer][target.note].toStdString();
        for(const auto& a:bank.articulations)if(a.domain==target.domain&&a.select==target.note)return articulationName(a,french);
        return midiNoteName(target.note);
    };
    for(int i=0;i<ArticulationAutomation::count;++i){
        const auto target=map.route.slots[i];if(!target.valid())continue;
        map.names[i]=targetName(target);
        for(const auto& extra:map.route.extras[i])if(extra.valid())map.names[i]+=" + "+targetName(extra);
    }
    return map;
 }
 bool importExpressionMap(int layer,std::uint32_t revision,const ExpressionMap& map){
    if(status=="LOADING"||!ArticulationAutomation::validLayer(layer)||revision!=articulationBankRevision[layer]||
       !expressionCompatible(rack.part[layer].bank,map))return false;
    auto next=automation;
    if(!next.configureCC(layer,map.route.cc))return false;
    next.layers[layer]=map.route;
    ScopedTryLock audio(getCallbackLock());if(!audio.isLocked())return false;
    automation=next;automationCursor.last[layer]=0;setHostAutomationValue(layer,0);
    return true;
 }
 std::optional<ExpressionFill> autoFillExpression(int layer,std::uint32_t revision){
    if(status=="LOADING"||!ArticulationAutomation::validLayer(layer)||revision!=articulationBankRevision[layer])return {};
    auto route=automation.layers[layer];
    const auto result=fillExpressionSlots(rack.part[layer].bank,route);
    ScopedTryLock audio(getCallbackLock());if(!audio.isLocked())return {};
    automation.layers[layer]=route;return result;
 }
 static bool readExpressionFile(const File& file,ExpressionMap& map){
    FileInputStream stream(file);
    const auto length=stream.openedOk()?stream.getTotalLength():0;
    if(length<=0||length>int64(ExpressionMap::maxBytes))return false;
    MemoryBlock data;stream.readIntoMemoryBlock(data,int(ExpressionMap::maxBytes+1));
    if(data.getSize()!=size_t(length))return false;
    return decodeExpressionMap(std::string(static_cast<const char*>(data.getData()),data.getSize()),map);
 }
 static bool writeExpressionFile(const File& file,const ExpressionMap& map,int layer,int format,const String& title){
    if(!ArticulationAutomation::validLayer(layer)||format<0||format>5)return false;
    if(format==3){
        const auto bytes=expressionMidi(map);
        return !bytes.empty()&&writePresetFile(file,MemoryBlock(bytes.data(),bytes.size()));
    }
    const auto bytes=format==0?encodeExpressionMap(map):format==1?expressionCSV(map,layer):
        format==2?expressionReabank(map,title.toStdString()):
        format==4?expressionLogic(map,title.toStdString()):expressionCubase(map,title.toStdString());
    return !bytes.empty()&&writePresetFile(file,MemoryBlock(bytes.data(),bytes.size()));
 }
 bool previewAutomation(int layer,int slot){
    if(status=="LOADING"||!ArticulationAutomation::validLayer(layer)||!ArticulationAutomation::validSlot(slot))return false;
    const auto target=automation.layers[layer].slots[slot-1];
    const auto& extra=automation.layers[layer].extras[slot-1];
    if(!validArticulationCombination(rack.part[layer].bank,target,extra))return false;
    return articulationQueue.push({articulationBankRevision[layer],layer,target.domain,target.note,extra});
 }
 int hostAutomationValue(int layer)const{
    const auto* param=automationParams[layer];
    return roundToInt(param->convertFrom0to1(param->getValue()));
 }
 void setHostAutomationValue(int layer,int slot){
    auto* param=automationParams[layer];
    param->setValueNotifyingHost(param->convertTo0to1(float(slot)));
 }
 KeyswitchMapping switchMapping;
 KeyswitchInput switchInput;
 SwitchNames switchNames;
 // -2 armed, -1 idle, 0..127 captured. Only external MIDI learns.
 std::atomic<int> switchLearn{-1};
 bool armSwitchLearn(){
    ScopedTryLock audio(getCallbackLock());
    if(!audio.isLocked()||status=="LOADING"||switchInput.busy())return false;
    switchLearn.store(-2);return true;
 }
 bool assignSwitch(int source,int dest){
    ScopedTryLock audio(getCallbackLock());
    return audio.isLocked()&&status!="LOADING"&&!switchInput.busy()&&switchMapping.assign(rack,source,dest);
 }
 void renameSwitch(int layer,int note,const String& name){
    if(status!="LOADING"&&layer>=0&&layer<4&&KeyswitchMapping::valid(note)&&
       (rack.part[layer].bank.keyboardRoles[note]&keyboardPersistent))
        switchNames[layer][note]=name.trim().substring(0,64);
 }
 std::array<std::uint32_t,4> articulationBankRevision{};
 // GUI thread with ui held; the callback validates the exact bank generation.
 bool requestArticulation(int layer,int index){
    if(layer<0||layer>=4||status=="LOADING")return false;
    const auto& entries=rack.part[layer].bank.articulations;
    if(index<0||size_t(index)>=entries.size()||entries[index].select<0)return false;
    const auto& a=entries[index];
    return articulationQueue.push({articulationBankRevision[layer],layer,a.domain,a.select});
 }
 StringArray library=defaultLibrary(),favs;
 int selected=0;
 std::uint64_t waveformRevision=0,libraryRevision=0;
 String status="READY";
 std::atomic<int> currentSwitch{-1},zone{0},generation{0};
 static_assert(sizeof(KeyVelocity)==4 && std::atomic<KeyVelocity>::is_always_lock_free);
 std::atomic<KeyVelocity> performanceKey{KeyVelocity{}};
 // The high half identifies the request; the low half identifies its SFZ region.
 // Publish both together so a replaced request cannot start the wrong source.
 using SourceToken=std::uint64_t;
 static constexpr SourceToken sourceUnavailable=UINT64_MAX;
 static_assert(std::atomic<SourceToken>::is_always_lock_free);
 std::atomic<SourceToken> requestedSource{sourceUnavailable};
 std::uint32_t sourceSerial=0; // Guarded by ui. Zero is reserved for idle.
 SourceToken renderingSource=0; // Callback/lifecycle thread only.

 SourceToken startSourceAudition(int region){
    ScopedLock lock(ui);
    if(!isPositiveAndBelow(region,int(engine.bank.zones.size())))return 0;
    if(++sourceSerial==0)++sourceSerial;
    const auto request=(SourceToken(sourceSerial)<<32)|std::uint32_t(region);
    auto previous=requestedSource.load();
    while(previous!=sourceUnavailable){
        if(requestedSource.compare_exchange_weak(previous,request))return request;
    }
    return 0;
 }
 bool sourceAuditionRunning(SourceToken token)const{
    return token!=0 && token!=sourceUnavailable && requestedSource.load()==token;
 }
 void stopSourceAudition(SourceToken token){
    if(token!=0 && token!=sourceUnavailable)requestedSource.compare_exchange_strong(token,0);
 }
 void resetSourceAudition(){
    // A bank can also be loaded before the audio device has been opened.
    if(requestedSource.load()!=sourceUnavailable)requestedSource.store(0);
    rack.source.reset();
    renderingSource=0;
 }
 void consumeSourceRequest(){
    const auto request=requestedSource.load();
    if(request==sourceUnavailable || request==renderingSource)return;
    renderingSource=request;
    if(request==0)rack.source.stop();
    else if(!rack.source.start(engine,int(std::uint32_t(request)))){
        rack.source.reset();
        stopSourceAudition(request);
        renderingSource=0;
    }
 }
 struct SourceCursor {SourceToken token=0;int region=-1;float position=0;};
 std::atomic<SourceToken> publishedSource{0};
 std::atomic<float> publishedSourcePosition{0};
 struct Grain {float pos=0,pan=0,power=0;};
 struct Playhead {
    int region=-1;
    float position=0;
    int grainCount=0;
    std::array<Grain,16> grains{};
 };
 struct Marker {
    std::atomic<float> pos{0},power{0},pan{0};
 };
 Marker grainMarkers[16];
 std::atomic<int> grainCount{0},liveRegion{-1};
 std::atomic<float> position{0},pitch{0},wheel{0};
 std::atomic<std::uint32_t> playheadRevision{0};
 static_assert(std::atomic<float>::is_always_lock_free && std::atomic<int>::is_always_lock_free
               && std::atomic<std::uint32_t>::is_always_lock_free);
 Playhead readPlayhead()const{
    // One bounded attempt per paint. If the callback is replacing the frame,
    // draw the waveform without a cursor until the next refresh.
    const auto revision=playheadRevision.load(std::memory_order_acquire);
    if(revision&1u)return {};
    Playhead frame;
    frame.region=liveRegion.load(std::memory_order_relaxed);
    frame.position=position.load(std::memory_order_relaxed);
    frame.grainCount=grainCount.load(std::memory_order_relaxed);
    for(int i=0;i<frame.grainCount;++i){
        const auto& marker=grainMarkers[i];
        frame.grains[i]={marker.pos.load(std::memory_order_relaxed),
                         marker.pan.load(std::memory_order_relaxed),
                         marker.power.load(std::memory_order_relaxed)};
    }
    std::atomic_thread_fence(std::memory_order_acquire);
    if(revision!=playheadRevision.load(std::memory_order_relaxed))return {};
    return frame;
 }
 SourceCursor readSourceCursor()const{
    const auto revision=playheadRevision.load(std::memory_order_acquire);
    if(revision&1u)return {};
    const auto token=publishedSource.load(std::memory_order_relaxed);
    const auto pos=publishedSourcePosition.load(std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_acquire);
    if(revision!=playheadRevision.load(std::memory_order_relaxed) || !sourceAuditionRunning(token))return {};
    return {token,int(std::uint32_t(token)),pos};
 }
 void publishPlayhead(){
    // Lifecycle changes and audio callbacks serialize writes under the host's
    // callback lock. Publish region, cursor and grain positions as one frame.
    performanceKey.store(engine.performanceKey(),std::memory_order_relaxed);
    const auto revision=playheadRevision.load(std::memory_order_relaxed);
    playheadRevision.store(revision+1,std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    const int selected=engine.region;
    const auto& region=engine.bank.zones[selected];
    const auto range=region.sourceRange(engine.bank.samples[region.sample].size());
    const Voice* latest=nullptr;
    int n=0;
    for(int i=0;i<engine.cfg.voices;++i){
        const auto& v=engine.voice[i];
        if(v.key<0 || v.region!=selected)continue;
        if(!latest || v.event>latest->event)latest=&v;
        if(!v.granular || n==16)continue;
        for(const auto& g:v.grains.head){
            auto& marker=grainMarkers[n++];
            marker.pos.store(range.proportion(g.pos),std::memory_order_relaxed);
            marker.pan.store(float(g.pan),std::memory_order_relaxed);
            marker.power.store(float(g.weight*v.env),std::memory_order_relaxed);
        }
    }
    if(renderingSource!=0 && !rack.source.active()){
        stopSourceAudition(renderingSource); // Natural end must not cancel a newer request.
        renderingSource=0;
    }
    publishedSource.store(renderingSource,std::memory_order_relaxed);
    publishedSourcePosition.store(renderingSource?rack.source.position():0.f,std::memory_order_relaxed);
    zone.store(selected,std::memory_order_relaxed);
    position.store(latest?range.proportion(latest->pos):0.f,std::memory_order_relaxed);
    liveRegion.store(latest?selected:-1,std::memory_order_relaxed);
    grainCount.store(n,std::memory_order_relaxed);
    playheadRevision.store(revision+2,std::memory_order_release);
 }
 RangedAudioParameter* params[Count]{};
 Settings settings;
 CriticalSection ui;
 SpinLock control;
 Settings published;
 ThreadPool worker{1};
 #if REBORN_FACTORY_ONLY
 std::unique_ptr<ThreadPool> libraryOperations;
 bool removingLibrary=false, shuttingDown=false;
 struct LibraryRemovalNotice { String name; Result outcome; };
 std::optional<LibraryRemovalNotice> removalNotice;

 bool beginRemovingLibrary(const LibraryManagement::Library& target){
    ScopedLock guard(ui);
    if(removingLibrary || shuttingDown)return false;
    if(!libraryOperations)libraryOperations=std::make_unique<ThreadPool>(1);
    removingLibrary=true;
    libraryOperations->addJob([this,target,inFrench=french]{
        auto result=LibraryManagement::remove(target,inFrench);
        if(result.wasOk())refreshLibraries();
        ScopedLock lock(ui);
        removingLibrary=false;
        if(shuttingDown)return;
        if(result.wasOk()){
            const String prefix="pack:"+target.id+"/";
            auto wanted=requested;
            for(size_t layer=0;layer<wanted.size();++layer)
                if(wanted[layer].startsWith(prefix))wanted[layer]=layer==0?names[0]:String{};
            if(wanted!=requested)loadSet(wanted,{});
        }
        removalNotice=LibraryRemovalNotice{target.name,std::move(result)};
    });
    return true;
 }
 #endif
 // The message queue retains this object even if the host destroys the plugin.
 // Producers never take the lifetime lock while holding ui or the callback lock.
 struct CatalogueChange final : CallbackMessage {
    explicit CatalogueChange(Plugin& p):owner(&p){}
    void request(){
        if(!pending.exchange(true) && !post())pending=false;
    }
    void cancel(){pending=false;}
    void detach(){ScopedLock lock(lifetime);owner=nullptr;}
    void messageCallback() override{
        ScopedLock lock(lifetime);
        if(owner && pending.exchange(false))
            owner->updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));
    }
 private:
    CriticalSection lifetime;
    Plugin* owner;
    std::atomic<bool> pending{false};
 };
 ReferenceCountedObjectPtr<CatalogueChange> catalogueChangedMessage{new CatalogueChange(*this)};
 Plugin():AudioProcessor(BusesProperties().withOutput("Output",AudioChannelSet::stereo(),true)){
    auto addDial=[this](int i){
        auto s=specs[i];float step=1.f;
        if(i==Rate||i==ChorusRate||i==PhaserRate||i==FlangerRate||
           (i>=EqGain0&&i<=EqGain7)||i==CompThreshold||i==CompRatio)step=.01f;
        if(i==CompAttack||i==Master)step=.1f;
        NormalisableRange<float> scale(s.min,s.max,step);
        if (i==Master || (i>=EqGain0 && i<=EqGain7)) {
            // Anchor dB steps at unity, including with fused arithmetic on MSVC.
            const int stepsPerDb=i==Master?10:100;
            using Remap = NormalisableRange<float>::ValueRemapFunction;
            scale = NormalisableRange<float>(s.min, s.max, Remap{}, Remap{},
                [stepsPerDb](float low, float high, float db) {
                    if (!std::isfinite(db)) return 0.f;
                    const long tick=std::lround(double(stepsPerDb)*jlimit(low,high,db));
                    return float(tick)/float(stepsPerDb);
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
    // Append new parameters: existing VST3 IDs and AU v1 ordering are unchanged.
    for(int i=0;i<4;++i)addParameter(automationParams[i]=new AudioParameterInt(
        ParameterID("articulationSlot"+String(i),2),"Articulation "+String::charToString(65+i),
        0,ArticulationAutomation::count,0));
    engine.bank=demo(0);
 }
 ~Plugin() override {
   #if REBORN_FACTORY_ONLY
    {ScopedLock guard(ui);shuttingDown=true;}
    if(libraryOperations)libraryOperations->removeAllJobs(true,-1);
   #endif
    catalogueChangedMessage->detach();
    ++generation;worker.removeAllJobs(true,-1);
 }
 void setLanguage(bool useFrench){
    ScopedLock lock(ui);
    if(french==useFrench)return;
    french=useFrench;
    catalogueChangedMessage->request();
 }
 void toggleFavourite(int id){
    ScopedLock lock(ui);
    if(!isPositiveAndBelow(id,library.size()))return;
    const auto& path=library[id];
    if(favs.contains(path))favs.removeString(path);else favs.add(path);
    catalogueChangedMessage->request();
 }
 void selectMacroBank(int index){
    ScopedLock lock(ui);
    if(!isPositiveAndBelow(index,2)||index==macroBanks.active||macroSaveTarget!=nullptr)return;
    const auto target=macroBanks.inactive;
    const bool recallValues=macroBanks.hasAlternate;
    for(int id=Character;id<=Texture;++id)
        macroBanks.inactive[id-Character]=params[id]->getValue();
    macroBanks.hasAlternate=true;
    macroBanks.active=index;
    if(recallValues){
        const ScopedValueSetter<const float*> saving(macroSaveTarget,target.data());
        macroRevision.fetch_add(1,std::memory_order_acq_rel);
        for(int id=Character;id<=Texture;++id){
            const auto value=target[id-Character];
            auto* param=params[id];
            if(param->getValue()==value)continue;
            param->beginChangeGesture();
            param->setValueNotifyingHost(value);
            param->endChangeGesture();
        }
        macroRevision.fetch_add(1,std::memory_order_release);
    }
    updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));
 }
 String label(int i)const{
    if(!isPositiveAndBelow(i,library.size()))return {};
    if(i<names.size())return names[i];
    #if REBORN_FACTORY_ONLY
    return ExpansionContent::isBankId(library[i]) ? ExpansionContent::label(library[i]) : FactoryContent::label(library[i]);
    #else
    return File(library[i]).getFileNameWithoutExtension();
    #endif
 }
 static bool isSfzReference(const String& path){
    return !factoryOnly && File::isAbsolutePath(path) && path.endsWithIgnoreCase(".sfz");
 }
 static bool localBankReference(const String& path){
    return !factoryOnly && (PresetPaths::nativeAbsoluteSfz(path) || (path.startsWithChar('~') && isSfzReference(path)));
 }
 // Foreign absolute references can be identified in a saved patch without asking
 // JUCE to resolve them against the current directory or a local drive.
 static bool savedBankReference(const String& path){
    return !factoryOnly && (PresetPaths::savedAbsoluteSfz(path) || (path.startsWithChar('~') && isSfzReference(path)));
 }
 static String bankLeaf(const String& path){
    // A native POSIX filename may contain a literal backslash.
    const auto separators=(path.startsWithChar('/') && !path.startsWith("//"))?path:path.replaceCharacter('\\','/');
    return separators.fromLastOccurrenceOf("/",false,false);
}
 String addReferences(const StringArray& files){
    ScopedLock lock(ui);
    String first;
    const auto previousSize=library.size();
    for(const auto& path:files)if(isSfzReference(path)){
        if(first.isEmpty())first=path;
        library.addIfNotAlreadyThere(path);
    }
    if(library.size()!=previousSize){
        ++libraryRevision;
        catalogueChangedMessage->request();
    }
    return first;
 }
 void publish(){SpinLock::ScopedLockType guard(control);published=settings;publishedMix=mix;publishedPattern=pattern;}
 enum class SampleFault { missing, unreadableSource, unreadableCopy };
 struct SampleError final:std::runtime_error {
    String ref;
    SampleFault fault;
    SampleError(const String& name,SampleFault problem)
        : std::runtime_error("Cannot read "+name.toStdString()),ref(name),fault(problem){}
 };
 static String sampleDirectory(const String& ref){
    const int slash=ref.lastIndexOfChar('/');
    if(slash<0)return {};
    StringArray parts=StringArray::fromTokens(ref.substring(0,slash),"/",{});
    parts.removeEmptyStrings(false);parts.removeString(".");
    auto key=parts.joinIntoString("/");
    if(ref.startsWithChar('/'))key=(ref.startsWith("//")?"//":"/")+key;
    if(key.length()==2 && key[1]==':' && ref.substring(0,3)==key+"/")key+="/";
    return key;
 }
 static String sampleFileKey(const String& dir,const String& leaf){
    // Normalised directory keys never start with "./". File-specific choices
    // share the preset format and remain distinct from all directory choices.
    return dir.isEmpty()?"./"+leaf:"./"+dir+"/"+leaf;
 }
 struct ResolvedSample {File file;bool mapped;};
 static ResolvedSample sampleFile(const File& bank,const String& ref,const SampleFolders& folders){
    const auto dir=sampleDirectory(ref);
    if(!PresetPaths::savedAbsoluteFolder(dir) || PresetPaths::nativeAbsoluteFolder(dir)){
        const auto original=bank.getParentDirectory().getChildFile(ref);
        if(original.exists())return {original,false};
    }
    const auto leaf=ref.fromLastOccurrenceOf("/",false,false);
    for(const auto& key:{sampleFileKey(dir,leaf),dir}){
        const auto saved=folders.find(key);
        if(saved==folders.end() || !PresetPaths::nativeAbsoluteFolder(saved->second))continue;
        const auto candidate=File(saved->second).getChildFile("./"+leaf);
        if(candidate.exists())return {candidate,true};
    }
    throw SampleError(ref,SampleFault::missing);
 }
 Bank readBank(String path,int ticket,const SampleFolders& folders){
            if(path.isEmpty())return {};
            int id=names.indexOf(path);
            Bank next;
            if(id>=0)next=demo(id);
            else{
                #if REBORN_FACTORY_ONLY
                const auto catalogue=ExpansionContent::installed();
                const bool expansion=ExpansionContent::isBankId(path);
                auto source=expansion ? catalogue->sourceFor(path) : FactoryContent::sourceFor(path);
                #else
                if(!localBankReference(path))throw std::runtime_error("Missing SFZ");
                const File sfz(path);
                if(!sfz.existsAsFile())throw std::runtime_error("Missing SFZ");
                if(sfz.getSize()>16000000)throw std::runtime_error("SFZ exceeds 16 MB");
                auto source=SfzSource::load(fs::u8path(sfz.getFullPathName().toStdString()));
                #endif
                auto disk=std::make_shared<DiskFiles>();
                auto sources=std::make_shared<std::map<string,string>>();
                int64 total=0;
                next=parse(std::move(source),[&](string file){
                    const auto ref=String::fromUTF8(file.c_str());
                    #if REBORN_FACTORY_ONLY
                    const auto f=expansion ? catalogue->sampleFor(path,ref) : FactoryContent::sampleFor(path,ref);
                    const auto unreadable=SampleFault::unreadableSource;
                    #else
                    const auto [f,mapped]=sampleFile(sfz,ref,folders);
                    const auto unreadable=mapped?SampleFault::unreadableCopy:SampleFault::unreadableSource;
                    #endif
                    sources->emplace(file,f.getFullPathName().toStdString());
                    std::unique_ptr<AudioFormatReader> reader(disk->formats.createReaderFor(f));
                    if(!reader||reader->lengthInSamples<2||reader->lengthInSamples>120000000||reader->sampleRate<1000||reader->sampleRate>768000)
                        throw SampleError(ref,unreadable);
                    int n=int(reader->lengthInSamples);
                    int ch=reader->numChannels>1?2:1;
                    const bool stream=n>131072;
                    constexpr int page=StreamCache::page;
                    total+=int64(stream?2*page+1:n)*ch;
                    if(total>256000000||ticket!=generation)throw std::runtime_error("Bank too large or cancelled");
                    Sample s;s.rate=reader->sampleRate;
                    auto part=[&](int start,int count,auto& l,auto& r){
                        AudioBuffer<float> data(ch,count);
                        if(!reader->read(&data,0,count,start,true,true))throw SampleError(ref,unreadable);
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
                next.sourceFiles=std::move(sources);
                if(!disk->files.empty())next.stream=std::make_shared<StreamCache>(
                    [disk](int id,int at,float* l,float* r){return disk->read(id,at,l,r);});
            }
            return next;
 }
 void load(String path,int index=0){
    ScopedLock guard(ui);
    if(!isPositiveAndBelow(index,4))return;
    auto wanted=recallPending?paths:requested;
    wanted[index]=path;
    loadSet(wanted,{}, {}, {},index);
 }
 void offerRelink(Recovery pending){
    if(factoryOnly)return;
    recovery=std::move(pending);
    ++relinkSerial;
 }
 void invalidateRelink(){
    recovery.reset();
    if(repairing){
        ++generation;repairing=false;recallPending=false;
        requested=paths;status="READY";
    }
 }
 static std::shared_ptr<Recall> stageRelink(const Recovery& original,const Paths& wanted){
    auto recall=std::make_shared<Recall>(*original.recall);
    recall->userRelink=true;
    for(size_t i=0;i<wanted.size();++i)
        if(wanted[i]!=original.wanted[i] || original.origins[i]==original.origins[original.layer])
            recall->verifyBank[i]=true;
    return recall;
 }
 // Resolve each saved entry once from its original identity. Deduplicating on
 // an intermediate candidate would lose independent library entries and stars.
 static void remapCatalogue(Catalogue& catalogue,const Paths& origins,const Paths& wanted){
    const auto remap=[&](StringArray& entries){
        StringArray result;
        for(const auto& entry:entries){
            const auto layer=std::find(origins.begin(),origins.end(),entry);
            result.addIfNotAlreadyThere(layer==origins.end()?entry:wanted[size_t(layer-origins.begin())]);
        }
        entries.swapWith(result);
    };
    remap(catalogue.files);
    remap(catalogue.stars);
 }
 bool relinkBank(std::uint64_t token,const File& replacement){
    ScopedLock guard(ui);
    if(factoryOnly || !recovery || token!=relinkSerial || !PresetPaths::nativeAbsoluteSfz(replacement.getFullPathName()))return false;
    auto original=*recovery;
    original.issue=FolderIssue::none;
    const auto& from=original.origins[original.layer];
    auto wanted=original.wanted;
    for(size_t i=0;i<wanted.size();++i)if(original.origins[i]==from)wanted[i]=replacement.getFullPathName();
    auto recall=original.recall?stageRelink(original,wanted):nullptr;
    if(recall && original.sample.isNotEmpty())
        for(size_t i=0;i<wanted.size();++i)
            if(original.wanted[i]!=wanted[i])recall->sampleFolders[i].clear();
    loadSet(std::move(wanted),std::move(recall),original);
    return true;
 }
 bool relinkFolder(std::uint64_t token,const File& folder){
    ScopedLock guard(ui);
    if(factoryOnly || !recovery || token!=relinkSerial || recovery->sample.isNotEmpty() || folder==File{})return false;
    const auto original=*recovery;
    loadSet(original.wanted,original.recall,original,folder);
    return true;
 }
 bool relinkSampleFolder(std::uint64_t token,const File& folder){
    ScopedLock guard(ui);
    if(factoryOnly || !recovery || token!=relinkSerial || recovery->sample.isEmpty() || folder==File{})return false;
    const auto original=*recovery;
    loadSet(original.wanted,original.recall,original,folder);
    return true;
 }
 static String folderIssueText(FolderIssue issue,bool fr){
    switch(issue){
        case FolderIssue::notFound:return fr?"Absent du dossier":"Not found in folder";
        case FolderIssue::ambiguous:return fr?"Nom ambigu":"Ambiguous filename";
        case FolderIssue::unreadable:return fr?"Dossier illisible":"Cannot search folder";
        case FolderIssue::invalidBank:return fr?"Banque illisible":"Cannot load bank";
        default:return {};
    }
 }
 FolderRelink::Result searchFolder(const File& folder,const Recovery& original,Paths& wanted,int ticket){
    Paths missingNames{};
    for(int i=0;i<4;++i){
        if(!original.recall && original.origins[i]!=original.origins[original.layer])continue;
        const auto& ref=original.wanted[i];
        if(savedBankReference(ref) && !(localBankReference(ref) && File(ref).existsAsFile()))
            missingNames[i]=FolderRelink::matchName(bankLeaf(ref));
    }
    try{
        return FolderRelink::search(folder,original.origins,missingNames,original.layer,wanted,
                                    [&]{return ticket!=generation;});
    }catch(const std::exception&){
        // Native path conversion can fail independently of iterator error codes.
        return {FolderIssue::unreadable,original.layer};
    }
 }
 // Called with ui held. Never wait for the callback lock here: a host can already
 // own it when it calls getStateInformation or setStateInformation.
 bool commitLoad(const Paths& wanted,std::array<Bank,4>& banks,const std::shared_ptr<Recall>& recall,FolderMaps& folders){
    if(macroSaveTarget!=nullptr)return false;
    ScopedTryLock audio(getCallbackLock());
    if(!audio.isLocked())return false;
    const bool newPrimary=paths[0]!=wanted[0] || !banks[0].zones.empty();
    if(newPrimary || recall)resetSourceAudition();
    bool changedBank=false;std::array<bool,4> changedLayers{};
    for(int i=0;i<4;i++)if(paths[i]!=wanted[i] || !banks[i].zones.empty()){
        changedBank=changedLayers[i]=true;switchNames[i]={};
        automation.layers[i]={};automationCursor.forget(i);
        std::swap(rack.part[i].bank,banks[i]);++articulationBankRevision[i];
        if(!recall){rack.part[i].reset();rack.part[i].pedal(inputMonitor.pedalDown());}
    }
    if(changedBank||recall){
        switchLearn.store(-1);
        // A mapping belongs to the complete rack, not an unrelated replacement.
        if(switchMapping.changed()&&!recall){
            player.clear();rack.reset();keys.reset();inputMonitor.clear();switchInput.clear();
        }
        switchMapping={};
    }
    if(recall){
        automation.restore(rack,recall->automation);automationCursor.forget();
        for(int n=0;n<128;++n)if(recall->switchMapping.target[n]!=n)
            switchMapping.assign(rack,n,recall->switchMapping.target[n]);
        switchNames={};
        for(int i=0;i<4;++i)for(int n=0;n<128;++n)
            if(rack.part[i].bank.keyboardRoles[n]&keyboardPersistent)
                switchNames[i][n]=recall->switchNames[i][n];
        for(auto& revision:articulationBankRevision)++revision;
        articulationQueue.discard();
        player.clear();rack.reset();keys.reset();inputMonitor.clear();switchInput.clear();inputMonitor.publishPreview();
        if(recall->catalogue){
            auto& catalogue=*recall->catalogue;
            if(library!=catalogue.files){std::swap(library,catalogue.files);++libraryRevision;}
            std::swap(favs,catalogue.stars);
            french=recall->french;
        }
    }
    if(!recall||!recall->catalogue){
        const auto count=library.size();
        for(const auto& path:wanted)if(path.isNotEmpty())library.addIfNotAlreadyThere(path);
        if(count!=library.size())++libraryRevision;
    }
    sampleFolders.swap(folders);
    paths=wanted;selected=library.indexOf(paths[0]);
    if(newPrimary)++waveformRevision;
    if(newPrimary||recall){
        currentSwitch=engine.articulation;publishPlayhead();
    }
    keyboardSwitchDisplay.publish(rack);articulationDisplay.publish(rack);
    repairing=false;recallPending=false;status="READY";
    if(recall)apply(*recall);
    else for(int i=0;i<4;++i)if(changedLayers[i])setHostAutomationValue(i,0);
    return true;
 }
 void loadSet(Paths wanted,std::shared_ptr<Recall> recall,std::optional<Recovery> retry={},File folder={},int checkLayer=-1){
    ScopedLock guard(ui);
    if(factoryOnly){
        // Check the whole assignment before cancelling any legitimate pending load.
        if(retry || folder!=File{} || wanted[0].isEmpty())return;
        for(const auto& id:wanted)if(id.isNotEmpty() && !includedSound(id))return;
    }
    recovery.reset();
    repairing=retry.has_value();
    const int ticket=++generation;
    const auto opening=presetOpenSerial;
    requested=wanted;recallPending=bool(recall)||repairing;status="LOADING";
    const auto previous=paths;
    auto folders=recall?recall->sampleFolders:(retry && retry->directFolders?*retry->directFolders:sampleFolders);
    std::array<decltype(Bank::sourceFiles),4> sources;
    std::array<bool,4> checkMap{};
    for(size_t i=0;i<wanted.size();++i){
        if(!recall && wanted[i]!=(retry && retry->directFolders?retry->wanted[i]:previous[i]))folders[i].clear();
        checkMap[i]=folders[i]!=sampleFolders[i];
        sources[i]=rack.part[i].bank.sourceFiles;
    }
    const bool checkAssigned=isPositiveAndBelow(checkLayer,4) && localBankReference(wanted[checkLayer]);
    const bool residentFiles=checkAssigned || (recall && std::any_of(wanted.begin(),wanted.end(),localBankReference));
    if(wanted==previous && !residentFiles && !retry){
        if(!recall){
            status="READY";
            if(!pendingPackSession.isEmpty()){
                pendingPackSession.reset();
                catalogueChangedMessage->request();
            }
            return;
        }
        std::array<Bank,4> unchanged;
        if(finishLoad(wanted,unchanged,recall,folders))return;
    }
    worker.addJob([this,wanted,previous,ticket,opening,recall,retry,folder,checkLayer,folders=std::move(folders),sources,checkMap]() mutable {
        std::array<Bank,4> next;
        int layer=0;
        const bool locatingAudio=folder!=File{} && retry->sample.isNotEmpty();
        const bool locatingBanks=folder!=File{} && !locatingAudio;
        const auto& origins=retry?retry->origins:wanted;
        auto located=retry?retry->located:std::array<bool,4>{};
        try{
            if(locatingAudio){
                const int target=retry->layer;
                const auto& ref=retry->sample;
                const auto leaf=ref.fromLastOccurrenceOf("/",false,false);
                const auto issue=!folder.isDirectory()?FolderIssue::unreadable
                    : !folder.getChildFile("./"+leaf).existsAsFile()?FolderIssue::notFound:FolderIssue::none;
                if(issue!=FolderIssue::none){
                    if(!File(wanted[target]).existsAsFile()){
                        layer=target;
                        throw std::runtime_error("Missing SFZ");
                    }
                    ScopedLock lock(ui);
                    if(ticket!=generation)return;
                    retry->issue=issue;
                    offerRelink(*retry);
                    requested=paths;repairing=false;recallPending=false;
                    status=leaf+" / "+folderIssueText(issue,french);
                    return;
                }
                const auto dir=sampleDirectory(ref);
                const auto base=folders[target].find(dir);
                // Keep working siblings when one file moved to a second folder.
                const bool split=base!=folders[target].end() && PresetPaths::nativeAbsoluteFolder(base->second)
                    && File(base->second).isDirectory();
                const auto exception=sampleFileKey(dir,leaf);
                const auto key=split || folders[target].count(exception)?exception:dir;
                const auto oldRoute=folders[target];
                for(size_t i=0;i<wanted.size();++i){
                    if(origins[i]!=origins[target] || folders[i]!=oldRoute)continue;
                    folders[i][key]=folder.getFullPathName();
                    checkMap[i]=true;
                }
                if(recall){
                    recall=std::make_shared<Recall>(*recall);
                    recall->sampleFolders=folders;
                    recall->userRelink=true;
                }
            }
            if(locatingBanks){
                const auto result=searchFolder(folder,*retry,wanted,ticket);
                ScopedLock lock(ui);
                if(ticket!=generation)return;
                if(result.issue!=FolderIssue::none){
                    retry->layer=result.layer;
                    retry->issue=result.issue;
                    offerRelink(*retry);
                    requested=paths;repairing=false;recallPending=false;
                    status=bankLeaf(retry->wanted[result.layer])+" / "+folderIssueText(result.issue,french);
                    return;
                }
                if(recall)recall=stageRelink(*retry,wanted);
                // Check resident banks too, so the repaired patch can reopen.
                for(size_t i=0;i<wanted.size();++i)
                    if((recall || origins[i]==origins[retry->layer]) && savedBankReference(wanted[i]))
                        checkMap[i]=true;
                requested=wanted;
            }
            if(retry && !locatingAudio){
                for(size_t i=0;i<wanted.size();++i)
                    if(wanted[i]!=retry->wanted[i] || origins[i]==origins[retry->layer])
                        located[i]=true;
            }
            std::array<int,4> order{0,1,2,3};
            // Validate the bank just picked before asking for another missing
            // layer, even if a folder search previously highlighted layer D.
            if(retry && !locatingBanks)
                std::rotate(order.begin(),order.begin()+retry->layer,order.begin()+retry->layer+1);
            for(auto index:order){
                layer=index;
                if(ticket!=generation)return;
                const bool pickedBank=retry && folder==File{} && origins[layer]==origins[retry->layer];
                bool reopen=previous[layer]!=wanted[layer] || checkMap[layer] || pickedBank || (recall && recall->verifyBank[layer]);
                if(!reopen && (recall || layer==checkLayer) && localBankReference(wanted[layer])){
                    const File sfz(wanted[layer]);
                    if(!sfz.existsAsFile())throw std::runtime_error("Missing SFZ");
                    if(sources[layer])for(const auto& [logical,opened]:*sources[layer]){
                        if(ticket!=generation)return;
                        if(sampleFile(sfz,String::fromUTF8(logical.c_str()),folders[layer]).file.getFullPathName()
                           !=String::fromUTF8(opened.c_str())){reopen=true;break;}
                    }
                }
                if(reopen)next[layer]=readBank(wanted[layer],ticket,folders[layer]);
            }
            layer=4;
            if(recall && recall->catalogue && wanted!=origins){
                recall=std::make_shared<Recall>(*recall);
                remapCatalogue(*recall->catalogue,origins,wanted);
            }
            for(;;){
                {
                    ScopedLock lock(ui);
                    if(ticket!=generation||finishLoad(wanted,next,recall,folders))return;
                }
                Thread::sleep(1);
            }
        }catch(const std::exception& e){
            ScopedLock lock(ui);
            if(ticket!=generation)return;
            requested=paths;repairing=false;recallPending=false;
            String reason=String::fromUTF8(e.what());
            const auto* sampleFailure=dynamic_cast<const SampleError*>(&e);
            if(opening==presetOpenSerial && layer<4 && savedBankReference(wanted[layer])){
                auto pending=[&](FolderIssue issue,String sample={}){
                    return Recovery{wanted,origins,recall,layer,issue,std::move(sample),
                                    recall?nullptr:std::make_shared<const FolderMaps>(folders),located};
                };
                if(sampleFailure && sampleFailure->fault!=SampleFault::unreadableSource){
                    // A valid candidate can still depend on audio from another drive.
                    // Keep all confirmed bank choices while resolving those files.
                    const bool missing=sampleFailure->fault==SampleFault::missing;
                    const auto issue=missing?FolderIssue::none:FolderIssue::invalidBank;
                    offerRelink(pending(issue,sampleFailure->ref));
                    if(missing)
                        reason=(french?String::fromUTF8("Échantillon introuvable : "):String("Missing sample: "))+sampleFailure->ref;
                }else if(reason=="Missing SFZ" && (recall || retry)){
                    offerRelink(pending(FolderIssue::none));
                }else if(locatingBanks){
                    // Reject the unreadable candidate, keeping the other bank matches.
                    auto nextTry=pending(FolderIssue::invalidBank);
                    for(size_t i=0;i<wanted.size();++i)
                        if(origins[i]==origins[layer])nextTry.wanted[i]=retry->wanted[i];
                    offerRelink(std::move(nextTry));
                }else if(retry && folder==File{} && origins[layer]==origins[retry->layer]){
                    if(retry->sample.isEmpty())retry->issue=FolderIssue::invalidBank;
                    offerRelink(*retry);
                }else if(retry){
                    offerRelink(pending(FolderIssue::invalidBank));
                }
            }
            if(french){
                if(reason=="Missing SFZ")reason=String::fromUTF8("SFZ introuvable");
                else if(reason=="SFZ exceeds 16 MB")reason=String::fromUTF8("SFZ de plus de 16 Mo");
                else if(reason.startsWith("Cannot read "))reason=String::fromUTF8("Échantillon illisible : ")+reason.substring(12);
            }
            status=reason;
            if(layer<4){
                const auto name=bankLeaf(wanted[layer]);
                status=String(french?"Couche ":"Layer ")+String::charToString('A'+layer)+" / "+name+" / "+reason;
            }
        }
    });
 }
 bool finishLoad(const Paths& wanted,std::array<Bank,4>& banks,const std::shared_ptr<Recall>& recall,FolderMaps& folders){
    const bool foldersChanged=folders!=sampleFolders;
    const bool pathsChanged=paths!=wanted;
    const bool hostRecall=recall && recall->catalogue.has_value();
    // Same-layer presets may change just a route, macro or host parameter.
    // Compare the actual saved patch outside the audio lock, including any
    // parameter snapping, so replaying the same preset can stay clean.
    const bool comparePatch=recall && !recall->userRelink && !hostRecall && !pathsChanged;
    MemoryBlock before,after;
    if(comparePatch)writeState(before,true);
    const bool replacingPending=!pendingPackSession.isEmpty();
    if(!commitLoad(wanted,banks,recall,folders))return false;
    pendingPackSession.reset();
    if(comparePatch)writeState(after,true);
    if(recall){
        currentPresetFile=hostRecall?File{}:recall->presetFile;
        savedPresetState.reset();
        if(currentPresetFile!=File{} && !recall->userRelink)writeState(savedPresetState,true);
    }
    if(recall && recall->userRelink)catalogueChangedMessage->request();
    else if(hostRecall)catalogueChangedMessage->cancel();
    else if(replacingPending || pathsChanged || foldersChanged || before!=after)catalogueChangedMessage->request();
    return true;
 }
 void apply(const Recall& state){
    const ScopedValueSetter<const float*> saving(macroSaveTarget,state.values+Character);
    macroBanks=state.macroBanks;
    settings=state.settings;pattern=state.pattern;mix=state.mix;publish();
    for(int i=0;i<Count;i++)params[i]->setValueNotifyingHost(state.values[i]);
    for(int i=0;i<2;i++)xy[i]->setValueNotifyingHost(state.xy[i]);
    for(int i=0;i<4;++i)setHostAutomationValue(i,state.automationValues[i]);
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
    switchLearn.store(-1);automationCursor.forget();articulationQueue.discard();player=MidiTools{};rack.prepare(fs);outputTap.prepare(fs);outputMeter.prepare(fs);
    keys.reset();inputMonitor.clear();switchInput.clear();inputMonitor.publishPreview();panelMidi.ensureSize(4096);
    playSampleRate.store(fs,std::memory_order_relaxed);
    resetSourceAudition();
    requestedSource.store(0);
    ioStatus.prepare(fs);
    keyboardSwitchDisplay.publish(rack);articulationDisplay.publish(rack);
    publishPlayhead();
 }
 void releaseResources()override{
    switchLearn.store(-1);articulationQueue.discard();requestedSource.store(sourceUnavailable);resetSourceAudition();
    ioStatus.reset();outputMeter.reset();rack.reset();player.clear();keys.reset();
    inputMonitor.clear();switchInput.clear();inputMonitor.publishPreview();keyboardSwitchDisplay.publish(rack);articulationDisplay.publish(rack);publishPlayhead();
 }
 void inputPedal(int channel,bool down){
    if(inputMonitor.setPedal(channel,down))
        for(auto& e:rack.part)e.pedal(inputMonitor.pedalDown());
 }
 bool dispatchInput(const MidiMessage& m,int owner){
    if(m.isNoteOn()){
        const int physical=m.getNoteNumber();
        int routed=owner==17?physical:switchMapping.authored(physical);
        int armed=-2;
        if(owner<16&&switchLearn.compare_exchange_strong(armed,physical))routed=-1;
        const int note=switchInput.down(owner,physical,routed);
        if(note>=0&&inputMonitor.press(owner,note))player.down(rack,note,m.getFloatVelocity());
    }else if(m.isNoteOff()){
        const int note=switchInput.up(owner,m.getNoteNumber());
        if(note>=0&&inputMonitor.release(owner,note))player.up(rack,note);
    }else if(m.isAllSoundOff()){
        resetSourceAudition();player.clear();rack.reset();inputMonitor.clear();switchInput.clear();
    }else if(m.isAllNotesOff()){
        switchInput.clear(owner);
        for(int note=0;note<128;++note)if(inputMonitor.release(owner,note))player.up(rack,note);
    }else if(m.isControllerOfType(64)){
        inputPedal(owner,m.getControllerValue()>=64);
    }else if(m.isControllerOfType(121)){
        inputPedal(owner,false);pitch=0;wheel=0;
        for(auto& e:rack.part){e.bend=0;e.mod=0;e.pressure=0;}
    }else if(m.isController()&&ArticulationAutomation::allowedCC(m.getControllerNumber())){
        if(owner>=16||!automation.controller(rack,articulationBankRevision,m.getControllerNumber(),m.getControllerValue()))return false;
    }else if(m.isPitchWheel()){
        const auto bend=(m.getPitchWheelValue()-8192)/8192.;
        pitch=float(bend);for(auto& e:rack.part)e.bend=bend;
    }else if(m.isControllerOfType(1)){
        const auto amount=m.getControllerValue()/127.;
        wheel=float(amount);for(auto& e:rack.part)e.mod=amount;
    }else if(m.isChannelPressure()||m.isAftertouch()){
        const auto amount=(m.isChannelPressure()?m.getChannelPressureValue():m.getAfterTouchValue())/127.;
        for(auto& e:rack.part)e.pressure=amount;
    }else return false;
    return true;
 }
 void processBlock(AudioBuffer<float>& out,MidiBuffer& midi)override{
    ScopedNoDenormals no;
    {SpinLock::ScopedTryLockType guard(control);if(guard.isLocked()){audioSettings=published;rack.mix=publishedMix;player.cfg=publishedPattern;}}
    const auto revision=macroRevision.load(std::memory_order_acquire);
    for(int i=0;i<Count;i++)audioSettings.p[i]=params[i]->convertFrom0to1(params[i]->getValue());
    // Bank switches notify the existing four host parameters individually. A block
    // which straddles those notifications keeps its previous complete macro set.
    std::atomic_thread_fence(std::memory_order_acquire);
    if((revision & 1u)!=0 || revision!=macroRevision.load(std::memory_order_relaxed))
        std::copy(lastAudioMacros.begin(),lastAudioMacros.end(),audioSettings.p+Character);
    else
        std::copy_n(audioSettings.p+Character,lastAudioMacros.size(),lastAudioMacros.begin());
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
    if(panic.exchange(false)){switchLearn.store(-1);articulationQueue.discard();resetSourceAudition();player.clear();rack.reset();keys.reset();inputMonitor.clear();switchInput.clear();}
    if(player.begin(rack,engine.sr,bpm,transport,ppq)){inputMonitor.clear();switchInput.clear();}
    for(int i=0;i<4;++i){
        const int slot=hostAutomationValue(i);
        if(automationCursor.change(i,slot))automation.select(rack,articulationBankRevision,i,slot);
    }
    ArticulationCommand command;
    for(int count=0;count<64&&articulationQueue.pop(command);++count)
        applyArticulationCommand(rack,articulationBankRevision,command);
    consumeSourceRequest();
    int pos=0,n=out.getNumSamples();
    panelMidi.clear();
    if(n>0)keys.processNextMidiBuffer(panelMidi,0,n,true);
    auto render=[&](int stop){
        stop=jlimit(pos,n,stop);
        player.advance(rack,stop-pos,[&](int size){
            rack.render(out.getWritePointer(0,pos),out.getWritePointer(1,pos),size);
            pos+=size;
        });
    };
    // At equal timestamps, keep the host events first as JUCE did when injecting
    // GUI events into the host buffer. Separate iterators preserve their origin.
    int lastMidiFrame=-1;
    auto panel=panelMidi.begin();
    const auto panelEnd=panelMidi.end();
    auto playPanel=[&]{
        const auto ev=*panel; ++panel;
        render(ev.samplePosition);
        const auto m=ev.getMessage();
        if(dispatchInput(m,m.getChannel()==2?17:16))lastMidiFrame=pos;
    };
    for(auto ev:midi){
        while(panel!=panelEnd && (*panel).samplePosition<ev.samplePosition)playPanel();
        if(ev.numBytes>3 || ev.numBytes==0 || ev.data[0]>=0xf0)continue;
        render(ev.samplePosition);
        const auto m=ev.getMessage();
        if(dispatchInput(m,m.getChannel()-1))lastMidiFrame=pos;
    }
    while(panel!=panelEnd)playPanel();
    render(n);inputMonitor.publishPreview();
    int lastAudioFrame=-1;
    if(n>0){
        const auto* left=out.getReadPointer(0);
        const auto* right=out.getReadPointer(1);
        outputTap.push(left,right,n);
        lastAudioFrame=outputMeter.push(left,right,n);
    }
    ioStatus.finishBlock(n,lastMidiFrame,lastAudioFrame);
    keyboardSwitchDisplay.publish(rack);articulationDisplay.publish(rack);
    publishPlayhead();playingStep=player.current;currentSwitch=engine.articulation;midi.clear();
 }
 static bool writePresetFile(const File& file,const MemoryBlock& block){
    if(file==File{} || file.isDirectory())return false;
    TemporaryFile temporary(file,TemporaryFile::useHiddenFile);
    {
        FileOutputStream stream(temporary.getFile());
        if(!stream.openedOk() || !stream.write(block.getData(),block.getSize()))return false;
        stream.flush();
        if(stream.getStatus().failed())return false;
    }
    return temporary.getFile().getSize()==int64(block.getSize())
        && temporary.overwriteTargetFileWithTemporary();
 }
 bool presetDirty(){
    ScopedLock guard(ui);
    if(currentPresetFile==File{} || savedPresetState.getSize()==0)return true;
    if(status=="LOADING")return false;
    MemoryBlock current;writeState(current,true);
    return current!=savedPresetState;
 }
 bool savePreset(const File& file){
    MemoryBlock block,canonical;
    int ticket;
    {
        ScopedLock guard(ui);
        if(status=="LOADING")return false;
        ticket=generation.load();
        writeState(block,true,file);
        writeState(canonical,true);
    }
    const bool saved=writePresetFile(file,block);
    ScopedLock guard(ui);
    if(ticket==generation){
        if(saved){currentPresetFile=file;savedPresetState=canonical;}
        status=saved?(french?String::fromUTF8("Preset enregistré"):String("Preset saved"))
                    :(french?String::fromUTF8("Échec de l’écriture"):String("Write failed"));
    }
    return saved;
 }
 // File I/O stays outside ui. Opening a second preset or requesting another
 // bank/session in the meantime supersedes the older file read.
 struct PresetOpen {
    File file;
    std::uint64_t serial;
    int bankGeneration;
 };
 std::uint64_t presetOpenSerial=0; // Guarded by ui.
 PresetOpen beginPresetOpen(const File& file){
    ScopedLock guard(ui);
    invalidateRelink();
    return {file,++presetOpenSerial,generation.load()};
 }
 bool presetOpenCurrent(const PresetOpen& opening)const{
    return opening.serial==presetOpenSerial && opening.bankGeneration==generation.load();
 }
 bool loadPreset(const File& file){
    const auto opening=beginPresetOpen(file);
    FileInputStream stream(file);
    const auto size=stream.openedOk()?stream.getTotalLength():0;
    MemoryBlock block;
    if(size<=0 || size>=4000000
       || stream.readIntoMemoryBlock(block,int(size))!=size_t(size)){
        ScopedLock guard(ui);
        if(presetOpenCurrent(opening) && status!="LOADING")status=french?"Preset illisible":"Cannot read preset";
        return false;
    }
    return readState(block.getData(),int(block.getSize()),true,&opening);
 }
 void getStateInformation(MemoryBlock& dest)override{writeState(dest,false);}
 void writeState(MemoryBlock& dest,bool preset,const File& presetFile={}){
    ScopedLock guard(ui);
    if(!preset && !pendingPackSession.isEmpty()){
        dest=pendingPackSession;
        return;
    }
    XmlElement x("Reborn");
    const bool portable=!factoryOnly && preset && presetFile!=File{};
    x.setAttribute("bank",paths[0]);
    if(portable)PresetPaths::writeHint(x,paths[0],presetFile);
    x.setAttribute("midi",String(pattern.serialise()));
    x.setAttribute("fr",int(french));x.setAttribute("morph",int(mix.morph));
    x.setAttribute("fxv",1);
    x.setAttribute("x",double(xy[0]->getValue()));x.setAttribute("y",double(xy[1]->getValue()));
    for(int i=0;i<4;i++){
        auto* el=x.createNewChildElement("layer");const auto& ch=mix.layer[i];
        el->setAttribute("path",paths[i]);
        if(portable)PresetPaths::writeHint(*el,paths[i],presetFile);
        for(const auto& [source,folder]:sampleFolders[i]){
            auto* route=el->createNewChildElement("sampleFolder");
            route->setAttribute("source",source);
            route->setAttribute("path",folder);
            if(portable)PresetPaths::writeHint(*route,folder,presetFile,PresetPaths::Target::sampleFolder);
        }
        for(int n=0;n<128;++n)if(switchNames[i][n].isNotEmpty()){
            auto* name=el->createNewChildElement("switchName");
            name->setAttribute("note",n);name->setAttribute("name",switchNames[i][n]);
        }
        const auto& route=automation.layers[i];
        if(route.cc!=-1)el->setAttribute("articulationCC",route.cc);
        const int automated=hostAutomationValue(i);
        if(automated!=0)el->setAttribute("articulationValue",automated);
        for(int slot=1;slot<=ArticulationAutomation::count;++slot){
            const auto target=route.slots[slot-1];
            if(!target.valid())continue;
            auto* entry=el->createNewChildElement("articulationSlot");
            entry->setAttribute("slot",slot);entry->setAttribute("domain",target.domain);entry->setAttribute("note",target.note);
            for(const auto& extra:route.extras[slot-1])if(extra.valid()){
                auto* item=entry->createNewChildElement("additional");
                item->setAttribute("domain",extra.domain);item->setAttribute("note",extra.note);
            }
        }
        el->setAttribute("low",ch.lo);el->setAttribute("high",ch.hi);
        el->setAttribute("db",double(ch.db));el->setAttribute("pan",double(ch.pan));el->setAttribute("cents",double(ch.cents));
        el->setAttribute("mute",int(ch.mute));el->setAttribute("solo",int(ch.solo));
    }
    for(int n=0;n<128;++n)if(switchMapping.target[n]!=n){
        auto* map=x.createNewChildElement("switchMap");map->setAttribute("from",n);map->setAttribute("to",switchMapping.target[n]);
    }
    if(!preset){
    for(const auto& path:library)if(!includedSound(path))x.createNewChildElement("file")->setAttribute("path",path);
    for(auto path:favs)x.createNewChildElement("fav")->setAttribute("path",path);
    }
    for(int i=0;i<Count;i++){
        const auto value=macroSaveTarget && i>=Character && i<=Texture ? macroSaveTarget[i-Character]
                                                                        : params[i]->getValue();
        x.setAttribute("p"+String(i),double(value));
    }
    if(macroBanks.hasAlternate){
        auto* banks=x.createNewChildElement("macroBanks");
        banks->setAttribute("active",macroBanks.active==0?"A":"B");
        for(int id=Character;id<=Texture;++id)
            banks->setAttribute(specs[id].name,double(macroBanks.inactive[id-Character]));
    }
    auto& s=settings;
    std::ostringstream o;
    o<<s.filter<<' '<<s.shape<<' '<<s.curve<<' '<<s.voices<<' '<<s.mode<<' '<<s.legato<<' '<<s.loop<<' '<<s.reverse<<' '<<s.mute<<' '<<s.routes;
    for(int i=0;i<FxCount;i++)o<<' '<<s.order[i]<<' '<<s.fx[s.order[i]];
    for(auto r:s.route)o<<' '<<r.src<<' '<<r.dst<<' '<<r.amount<<' '<<r.active;
    x.setAttribute("options",String(o.str()));copyXmlToBinary(x,dest);
 }
 void setStateInformation(const void* data,int bytes)override{readState(data,bytes,false);}
 bool readState(const void* data,int bytes,bool preset,const PresetOpen* opening=nullptr){
    ScopedLock lock(ui);
    if(opening && !presetOpenCurrent(*opening))return false;
    if(!opening)++presetOpenSerial;
    invalidateRelink();
    if(status!="LOADING")status=preset?"Invalid preset":"Invalid session";
    auto x=getXmlFromBinary(data,bytes);if(!x||!x->hasTagName("Reborn"))return false;
    Settings s;std::istringstream in(x->getStringAttribute("options").toStdString());
    in>>s.filter>>s.shape>>s.curve>>s.voices>>s.mode>>s.legato>>s.loop>>s.reverse>>s.mute>>s.routes;
    const bool extended=x->getIntAttribute("fxv",0)>=1;
    const int count=extended?FxCount:3;
    bool seen[FxCount]{};
    for(int i=0;i<count;i++){
        int id=0;bool enabled=false;in>>id>>enabled;
        if(!in||!isPositiveAndBelow(id,extended?FxCount:3)||seen[id])return false;
        s.order[i]=id;if(extended)s.fx[id]=enabled;else s.fx[i]=enabled;seen[id]=true;
    }
    for(auto& r:s.route){
        in>>r.src>>r.dst>>r.amount>>r.active;
        if(!isPositiveAndBelow(r.src,4)||!isPositiveAndBelow(r.dst,5)||r.amount < -100||r.amount>100)return false;
    }
    if(!in||!isPositiveAndBelow(s.routes,5)||s.voices<1||s.voices>64||!isPositiveAndBelow(s.filter,4)||!isPositiveAndBelow(s.curve,4)||!isPositiveAndBelow(s.shape,4)||!isPositiveAndBelow(s.mode,3))return false;
    auto state=std::make_shared<Recall>();state->settings=s;
    if(preset && opening)state->presetFile=opening->file;
    if(x->hasAttribute("midi")&&!state->pattern.parse(x->getStringAttribute("midi").toStdString()))return false;
    auto bounded=[](double v,double lo,double hi){return float(std::isfinite(v)?jlimit(lo,hi,v):lo);};
    for(int i=0;i<Count;i++)
        state->values[i]=bounded(x->getDoubleAttribute("p"+String(i),params[i]->getDefaultValue()),0,1);
    if(const auto* banks=x->getChildByName("macroBanks")){
        const auto active=banks->getStringAttribute("active");
        if(active!="A" && active!="B")return false;
        state->macroBanks.active=(active=="B"?1:0);
        state->macroBanks.hasAlternate=true;
        for(int id=Character;id<=Texture;++id){
            const auto v=banks->getDoubleAttribute(specs[id].name,-1.);
            if(!std::isfinite(v) || v<0 || v>1)return false;
            state->macroBanks.inactive[id-Character]=float(v);
        }
    }
    state->french=x->getBoolAttribute("fr",true);
    state->mix.morph=x->getBoolAttribute("morph");
    state->xy[0]=bounded(x->getDoubleAttribute("x",.5),0,1);
    state->xy[1]=bounded(x->getDoubleAttribute("y",.5),0,1);
    Paths wanted{x->getStringAttribute("bank")};
    // A logical expansion ID can outlive a local installation. It may be
    // retained by the host but only an installed ID may reach the bank loader.
    const auto fixedReference=[&](const XmlElement& node,const String& id){
        if(!factoryOnly)return true;
        bool valid=id.isEmpty() || includedSound(id);
        #if REBORN_FACTORY_ONLY
        valid=valid || ExpansionContent::isBankId(id);
        #endif
        if(valid && !node.hasAttribute("relativePath") && !node.getChildByName("sampleFolder"))return true;
        if(status!="LOADING")status=french?String::fromUTF8("Cette banque ne fait pas partie du catalogue.")
                                        :String("This bank is outside the instrument catalogue.");
        return false;
    };
    if(!fixedReference(*x,wanted[0]))return false;
    std::array<const XmlElement*,4> references{x.get()};
    const auto readSampleFolders=[&](int layer,const XmlElement& node,const File& presetFile){
        for(const auto* route:node.getChildIterator()){
            if(!route->hasTagName("sampleFolder") || !route->hasAttribute("source"))continue;
            const auto folder=PresetPaths::resolve(*route,route->getStringAttribute("path"),presetFile,
                                                   PresetPaths::Target::sampleFolder);
            if(folder && PresetPaths::savedAbsoluteFolder(*folder))
                state->sampleFolders[layer][route->getStringAttribute("source")]=*folder;
        }
    };
    int index=0;
    if(!preset)state->catalogue.emplace();
    for(auto* c:x->getChildIterator()){
        auto path=c->getStringAttribute("path");
        if(!preset&&c->hasTagName("fav"))state->catalogue->stars.addIfNotAlreadyThere(path);
        if(!preset&&c->hasTagName("file")&&savedBankReference(path))state->catalogue->files.addIfNotAlreadyThere(path);
        if(c->hasTagName("switchMap")){
            const int from=c->getIntAttribute("from",-1),to=c->getIntAttribute("to",-1);
            if(KeyswitchMapping::valid(from)&&KeyswitchMapping::valid(to))state->switchMapping.target[from]=to;
        }
        if(!c->hasTagName("layer"))continue;
        if(index>=4)return false;
        references[index]=c;
        if(!fixedReference(*c,path))return false;
        wanted[index]=path;
        if(!opening && savedBankReference(path))readSampleFolders(index,*c,{});
        for(auto* name:c->getChildIterator())if(name->hasTagName("switchName")){
            const int n=name->getIntAttribute("note",-1);
            if(KeyswitchMapping::valid(n))state->switchNames[index][n]=name->getStringAttribute("name").trim().substring(0,64);
        }
        auto strictInt=[](const XmlElement& element,const char* name,int fallback){
            return articulationInteger(element.getStringAttribute(name).toStdString(),fallback);
        };
        state->automation.configureCC(index,strictInt(*c,"articulationCC",-1));
        const int value=strictInt(*c,"articulationValue",0);
        state->automationValues[index]=ArticulationAutomation::validSlot(value)?value:0;
        std::bitset<ArticulationAutomation::count> seenSlots;
        auto& route=state->automation.layers[index];
        for(auto* entry:c->getChildIterator())if(entry->hasTagName("articulationSlot")){
            const int slot=strictInt(*entry,"slot",0);
            if(!ArticulationAutomation::validSlot(slot))continue;
            const int domain=strictInt(*entry,"domain",-2),note=strictInt(*entry,"note",-1);
            // Any duplicate row invalidates this slot, even if a later row is valid.
            bool valid=!seenSlots.test(slot-1)&&domain>=-1&&domain<maxSwitchDomains&&note>=0&&note<128;
            seenSlots.set(slot-1);
            route.slots[slot-1]={};route.extras[slot-1]={};
            if(valid){
                route.slots[slot-1]={domain,note};
                for(auto* item:entry->getChildIterator()){
                    if(!item->hasTagName("additional")){valid=false;break;}
                    const ArticulationSlot target{strictInt(*item,"domain",-2),strictInt(*item,"note",-1)};
                    const int before=route.targetCount(slot);
                    if(!route.add(slot,target)||route.targetCount(slot)!=before+1){valid=false;break;}
                }
            }
            if(!valid){route.slots[slot-1]={};route.extras[slot-1]={};}
        }
        auto& ch=state->mix.layer[index++];
        ch.lo=jlimit(0,127,c->getIntAttribute("low"));
        ch.hi=jlimit(ch.lo,127,c->getIntAttribute("high",127));
        ch.db=bounded(c->getDoubleAttribute("db"),-60,12);
        ch.pan=bounded(c->getDoubleAttribute("pan"),-100,100);
        ch.cents=bounded(c->getDoubleAttribute("cents"),-2400,2400);
        ch.mute=c->getBoolAttribute("mute");ch.solo=c->getBoolAttribute("solo");
    }
    if(index!=0 && index!=4)return false;
    int missingLayer=-1;
    if(opening && !factoryOnly){
        const auto resident=paths;
        // A preset and its banks can live on a removable or network volume.
        // Resolve its references without blocking the editor or host state reads.
        ScopedUnlock allowStateReads(ui);
        for(int i=0;i<std::max(1,index);++i){
            const auto candidate=PresetPaths::resolve(*references[i],wanted[i],opening->file);
            if(!candidate)return false;
            wanted[i]=*candidate;
            const auto& path=wanted[i];
            if(path.isEmpty() || names.contains(path))continue;
            if(!path.endsWithIgnoreCase(".sfz"))return false;
            readSampleFolders(i,*references[i],opening->file);
            // Changed banks are opened by the load worker. An unchanged bank
            // would be reused from RAM, even if its file has disappeared.
            if(missingLayer<0 && (!PresetPaths::nativeAbsoluteSfz(path) || (path==resident[i] && !File(path).existsAsFile()))){
                missingLayer=i;
            }
        }
    }
    if(opening && !presetOpenCurrent(*opening))return false;
    if(wanted[0].isEmpty())return false;
    #if REBORN_FACTORY_ONLY
    // All four layer references and their path hints have now been validated.
    for(const auto& ref:wanted){
        if(!ExpansionContent::isBankId(ref) || ExpansionContent::contains(ref))continue;
        if(!preset){
            // Preserve only normal customer-session children. Installed files
            // are always rediscovered by the player, never restored from XML.
            x->setAttribute("bank",wanted[0]);
            for(auto* child=x->getFirstChildElement();child!=nullptr;){
                auto* next=child->getNextElement();
                if(child->hasTagName("layer") || child->hasTagName("macroBanks")){
                    child->deleteAllChildElements();
                }else{
                    x->removeChildElement(child,true);
                }
                child=next;
            }
            for(const auto& star:state->catalogue->stars)
                if(includedSound(star) || ExpansionContent::isBankId(star))
                    x->createNewChildElement("fav")->setAttribute("path",star);
            copyXmlToBinary(*x,pendingPackSession);
            ++generation;
            requested=paths;
            recallPending=false;
            repairing=false;
        }
        const auto pack=ref.substring(5).upToFirstOccurrenceOf("/",false,false);
        if(!preset || status!="LOADING")
            status=french ? String::fromUTF8("Installez ou mettez à jour la bibliothèque ")+pack+String::fromUTF8(", puis relancez votre station audio.")
                          : "Install or update library "+pack+", then restart your audio host.";
        return false;
    }
    #endif
    for(const auto& path:wanted){
        if(path.isEmpty())continue;
        if(!includedSound(path)&&!savedBankReference(path))return false;
        if(!preset)state->catalogue->files.addIfNotAlreadyThere(path);
    }
    if(!preset){
        auto& catalogue=*state->catalogue;
        for(int i=catalogue.files.size();--i>=names.size();){
            const auto& path=catalogue.files[i];
            if(!includedSound(path) && !localBankReference(path) && std::find(wanted.begin(),wanted.end(),path)==wanted.end())
                catalogue.files.remove(i);
        }
        for(int i=catalogue.stars.size();--i>=0;)
            if(!catalogue.files.contains(catalogue.stars[i]))catalogue.stars.remove(i);
    }
    if(missingLayer>=0){
        ++generation;requested=paths;recallPending=false;
        offerRelink({wanted,wanted,state,missingLayer});
        status=String(french?"Couche ":"Layer ")+String::charToString('A'+missingLayer)+" / "
              +bankLeaf(wanted[missingLayer])+" / "+(french?"SFZ introuvable":"Missing SFZ");
        return false;
    }
    loadSet(wanted,state);
    return true;
 }
 bool hasEditor()const override{return true;}
 AudioProcessorEditor* createEditor()override;
};
#include "Editor.h"
AudioProcessorEditor* Plugin::createEditor(){return new Editor(*this);}
}
AudioProcessor* JUCE_CALLTYPE createPluginFilter(){return new reborn::Plugin();}

