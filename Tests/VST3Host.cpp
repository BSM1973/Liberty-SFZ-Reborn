#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace juce;
constexpr double sampleRate=48000;
constexpr int blockSize=256;

void require(bool ok,const String& message){
    if(!ok)throw std::runtime_error(message.toStdString());
}

MemoryBlock capture(AudioPluginInstance& instance){
    MemoryBlock state;
    instance.getStateInformation(state);
    require(!state.isEmpty(),"The hosted VST3 returned empty state");
    return state;
}

// This is JUCE's host-side envelope. Only the initial fixture is edited.
// All subsequent captures and restores pass the complete host state unchanged.
std::unique_ptr<XmlElement> processorState(const XmlElement& host){
    auto* component=host.getChildByName("IComponent");
    MemoryBlock chunk;
    require(component && chunk.fromBase64Encoding(component->getAllSubText()),"Missing VST3 component state");
    auto xml=AudioProcessor::getXmlFromBinary(chunk.getData(),int(chunk.getSize()));
    require(xml && xml->hasTagName("Reborn"),"Unrecognised instrument state");
    return xml;
}

std::unique_ptr<XmlElement> hostState(AudioPluginInstance& instance){
    const auto data=capture(instance);
    auto xml=AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize()));
    require(xml && xml->hasTagName("VST3PluginState"),"Unrecognised VST3 host state");
    return xml;
}

MemoryBlock sessionWithBank(AudioPluginInstance& instance,const String& bank,bool articulationFixture=false){
    auto host=hostState(instance);
    auto patch=processorState(*host);
    patch->setAttribute("bank",bank);
    auto* layer=patch->getChildByName("layer");
    require(layer!=nullptr,"Missing layer A");
    layer->setAttribute("path",bank);
    if(articulationFixture){
        layer->deleteAllChildElementsWithTagName("articulationSlot");
        layer->setAttribute("articulationCC",22);
        layer->setAttribute("articulationValue",0);
        for(int slot:{1,16}){
            auto* entry=layer->createNewChildElement("articulationSlot");
            entry->setAttribute("slot",slot);
            entry->setAttribute("domain",0);
            entry->setAttribute("note",slot==1?36:38);
        }
    }
    MemoryBlock component,state;
    AudioProcessor::copyXmlToBinary(*patch,component);
    auto* node=host->getChildByName("IComponent");
    node->deleteAllChildElements();
    node->addTextElement(component.toBase64Encoding());
    AudioProcessor::copyXmlToBinary(*host,state);
    return state;
}

void restoreAndWait(AudioPluginInstance& instance,const MemoryBlock& state,const String& bank){
    instance.setStateInformation(state.getData(),int(state.getSize()));
    const auto deadline=Time::getMillisecondCounterHiRes()+10000.0;
    do{
        if(processorState(*hostState(instance))->getStringAttribute("bank")==bank)return;
        Thread::sleep(10);
    }while(Time::getMillisecondCounterHiRes()<deadline);
    throw std::runtime_error("The VST3 did not recall the selected SFZ");
}

std::unique_ptr<AudioPluginInstance> open(VST3PluginFormat& vst3,const PluginDescription& desc){
    String error;
    auto instance=vst3.createInstanceFromDescription(desc,sampleRate,blockSize,error);
    require(instance!=nullptr,"Cannot open the VST3: "+error);
    require(instance->acceptsMidi() && instance->getTotalNumInputChannels()==0
            && instance->getTotalNumOutputChannels()==2,"Expected a stereo MIDI instrument");
    instance->setNonRealtime(true);
    instance->prepareToPlay(sampleRate,blockSize);
    return instance;
}

float play(AudioPluginInstance& instance,int note){
    float peak=0;
    AudioBuffer<float> audio(2,blockSize);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1,note,0.85f),0);
    for(int block=0;block<24;++block){
        audio.clear();
        instance.processBlock(audio,midi);
        midi.clear();
        for(int ch=0;ch<audio.getNumChannels();++ch){
            for(int i=0;i<blockSize;++i){
                const auto sample=audio.getSample(ch,i);
                require(std::isfinite(sample),"Non-finite audio from the VST3");
                peak=jmax(peak,std::abs(sample));
            }
        }
    }
    return peak;
}

enum class Input { soft,physical,cc,parameter };
std::vector<float> renderArticulation(AudioPluginInstance& instance,Input input){
    if(input==Input::parameter){
        AudioProcessorParameter* selector=nullptr;
        for(auto* p:instance.getParameters())if(p->getName(64)=="Articulation A"){selector=p;break;}
        require(selector!=nullptr,"Missing host automation parameter Articulation A");
        selector->setValueNotifyingHost(1.0f); // slot 16 (0–16)
    }
    MidiBuffer midi;
    if(input==Input::physical){
        midi.addEvent(MidiMessage::noteOn(1,38,0.8f),32);
        midi.addEvent(MidiMessage::noteOff(1,38),48);
    }else if(input==Input::cc){
        midi.addEvent(MidiMessage::controllerEvent(1,22,16),32);
    }else if(input==Input::soft){
        midi.addEvent(MidiMessage::controllerEvent(1,22,1),32);
    }
    midi.addEvent(MidiMessage::noteOn(1,60,0.85f),64);
    AudioBuffer<float> audio(2,blockSize);
    std::vector<float> result;
    for(int block=0;block<24;++block){
        audio.clear();instance.processBlock(audio,midi);midi.clear();
        for(int ch=0;ch<2;++ch)for(int i=0;i<blockSize;++i){
            const auto v=audio.getSample(ch,i);
            require(std::isfinite(v),"Non-finite articulation audio");
            if(block==0&&i<64)require(std::abs(v)<1e-7f,"A control produced audio before the musical note");
            result.push_back(v);
        }
    }
    return result;
}
double distance(const std::vector<float>& a,const std::vector<float>& b){
    require(a.size()==b.size()&&!a.empty(),"Invalid render lengths");
    double total=0;
    for(size_t i=0;i<a.size();++i){const double d=double(a[i])-b[i];total+=d*d;}
    return std::sqrt(total/a.size());
}
void checkNativeArticulationRoutes(VST3PluginFormat& vst3,const PluginDescription& desc,const String& bank){
    MemoryBlock saved;
    {
        auto instrument=open(vst3,desc);
        restoreAndWait(*instrument,sessionWithBank(*instrument,bank,true),bank);
        saved=capture(*instrument);
        auto state=processorState(*hostState(*instrument));
        auto* layer=state->getChildByName("layer");
        require(layer&&layer->getIntAttribute("articulationCC")==22,"CC route not recalled");
        int count=0;
        for(auto* entry:layer->getChildIterator())if(entry->hasTagName("articulationSlot"))++count;
        require(count==2,"Sparse slots not recalled");
        instrument->releaseResources();
    }
    auto render=[&](Input input){
        auto fresh=open(vst3,desc);
        restoreAndWait(*fresh,saved,bank);
        auto audio=renderArticulation(*fresh,input);
        fresh->releaseResources();
        return audio;
    };
    const auto soft=render(Input::soft),physical=render(Input::physical),cc=render(Input::cc);
    const auto parameter=render(Input::parameter);
    require(distance(soft,physical)>1e-4,"Soft and Bright are not audibly distinct");
    require(distance(physical,cc)<1e-5,"Physical and CC articulation renders differ");
    require(distance(physical,parameter)<1e-5,"Physical and host parameter articulation renders differ");
    std::cout<<"VST3 fresh-session sparse-slot CC and host parameter audio equivalence passed\n";
}

void checkArticulations(AudioPluginInstance& instance){
    // The distributed Articulations.sfz maps C3–C6 with a default Soft articulation.
    require(play(instance,21)<1.0e-7f,"A note outside the mapped range produced audio");
    require(play(instance,60)>1.0e-4f,"Mapped note 60 produced no audio");
}
}

#if JUCE_WINDOWS
int wmain(int argc,wchar_t** argv){
    const auto arg=[&](int i){return juce::String(argv[i]);};
#else
int main(int argc,char** argv){
    const auto arg=[&](int i){return juce::String::fromUTF8(argv[i]);};
#endif
    try{
        const bool catalogueSmoke=argc==5 && arg(4)=="--catalogue-smoke";
        require(argc==3 || argc==4 || catalogueSmoke,"Expected VST3 bundle, bank reference and optional external example");
        ScopedJuceInitialiser_GUI gui;
        const File bundle(arg(1));
        const String bank=arg(2);
        const bool customer=argc>=4;
        const File external(arg(customer?3:2));
        require(bundle.isDirectory() && external.existsAsFile(),"Missing VST3 bundle or example SFZ");
        VST3PluginFormat vst3;
        OwnedArray<PluginDescription> types;
        vst3.findAllTypesForFile(types,bundle.getFullPathName());
        require(types.size()==1 && types[0]->isInstrument && types[0]->name=="Liberty SFZ Reborn",
                "The VST3 scanner did not find Liberty SFZ Reborn as an instrument");
        MemoryBlock saved;
        {
            auto instance=open(vst3,*types[0]);
            restoreAndWait(*instance,sessionWithBank(*instance,bank),bank);
            if(!catalogueSmoke)checkArticulations(*instance);
            if(customer){
                // Exercise the same state entry point that a DAW uses for a session
                // authored with the open SFZ player. The factory patch must survive.
                const auto externalState=sessionWithBank(*instance,external.getFullPathName());
                instance->setStateInformation(externalState.getData(),int(externalState.getSize()));
                for(int attempt=0;attempt<25;++attempt){
                    require(processorState(*hostState(*instance))->getStringAttribute("bank")==bank,
                            "The customer VST3 accepted an external SFZ");
                    Thread::sleep(20);
                }
            }
            saved=capture(*instance);
            instance->releaseResources();
        }
        auto restored=open(vst3,*types[0]);
        restoreAndWait(*restored,saved,bank);
        if(!catalogueSmoke)checkArticulations(*restored);
        restored->releaseResources();
        restored.reset();
        if(bank.endsWith("Articulations.sfz")&&!catalogueSmoke)checkNativeArticulationRoutes(vst3,*types[0],bank);
        std::cout<<"VST3 scan and fresh-instance SFZ session recall passed\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
