#pragma once

namespace reborn {
static bool macroRecall() {
    auto source=std::make_unique<Plugin>();
    auto& p=*source;
    using Values=std::array<int,4>;
    const Values a{9,27,42,18}, b{92,61,83,96};
    auto matches=[](Plugin& proc,const Values& expected) {
        for(int id=Character;id<=Texture;++id){
            auto* param=proc.params[id];
            if(roundToInt(param->convertFrom0to1(param->getValue()))!=expected[id-Character])return false;
        }
        return true;
    };
    auto automate=[&](const Values& values) {
        for(int id=Character;id<=Texture;++id){
            auto* param=p.params[id];
            param->setValue(param->convertTo0to1(float(values[id-Character])));
        }
    };
    // Render the same factory note from an identical transport and filter state.
    auto audition=[&] {
        p.prepareToPlay(48000,256);
        std::vector<float> result;
        AudioBuffer<float> audio(2,256);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1,60,.85f),0);
        for(int i=0;i<16;++i){
            p.processBlock(audio,midi);
            for(int ch=0;ch<2;++ch)
                result.insert(result.end(),audio.getReadPointer(ch),audio.getReadPointer(ch)+256);
        }
        p.releaseResources();
        return result;
    };
    auto peakDifference=[](const std::vector<float>& left,const std::vector<float>& right){
        float delta=0;
        for(size_t i=0;i<left.size();++i)delta=std::max(delta,std::abs(left[i]-right[i]));
        return delta;
    };
    auto* cutoff=p.params[Cutoff];
    cutoff->setValue(cutoff->convertTo0to1(900.f));
    const float savedCutoff=cutoff->getValue();
    p.french=false;
    p.settings.routes=0;
    std::fill_n(p.settings.fx,FxCount,false);
    p.publish();
    automate(a);
    const auto soundA=audition();
    struct HostChanges final : AudioProcessorListener {
        int dirty=0;
        void audioProcessorParameterChanged(AudioProcessor*,int,float) override {}
        void audioProcessorChanged(AudioProcessor*,const ChangeDetails& changes) override {
            if(changes.nonParameterStateChanged)++dirty;
        }
    } host;
    p.addListener(&host);
    p.selectMacroBank(1);
    p.selectMacroBank(1);
    p.removeListener(&host);
    UI_EXPECT(host.dirty==1 && p.macroBanks.active==1 && matches(p,a));
    automate(b);
    const auto soundB=audition();
    UI_EXPECT(peakDifference(soundA,soundB)>.01f);
    MemoryBlock preset,session;
    p.writeState(preset,true);
    // Sample the precise boundary where the first host parameter notification
    // has fired and the remaining parameters are still being updated.
    struct SwitchObserver final : AudioProcessorParameter::Listener {
        explicit SwitchObserver(Plugin& owner) : proc(owner) {}
        Plugin& proc;
        AudioBuffer<float> audio{2,256};
        MidiBuffer midi;
        MemoryBlock saved;
        Values blockValues{};
        void parameterGestureChanged(int,bool) override {}
        void parameterValueChanged(int,float) override {
            proc.getStateInformation(saved);
            proc.processBlock(audio,midi);
            for(int id=Character;id<=Texture;++id)
                blockValues[id-Character]=roundToInt(proc.audioSettings.p[id]);
        }
    } observer(p);
    p.prepareToPlay(48000,256);
    p.processBlock(observer.audio,observer.midi);
    p.params[Character]->addListener(&observer);
    p.selectMacroBank(0);
    p.params[Character]->removeListener(&observer);
    UI_EXPECT(observer.blockValues==b);
    p.processBlock(observer.audio,observer.midi);
    for(int id=Character;id<=Texture;++id)
        UI_EXPECT(roundToInt(p.audioSettings.p[id])==a[id-Character]);
    p.releaseResources();
    UI_EXPECT(matches(p,a) && cutoff->getValue()==savedCutoff);
    UI_EXPECT(peakDifference(soundA,audition())<.00001f);
    p.getStateInformation(session);
    UI_EXPECT(observer.saved==session);

    auto destination=std::make_unique<Plugin>();
    auto& recalled=*destination;
    recalled.readState(preset.getData(),int(preset.getSize()),true);
    UI_EXPECT(waitLoad(recalled) && recalled.macroBanks.active==1 && recalled.french && matches(recalled,b));
    recalled.selectMacroBank(0);
    UI_EXPECT(matches(recalled,a));
    recalled.setStateInformation(session.getData(),int(session.getSize()));
    UI_EXPECT(waitLoad(recalled) && recalled.macroBanks.active==0 && !recalled.french && matches(recalled,a));
    recalled.selectMacroBank(1);
    UI_EXPECT(matches(recalled,b) && recalled.params[Cutoff]->getValue()==savedCutoff);

    // A failed asynchronous load must preserve both snapshots, including which is live.
    auto failed=AudioProcessor::getXmlFromBinary(session.getData(),int(session.getSize()));
    UI_EXPECT(failed && failed->getChildByName("layer"));
    const auto absent=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("Absent macro recall bank",".sfz",false);
    failed->getChildByName("layer")->setAttribute("path",absent.getFullPathName());
    MemoryBlock data;
    AudioProcessor::copyXmlToBinary(*failed,data);
    recalled.setStateInformation(data.getData(),int(data.getSize()));
    UI_EXPECT(!waitLoad(recalled) && recalled.macroBanks.active==1 && matches(recalled,b));
    recalled.selectMacroBank(0);
    UI_EXPECT(matches(recalled,a));

    // Before version 0.7.8, pN was the sole source of all four macro values.
    auto legacy=AudioProcessor::getXmlFromBinary(preset.getData(),int(preset.getSize()));
    UI_EXPECT(legacy && legacy->getChildByName("macroBanks"));
    legacy->deleteAllChildElementsWithTagName("macroBanks");
    AudioProcessor::copyXmlToBinary(*legacy,data);
    recalled.readState(data.getData(),int(data.getSize()),true);
    UI_EXPECT(waitLoad(recalled) && recalled.macroBanks.active==0 && !recalled.macroBanks.hasAlternate && matches(recalled,b));
    auto* motion=recalled.params[Motion];
    motion->setValue(motion->convertTo0to1(38.f));
    Values edited=b;
    edited[Motion-Character]=38;
    recalled.selectMacroBank(1);
    UI_EXPECT(matches(recalled,edited));
    return true;
}
}
