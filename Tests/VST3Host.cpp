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

MemoryBlock sessionWithBank(AudioPluginInstance& instance,const File& bank){
    auto host=hostState(instance);
    auto patch=processorState(*host);
    patch->setAttribute("bank",bank.getFullPathName());
    auto* layer=patch->getChildByName("layer");
    require(layer!=nullptr,"Missing layer A");
    layer->setAttribute("path",bank.getFullPathName());
    MemoryBlock component,state;
    AudioProcessor::copyXmlToBinary(*patch,component);
    auto* node=host->getChildByName("IComponent");
    node->deleteAllChildElements();
    node->addTextElement(component.toBase64Encoding());
    AudioProcessor::copyXmlToBinary(*host,state);
    return state;
}

void restoreAndWait(AudioPluginInstance& instance,const MemoryBlock& state,const File& bank){
    instance.setStateInformation(state.getData(),int(state.getSize()));
    const auto deadline=Time::getMillisecondCounterHiRes()+10000.0;
    do{
        if(processorState(*hostState(instance))->getStringAttribute("bank")==bank.getFullPathName())return;
        Thread::sleep(10);
    }while(Time::getMillisecondCounterHiRes()<deadline);
    throw std::runtime_error("The VST3 did not recall the external SFZ");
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

int main(int argc,char** argv){
    try{
        require(argc==3,"Expected VST3 bundle and example SFZ paths");
        ScopedJuceInitialiser_GUI gui;
        const File bundle(String::fromUTF8(argv[1])),bank(String::fromUTF8(argv[2]));
        require(bundle.isDirectory() && bank.existsAsFile(),"Missing VST3 bundle or example SFZ");
        VST3PluginFormat vst3;
        OwnedArray<PluginDescription> types;
        vst3.findAllTypesForFile(types,bundle.getFullPathName());
        require(types.size()==1 && types[0]->isInstrument && types[0]->name=="Liberty SFZ Reborn",
                "The VST3 scanner did not find Liberty SFZ Reborn as an instrument");
        MemoryBlock saved;
        {
            auto instance=open(vst3,*types[0]);
            restoreAndWait(*instance,sessionWithBank(*instance,bank),bank);
            checkArticulations(*instance);
            saved=capture(*instance);
            instance->releaseResources();
        }
        auto restored=open(vst3,*types[0]);
        restoreAndWait(*restored,saved,bank);
        checkArticulations(*restored);
        restored->releaseResources();
        std::cout<<"VST3 scan, stereo MIDI rendering and fresh-instance SFZ session recall passed\n";
        return 0;
    }catch(const std::exception& e){
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
