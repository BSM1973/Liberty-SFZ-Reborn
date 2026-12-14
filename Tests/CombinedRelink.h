#pragma once

namespace reborn {
bool EditorTest::combinedRelink(const File& examples) {
    const auto root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const auto oldKeys=root.getChildFile("Old/Keys/Keys.sfz");
    const auto oldBells=root.getChildFile("Old/Bells/Bells.sfz");
    const auto pad=root.getChildFile("Existing/Pad.sfz");
    const auto folder=root.getChildFile("Found");
    const auto keys=folder.getChildFile("Manual/Renamed keys.sfz");
    const auto matchingKeys=folder.getChildFile("Keys/Keys.sfz");
    const auto bells=folder.getChildFile("Percussion/Bells.sfz");
    const auto audio=root.getChildFile("Audio");
    const auto keyAudio=audio.getChildFile("Keys"),padAudio=audio.getChildFile("Pad"),bellAudio=audio.getChildFile("Bells");
    const auto originalPreset=root.getChildFile("Stage.reborn");
    auto makeBank=[&](const File& file,int note,const char* wave){
        const auto takes=file.getSiblingFile("Takes");
        return takes.createDirectory().wasOk()
            && examples.getChildFile(wave).copyFileTo(takes.getChildFile("Note.wav"))
            && file.replaceWithText("<region> key="+String(note)+" sample=Takes/Note.wav");
    };
    UI_EXPECT(makeBank(oldKeys,60,"Soft.wav") && makeBank(pad,64,"Bright.wav") && makeBank(oldBells,67,"Soft.wav"));
    MemoryBlock session;
    std::array<std::vector<float>,4> pcm;
    {
        auto source=std::make_unique<Plugin>();
        source->addReferences({pad.getFullPathName(),oldBells.getFullPathName(),oldKeys.getFullPathName()});
        source->loadSet({oldKeys.getFullPathName(),oldKeys.getFullPathName(),pad.getFullPathName(),oldBells.getFullPathName()},{});
        UI_EXPECT(waitLoad(*source));
        for(size_t i=0;i<pcm.size();++i)pcm[i]=source->rack.part[i].bank.samples.at(0).l;
        UI_EXPECT(!pcm[0].empty() && pcm[0]!=pcm[2]);
        source->favs={oldKeys.getFullPathName(),pad.getFullPathName()};
        source->mix.layer[1].pan=-28;
        source->getStateInformation(session);
        UI_EXPECT(source->savePreset(originalPreset));
    }
    for(const auto& file:{keys,matchingKeys,bells})UI_EXPECT(file.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(audio.createDirectory().wasOk() && oldKeys.moveFileTo(keys) && keys.copyFileTo(matchingKeys));
    UI_EXPECT(oldBells.moveFileTo(bells) && oldKeys.getSiblingFile("Takes").moveFileTo(keyAudio));
    UI_EXPECT(pad.getSiblingFile("Takes").moveFileTo(padAudio) && oldBells.getSiblingFile("Takes").moveFileTo(bellAudio));

    struct Host final: AudioProcessorListener {
        std::atomic<int> changes{0};
        void audioProcessorParameterChanged(AudioProcessor*,int,float) override {}
        void audioProcessorChanged(AudioProcessor*,const ChangeDetails& details) override {
            if(details.nonParameterStateChanged)++changes;
        }
        int take(){
            MessageManager::getInstance()->runDispatchLoopUntil(25);
            return changes.exchange(0);
        }
    };
    const auto play=[](Plugin& p,int note){
        AudioBuffer<float> out(2,256);
        MidiBuffer midi;
        if(note>=0)midi.addEvent(MidiMessage::noteOn(1,note,.85f),0);
        p.processBlock(out,midi);
        return out.getMagnitude(0,256);
    };
    for(bool diskPreset:{false,true}){
        auto owner=std::make_unique<Plugin>();
        auto& p=*owner;
        p.prepareToPlay(44100,256);
        p.setNonRealtime(true);
        p.favs={names[3]};
        UI_EXPECT(play(p,60)>.0001f);
        const auto priorPaths=p.paths;
        MemoryBlock before;
        p.getStateInformation(before);
        Host host;
        host.take();
        p.addListener(&host);
        const ScopeGuard detach{[&]{p.removeListener(&host);}};
        const auto stillLive=[&]{
            MemoryBlock now;
            p.getStateInformation(now);
            return p.paths==priorPaths && now==before && host.take()==0 && p.engine.notes[60].down && play(p,-1)>.0001f;
        };
        if(diskPreset)p.loadPreset(originalPreset);
        else p.setStateInformation(session.getData(),int(session.getSize()));
        UI_EXPECT(!waitLoad(p) && stillLive());
        auto missing=p.getRelinkRequest();
        UI_EXPECT(missing && missing->layer==0 && missing->sample.isEmpty());
        const auto finalKeys=diskPreset?matchingKeys:keys;
        if(diskPreset){
            UI_EXPECT(p.relinkFolder(missing->token,folder) && !waitLoad(p));
        }else{
            // The first candidate is a favourite used independently on C.
            // Switching A/B again must retain C's original file, routing and star.
            UI_EXPECT(p.relinkBank(missing->token,pad) && !waitLoad(p) && stillLive());
            const auto candidate=p.getRelinkRequest();
            UI_EXPECT(candidate && candidate->layer==0 && candidate->bankLocated && candidate->path==pad.getFullPathName()
                      && candidate->sample=="Takes/Note.wav");
            UI_EXPECT(p.relinkBank(candidate->token,keys) && !waitLoad(p));
        }
        missing=p.getRelinkRequest();
        UI_EXPECT(missing && missing->bankLocated && missing->path==finalKeys.getFullPathName() && missing->sample=="Takes/Note.wav");
        UI_EXPECT(stillLive() && p.relinkSampleFolder(missing->token,audio) && !waitLoad(p));
        const auto retry=p.getRelinkRequest();
        UI_EXPECT(retry && retry->issue==Plugin::FolderIssue::notFound && retry->token!=missing->token);
        UI_EXPECT(!p.relinkSampleFolder(missing->token,keyAudio));
        bool ready=false;
        int audioChoices=0,bankChoices=0;
        for(int i=0;i<5 && !ready;++i){
            const auto request=p.getRelinkRequest();
            UI_EXPECT(request && stillLive());
            if(request->sample.isEmpty()){
                UI_EXPECT(!diskPreset && request->layer==3 && request->path==oldBells.getFullPathName());
                UI_EXPECT(p.relinkBank(request->token,bells));
                ++bankChoices;
            }else{
                UI_EXPECT(request->sample=="Takes/Note.wav" && request->layer>=0 && request->layer<4);
                const int layer=request->layer;
                const auto expectedBank=layer<2?finalKeys:(layer==2?pad:bells);
                UI_EXPECT(request->path==expectedBank.getFullPathName() && request->bankLocated==(layer!=2));
                UI_EXPECT(p.relinkSampleFolder(request->token,layer<2?keyAudio:(layer==2?padAudio:bellAudio)));
                ++audioChoices;
            }
            ready=waitLoad(p);
        }
        UI_EXPECT(ready && !p.getRelinkRequest() && host.take()==1 && audioChoices==3 && bankChoices==int(!diskPreset));
        const Plugin::Paths fixed{finalKeys.getFullPathName(),finalKeys.getFullPathName(),pad.getFullPathName(),bells.getFullPathName()};
        const auto check=[&](Plugin& processor){
            UI_EXPECT(processor.paths==fixed && processor.mix.layer[1].pan==-28);
            for(size_t i=0;i<pcm.size();++i){
                const auto& samples=processor.rack.part[i].bank.samples;
                UI_EXPECT(samples.size()==1 && samples[0].l==pcm[i]);
            }
            return true;
        };
        UI_EXPECT(check(p));
        for(int note:{60,64,67}){
            p.panic.store(true);
            UI_EXPECT(play(p,note)>.0001f);
        }
        if(!diskPreset){
            auto catalogue=names;
            catalogue.add(pad.getFullPathName());
            catalogue.add(bells.getFullPathName());
            catalogue.add(finalKeys.getFullPathName());
            const StringArray stars{finalKeys.getFullPathName(),pad.getFullPathName()};
            UI_EXPECT(p.library==catalogue && p.favs==stars);
        }else UI_EXPECT(p.favs==StringArray{names[3]});
        auto reopen=std::make_unique<Plugin>();
        if(diskPreset){
            const auto saved=root.getChildFile("Recovered.reborn");
            UI_EXPECT(p.savePreset(saved) && reopen->loadPreset(saved));
        }else{
            MemoryBlock saved;
            p.getStateInformation(saved);
            reopen->setStateInformation(saved.getData(),int(saved.getSize()));
        }
        UI_EXPECT(waitLoad(*reopen) && !reopen->getRelinkRequest() && check(*reopen));
        if(!diskPreset)UI_EXPECT(reopen->favs==p.favs && reopen->library==p.library);
    }
    return true;
}
}
