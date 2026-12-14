#pragma once

namespace reborn {
bool EditorTest::relinkRecall(const File& examples) {
    const auto dir=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{dir.deleteRecursively();}};
    UI_EXPECT(dir.createDirectory().wasOk());
    UI_EXPECT(examples.getChildFile("Soft.wav").copyFileTo(dir.getChildFile("Soft.wav")));
    auto bank=[&](const String& name,int key){
        const auto file=dir.getChildFile(name);
        const auto region="<region> key="+String(key)+" sample=Soft.wav";
        return file.replaceWithText(region)?file.getFullPathName():String{};
    };
    const auto previous=bank("Previous.sfz",60);
    const auto oldA=bank("Old-A.sfz",60), oldD=bank("Old-D.sfz",61);
    const auto newA=bank(String::fromUTF8("Piano retrouvé.sfz"),67), newD=bank("Stage.sfz",64);
    const auto inactive=dir.getChildFile("Unmounted.sfz").getFullPathName();
    const auto broken=dir.getChildFile("Incomplete.sfz");
    UI_EXPECT(previous.isNotEmpty() && oldA.isNotEmpty() && oldD.isNotEmpty()
              && newA.isNotEmpty() && newD.isNotEmpty());
    UI_EXPECT(broken.replaceWithText("<region> key=67 sample=Unavailable.wav"));

    const Plugin::Paths original{oldA,oldA,names[1],oldD};
    const Plugin::Paths repaired{newA,newA,names[1],newD};
    const auto preset=dir.getChildFile("Layers.reborn");
    MemoryBlock session;
    float cutoff=0,character=0;
    Plugin::MacroBanks banks;
    {
        auto source=std::make_unique<Plugin>();
        source->addReferences({oldA,inactive,newA,oldD,newD});
        source->loadSet(original,{});
        UI_EXPECT(waitLoad(*source));
        source->favs={oldD,names[4],newD,newA,oldA};
        source->french=false;
        source->mix.layer[0].solo=true;
        source->mix.layer[1].pan=-31;
        source->mix.layer[2].lo=72;
        source->params[Character]->setValueNotifyingHost(.36f);
        source->selectMacroBank(1);
        source->params[Character]->setValueNotifyingHost(.81f);
        source->params[Cutoff]->setValueNotifyingHost(.67f);
        banks=source->macroBanks;
        cutoff=source->params[Cutoff]->getValue();
        character=source->params[Character]->getValue();
        source->getStateInformation(session);
        UI_EXPECT(source->savePreset(preset));
    }
    UI_EXPECT(File(oldA).deleteFile() && File(oldD).deleteFile());

    struct Host final : AudioProcessorListener {
        std::atomic<int> dirty{0};
        void audioProcessorParameterChanged(AudioProcessor*,int,float) override {}
        void audioProcessorChanged(AudioProcessor*,const ChangeDetails& changes) override {
            if(changes.nonParameterStateChanged)++dirty;
        }
        bool changed(){
            MessageManager::getInstance()->runDispatchLoopUntil(30);
            return dirty.exchange(0)>0;
        }
    } host;
    auto instance=std::make_unique<Plugin>();
    auto& p=*instance;
    p.prepareToPlay(44100,256);p.setNonRealtime(true);
    p.load(previous);
    UI_EXPECT(waitLoad(p));
    p.favs.add(previous);
    MessageManager::getInstance()->runDispatchLoopUntil(30);
    p.addListener(&host);
    const ScopeGuard unlisten{[&]{p.removeListener(&host);}};
    auto audio=[&](int note){
        AudioBuffer<float> block(2,256);
        MidiBuffer midi;
        if(note>=0)midi.addEvent(MidiMessage::noteOn(1,note,.85f),0);
        float peak=0;
        for(int i=0;i<4;++i){
            p.processBlock(block,midi);
            peak=jmax(peak,block.getMagnitude(0,256));
        }
        return peak;
    };
    UI_EXPECT(audio(60)>.001f);
    MemoryBlock prior;
    p.getStateInformation(prior);
    auto stillPlaying=[&](const MemoryBlock& saved,int key){
        MemoryBlock current;
        p.getStateInformation(current);
        return current==saved && p.engine.notes[key].down && audio(-1)>.001f && !host.changed();
    };

    p.setStateInformation(session.getData(),int(session.getSize()));
    UI_EXPECT(!waitLoad(p) && stillPlaying(prior,60));
    auto missing=p.getRelinkRequest();
    UI_EXPECT(missing && missing->layer==0 && missing->path==oldA);
    UI_EXPECT(p.relinkBank(missing->token,broken) && !waitLoad(p) && stillPlaying(prior,60));
    const auto retry=p.getRelinkRequest();
    UI_EXPECT(retry && retry->layer==0 && retry->path==broken.getFullPathName()
              && retry->bankLocated && retry->sample=="Unavailable.wav"
              && retry->issue==Plugin::FolderIssue::none && retry->token!=missing->token);
    UI_EXPECT(!p.relinkBank(missing->token,File(newD)));
    UI_EXPECT(p.relinkBank(retry->token,File(newA)) && !waitLoad(p) && stillPlaying(prior,60));
    missing=p.getRelinkRequest();
    UI_EXPECT(missing && missing->layer==3 && missing->path==oldD && missing->sample.isEmpty());
    UI_EXPECT(!p.relinkSampleFolder(retry->token,dir));
    UI_EXPECT(p.relinkBank(missing->token,File(newD)) && waitLoad(p) && host.changed());
    UI_EXPECT(!p.getRelinkRequest() && p.paths==repaired && !p.french);
    StringArray catalogue=names;
    for(const auto& ref:{newA,inactive,newD})catalogue.add(ref);
    const StringArray stars{newD,names[4],newA};
    UI_EXPECT(p.library==catalogue && p.favs==stars && p.selected==catalogue.indexOf(newA));
    UI_EXPECT(p.mix.layer[0].solo && p.mix.layer[1].pan==-31 && p.params[Cutoff]->getValue()==cutoff);
    UI_EXPECT(p.macroBanks.active==banks.active && p.macroBanks.inactive==banks.inactive
              && p.params[Character]->getValue()==character);
    for(int layer:{0,1,3}){
        const auto& zones=p.rack.part[layer].bank.zones;
        const int key=layer==3?64:67;
        UI_EXPECT(zones.size()==1 && zones[0].lo==key && zones[0].hi==key);
    }
    UI_EXPECT(audio(60)==0.f && audio(67)>.001f);

    // Saving the repaired project makes subsequent host restores clean and self-sufficient.
    MemoryBlock fixed;
    p.getStateInformation(fixed);
    auto reopen=std::make_unique<Plugin>();
    reopen->addListener(&host);
    const ScopeGuard unlistenAgain{[&]{reopen->removeListener(&host);}};
    reopen->setStateInformation(fixed.getData(),int(fixed.getSize()));
    UI_EXPECT(waitLoad(*reopen) && !reopen->getRelinkRequest() && !host.changed());
    UI_EXPECT(reopen->paths==repaired && reopen->library==catalogue && reopen->favs==stars);

    // A disk preset owns the patch only. A superseded chooser cannot override the next bank.
    UI_EXPECT(p.loadPreset(preset) && !waitLoad(p));
    missing=p.getRelinkRequest();
    UI_EXPECT(missing && missing->layer==0);
    p.load(previous);
    UI_EXPECT(waitLoad(p) && !p.getRelinkRequest() && !p.relinkBank(missing->token,File(newA)));
    UI_EXPECT(p.paths[0]==previous && p.requested==p.paths);
    p.setLanguage(true);
    p.toggleFavourite(p.library.indexOf(previous));
    const auto userStars=p.favs;
    UI_EXPECT(p.loadPreset(preset) && !waitLoad(p));
    missing=p.getRelinkRequest();
    UI_EXPECT(missing && p.relinkBank(missing->token,File(newA)) && !waitLoad(p));
    missing=p.getRelinkRequest();
    UI_EXPECT(missing && missing->layer==3 && p.relinkBank(missing->token,File(newD)));
    UI_EXPECT(waitLoad(p) && p.paths==repaired && p.french && p.favs==userStars);

    // Both files disappear while their banks are still sounding from RAM. An exact
    // recall must locate both, even when none of the requested paths have changed.
    host.changed(); // Drain the preceding preset's notification.
    int currentKey=67;
    for(bool diskPreset:{false,true}){
        const auto resident=p.paths;
        const auto label=String(diskPreset?"Resident-preset":"Resident-session");
        const auto movedA=dir.getChildFile(label+"-A.sfz"), movedD=dir.getChildFile(label+"-D.sfz");
        const auto residentPreset=dir.getChildFile(label+".reborn");
        if(diskPreset)UI_EXPECT(p.savePreset(residentPreset));
        MemoryBlock residentState;
        p.getStateInformation(residentState);
        UI_EXPECT(audio(currentKey)>.001f);
        UI_EXPECT(File(resident[0]).moveFileTo(movedA) && File(resident[3]).moveFileTo(movedD));
        const int nextKey=currentKey+1;
        UI_EXPECT(bank(movedA.getFileName(),nextKey)==movedA.getFullPathName());
        UI_EXPECT(bank(movedD.getFileName(),nextKey-6)==movedD.getFullPathName());
        if(diskPreset)p.loadPreset(residentPreset);
        else p.setStateInformation(residentState.getData(),int(residentState.getSize()));
        UI_EXPECT(!waitLoad(p) && stillPlaying(residentState,currentKey));
        const auto first=p.getRelinkRequest();
        UI_EXPECT(first && first->layer==0 && first->path==resident[0]);
        UI_EXPECT(p.relinkBank(first->token,movedA) && !waitLoad(p) && stillPlaying(residentState,currentKey));
        const auto last=p.getRelinkRequest();
        UI_EXPECT(last && last->layer==3 && last->path==resident[3] && last->token!=first->token);
        UI_EXPECT(p.relinkBank(last->token,movedD) && waitLoad(p) && host.changed());
        UI_EXPECT(!p.getRelinkRequest() && p.paths[0]==movedA.getFullPathName() && p.paths[1]==p.paths[0]
                  && p.paths[3]==movedD.getFullPathName());
        const auto& dZones=p.rack.part[3].bank.zones;
        UI_EXPECT(dZones.size()==1 && dZones[0].lo==nextKey-6);
        UI_EXPECT(audio(currentKey)==0.f && audio(nextKey)>.001f);
        currentKey=nextKey;
    }
    return true;
}
}
