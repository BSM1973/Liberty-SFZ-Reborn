#pragma once

namespace reborn {
bool EditorTest::relinkFolder(const File& examples) {
    const auto root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const auto writeBank=[&](const File& file,int key){
        if(file.getParentDirectory().createDirectory().failed())return false;
        const auto wave=file.getSiblingFile("Soft.wav");
        if(!wave.existsAsFile() && !examples.getChildFile("Soft.wav").copyFileTo(wave))return false;
        return file.replaceWithText("<region> key="+String(key)+" sample=Soft.wav");
    };
    const auto previous=root.getChildFile("Current/Live.sfz");
    const auto oldA=root.getChildFile("Old/Piano.sfz"), oldD=root.getChildFile("Old/Bells.SFZ");
    const auto otherPiano=root.getChildFile("Other/Piano.sfz"), stay=root.getChildFile("Library/Bass.sfz");
    const auto inactive=root.getChildFile("Offline/Vox.sfz").getFullPathName();
    const auto folder=root.getChildFile(String::fromUTF8("Tournée"));
    const auto newA=folder.getChildFile("Keys/Piano.sfz"), newD=folder.getChildFile("Perc/Metal/Bells.SFZ");
    const auto duplicate=folder.getChildFile("Second/Piano.sfz");
    const auto oldPathA=oldA.getFullPathName(), oldPathD=oldD.getFullPathName();
    const auto newPathA=newA.getFullPathName(), newPathD=newD.getFullPathName(), bass=stay.getFullPathName();
    const Plugin::Paths original{oldPathA,oldPathA,bass,oldPathD}, fixed{newPathA,newPathA,bass,newPathD};
    const auto preset=root.getChildFile("Stage.reborn");
    UI_EXPECT(writeBank(previous,60) && writeBank(oldA,62) && writeBank(oldD,63));
    UI_EXPECT(writeBank(otherPiano,64) && writeBank(stay,65));
    // The accessible bass has a decoy of the same name in the selected folder.
    UI_EXPECT(writeBank(folder.getChildFile("Bass.sfz"),80) && writeBank(newD,75));
    UI_EXPECT(writeBank(folder.getChildFile("Case/PIANO.sfz"),81));
    MemoryBlock session,homonyms;
    float cutoff=0;
    {
        auto source=std::make_unique<Plugin>();
        source->addReferences({oldPathD,inactive,oldPathA,bass});
        source->loadSet(original,{});
        UI_EXPECT(waitLoad(*source));
        source->favs={oldPathD,oldPathA};
        source->french=false;
        source->mix.layer[0].solo=true;
        source->mix.layer[1].pan=-28;
        source->params[Cutoff]->setValueNotifyingHost(.67f);
        cutoff=source->params[Cutoff]->getValue();
        source->getStateInformation(session);
        UI_EXPECT(source->savePreset(preset));
        auto conflicting=original;
        conflicting[1]=otherPiano.getFullPathName();
        source->loadSet(conflicting,{});
        UI_EXPECT(waitLoad(*source));
        source->getStateInformation(homonyms);
    }
    // A DAW session copied from the other desktop OS still owns these paths,
    // including the catalogue and favourite entries for its fourth layer.
   #if JUCE_WINDOWS
    const String foreignD="/Volumes/Studio/Bells.SFZ";
   #else
    const String foreignD="Q:\\Studio\\Bells.SFZ";
   #endif
    auto xml=AudioProcessor::getXmlFromBinary(session.getData(),int(session.getSize()));
    UI_EXPECT(xml!=nullptr);
    int replacements=0;
    for(auto* child:xml->getChildIterator()){
        if(child->getStringAttribute("path")!=oldPathD)continue;
        child->setAttribute("path",foreignD);
        ++replacements;
    }
    UI_EXPECT(replacements==3);
    AudioProcessor::copyXmlToBinary(*xml,session);
    UI_EXPECT(oldA.deleteFile() && oldD.deleteFile() && otherPiano.deleteFile());

    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    const auto sound=[&](int note){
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
    p.load(previous.getFullPathName());
    UI_EXPECT(waitLoad(p) && sound(60)>.001f);
    p.favs={previous.getFullPathName()};
    MemoryBlock prior;
    p.getStateInformation(prior);
    const auto recall=[&](const MemoryBlock& data){
        p.setStateInformation(data.getData(),int(data.getSize()));
        return !waitLoad(p) && p.getRelinkRequest().has_value();
    };
    const auto tryFolder=[&]{
        const auto request=p.getRelinkRequest();
        return request && p.relinkFolder(request->token,folder);
    };
    using Issue=Plugin::FolderIssue;
    const auto stillLive=[&]{
        MemoryBlock current;
        p.getStateInformation(current);
        return current==prior && p.engine.notes[60].down && sound(-1)>.001f;
    };
    const auto failedSafely=[&](Issue issue,const File& candidate){
        const auto initial=p.getRelinkRequest();
        if(!initial || !p.relinkFolder(initial->token,candidate) || waitLoad(p))return false;
        const auto retry=p.getRelinkRequest();
        return retry && retry->issue==issue && retry->sample.isEmpty() && stillLive();
    };

    // Bells is present but Piano is missing, then ambiguous, then unreadable.
    UI_EXPECT(recall(session) && failedSafely(Issue::notFound,folder));
    UI_EXPECT(failedSafely(Issue::unreadable,root.getChildFile("Disconnected")));
    UI_EXPECT(writeBank(newA,72) && writeBank(duplicate,90) && failedSafely(Issue::ambiguous,folder));
    UI_EXPECT(duplicate.deleteFile());
    UI_EXPECT(newA.replaceWithText("<region> key=72") && failedSafely(Issue::invalidBank,folder));
    UI_EXPECT(newA.getSiblingFile("Unreadable.wav").replaceWithText("not a WAV"));
    UI_EXPECT(newA.replaceWithText("<region> key=72 sample=Unreadable.wav") && failedSafely(Issue::invalidBank,folder));
    UI_EXPECT(newA.replaceWithText("<region> key=72 sample=Absent.wav") && tryFolder() && !waitLoad(p));
    const auto missingAudio=p.getRelinkRequest();
    UI_EXPECT(missingAudio && missingAudio->layer==0 && missingAudio->path==newPathA
              && missingAudio->bankLocated && missingAudio->sample=="Absent.wav"
              && missingAudio->issue==Issue::none && stillLive());
    UI_EXPECT(writeBank(newA,72));
    // Two distinct saved pianos must not silently collapse into the only matching file.
    UI_EXPECT(recall(homonyms) && failedSafely(Issue::ambiguous,folder));
    const auto manual=p.getRelinkRequest();
    UI_EXPECT(manual && (manual->path==oldPathA || manual->path==otherPiano.getFullPathName()));
    UI_EXPECT(p.relinkBank(manual->token,newA) && !waitLoad(p) && p.getRelinkRequest());

    // A folder job already scheduled cannot replace a newer live patch.
    UI_EXPECT(recall(session));
    const auto stale=p.getRelinkRequest();
    {
        ScopedLock blockCommit(p.ui);
        UI_EXPECT(tryFolder());
        p.load(names[2]);
    }
    UI_EXPECT(waitLoad(p) && p.paths[0]==names[2] && !p.getRelinkRequest());
    UI_EXPECT(!p.relinkFolder(stale->token,folder));

    // Restore both missing banks, one shared by A/B, in a single transaction.
    UI_EXPECT(recall(session) && tryFolder() && waitLoad(p));
    UI_EXPECT(p.paths==fixed && !p.getRelinkRequest() && !p.french);
    UI_EXPECT(p.mix.layer[0].solo && p.mix.layer[1].pan==-28 && p.params[Cutoff]->getValue()==cutoff);
    auto catalogue=names;
    for(const auto& entry:{newPathD,inactive,newPathA,bass})catalogue.add(entry);
    const StringArray stars{newPathD,newPathA};
    UI_EXPECT(p.library==catalogue && p.favs==stars);
    const std::array<int,4> expectedKeys{72,72,65,75};
    for(size_t i=0;i<expectedKeys.size();++i){
        const auto& zones=p.rack.part[i].bank.zones;
        UI_EXPECT(zones.size()==1 && zones[0].lo==expectedKeys[i] && zones[0].hi==expectedKeys[i]);
    }
    UI_EXPECT(sound(60)==0.f && sound(72)>.001f);
    MemoryBlock saved;
    p.getStateInformation(saved);
    auto reopened=std::make_unique<Plugin>();
    reopened->setStateInformation(saved.getData(),int(saved.getSize()));
    UI_EXPECT(waitLoad(*reopened) && !reopened->getRelinkRequest() && reopened->paths==fixed);
    UI_EXPECT(reopened->favs==stars && reopened->library==catalogue);

    // This narrower folder contains A but cannot solve D. If the user then
    // picks a D with missing audio, allow choosing a different D before asking for A.
    UI_EXPECT(recall(session));
    const auto first=p.getRelinkRequest();
    UI_EXPECT(p.relinkFolder(first->token,newA.getParentDirectory()) && !waitLoad(p));
    const auto needD=p.getRelinkRequest();
    UI_EXPECT(needD && needD->layer==3 && needD->path==foreignD && needD->issue==Issue::notFound);
    const auto broken=root.getChildFile("Broken.sfz");
    UI_EXPECT(broken.replaceWithText("<region> key=75 sample=Absent.wav"));
    UI_EXPECT(p.relinkBank(needD->token,broken) && !waitLoad(p));
    const auto retryD=p.getRelinkRequest();
    UI_EXPECT(retryD && retryD->layer==3 && retryD->path==broken.getFullPathName()
              && retryD->bankLocated && retryD->sample=="Absent.wav" && retryD->issue==Issue::none
              && retryD->token!=needD->token);
    UI_EXPECT(p.paths==fixed && p.engine.notes[72].down && sound(-1)>.001f);
    UI_EXPECT(p.relinkBank(retryD->token,newD) && !waitLoad(p));
    const auto needA=p.getRelinkRequest();
    UI_EXPECT(needA && needA->layer==0 && p.relinkBank(needA->token,newA));
    UI_EXPECT(waitLoad(p) && p.paths==fixed && !p.getRelinkRequest() && sound(72)>.001f);
    UI_EXPECT(p.library==catalogue && p.favs==stars);

    // Disk presets keep the receiving session's language and favourites.
    p.setLanguage(true);
    p.favs={names[3]};
    p.load(previous.getFullPathName());
    UI_EXPECT(waitLoad(p));
    UI_EXPECT(p.loadPreset(preset) && !waitLoad(p) && tryFolder() && waitLoad(p));
    UI_EXPECT(p.paths==fixed && p.french && p.favs==StringArray{names[3]} && !p.getRelinkRequest());
    UI_EXPECT(p.mix.layer[0].solo && sound(72)>.001f);
    const auto fixedPreset=root.getChildFile("Recovered.reborn");
    UI_EXPECT(p.savePreset(fixedPreset));
    UI_EXPECT(reopened->loadPreset(fixedPreset) && waitLoad(*reopened) && reopened->paths==fixed);
   #if JUCE_MAC
    // Older Mac volumes and cross-volume copies can change the Unicode spelling.
    const auto composed=String::fromUTF8(u8"\u00c9t\u00e9.sfz");
    const auto decomposed=String::fromUTF8(u8"E\u0301te\u0301.sfz");
    const auto oldAccent=root.getChildFile("Archive").getChildFile(composed);
    const auto newAccent=folder.getChildFile("Concert").getChildFile(decomposed);
    UI_EXPECT(writeBank(oldAccent,66));
    p.load(oldAccent.getFullPathName());
    UI_EXPECT(waitLoad(p));
    p.getStateInformation(saved);
    UI_EXPECT(oldAccent.deleteFile() && writeBank(newAccent,77));
    UI_EXPECT(recall(saved) && tryFolder() && waitLoad(p));
    const auto found=File(p.paths[0]);
    UI_EXPECT(found.getFileName().convertToPrecomposedUnicode()==composed && found.existsAsFile());
    UI_EXPECT(found.getParentDirectory()==newAccent.getParentDirectory() && sound(77)>.001f);
   #endif
    return true;
}
}
