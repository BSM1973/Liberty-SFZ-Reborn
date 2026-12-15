#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>
#include <iostream>
#include <stdexcept>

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

MemoryBlock sessionWithBank(AudioPluginInstance& instance,const String& bank){
    auto host=hostState(instance);
    auto patch=processorState(*host);
    patch->setAttribute("bank",bank);
    auto* layer=patch->getChildByName("layer");
    require(layer!=nullptr,"Missing layer A");
    layer->setAttribute("path",bank);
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
        std::cout<<"VST3 scan and fresh-instance SFZ session recall passed\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
