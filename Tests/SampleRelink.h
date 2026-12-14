#pragma once

namespace reborn {
bool EditorTest::sampleRelink(const File& examples) {
    const auto root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const auto kit=root.getChildFile("Rehearsal");
    const auto piano=kit.getChildFile("Keys/Piano.sfz");
    const auto bass=kit.getChildFile("Bass/Bass.sfz");
    const auto oldPiano=piano.getSiblingFile("Takes"),oldBass=bass.getSiblingFile("Takes");
    const auto audio=kit.getChildFile("Audio");
    const auto newPiano=audio.getChildFile("Keys"),newBass=audio.getChildFile("Bass");
    const auto preset=kit.getChildFile("Presets/Split.reborn");
    UI_EXPECT(oldPiano.createDirectory().wasOk() && oldBass.createDirectory().wasOk());
    UI_EXPECT(audio.createDirectory().wasOk() && preset.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(examples.getChildFile("Soft.wav").copyFileTo(oldPiano.getChildFile("Piano.wav")));
    UI_EXPECT(examples.getChildFile("Bright.wav").copyFileTo(oldPiano.getChildFile("Hammer.wav")));
    UI_EXPECT(examples.getChildFile("Bright.wav").copyFileTo(oldBass.getChildFile("Piano.wav")));
    UI_EXPECT(piano.replaceWithText("<control> default_path=Takes/\n"
                                    "<region> key=60 sample=Piano.wav\n"
                                    "<region> key=62 sample=Hammer.wav"));
    UI_EXPECT(bass.replaceWithText("<region> key=67 sample=Takes\\Piano.wav"));
    MemoryBlock originalPiano,originalBass;
    UI_EXPECT(piano.loadFileAsData(originalPiano) && bass.loadFileAsData(originalBass));
    const Plugin::Paths original{piano.getFullPathName(),bass.getFullPathName()};
    MemoryBlock session;
    std::vector<float> soft,bright;
    {
        auto source=std::make_unique<Plugin>();
        source->loadSet(original,{});
        UI_EXPECT(waitLoad(*source));
        const auto& samples=source->engine.bank.samples;
        UI_EXPECT(samples.size()==2);
        soft=samples[0].l;
        bright=samples[1].l;
        UI_EXPECT(!soft.empty() && !bright.empty() && soft!=bright);
        source->mix.layer[0].hi=64;
        source->mix.layer[1].lo=65;
        source->mix.layer[1].pan=31;
        source->publish();
        source->getStateInformation(session);
    }
    UI_EXPECT(oldPiano.moveFileTo(newPiano) && oldBass.moveFileTo(newBass));
    const auto matches=[&](Plugin& p,const std::vector<float>& first) {
        const auto& a=p.rack.part[0].bank.samples;
        const auto& b=p.rack.part[1].bank.samples;
        return a.size()==2 && b.size()==1 && a[0].l==first && a[1].l==bright && b[0].l==bright
            && p.mix.layer[0].hi==64 && p.mix.layer[1].lo==65 && p.mix.layer[1].pan==31;
    };
    const auto play=[](Plugin& p,int note) {
        AudioBuffer<float> block(2,256);
        MidiBuffer midi;
        if(note>=0)midi.addEvent(MidiMessage::noteOn(1,note,.85f),0);
        float peak=0.f;
        for(int i=0;i<4;++i){
            p.processBlock(block,midi);
            peak=jmax(peak,block.getMagnitude(0,256));
        }
        return peak;
    };
    MemoryBlock fixed;
    {
        auto owner=std::make_unique<Plugin>();
        auto& p=*owner;
        p.prepareToPlay(44100,256);
        p.setNonRealtime(true);
        UI_EXPECT(play(p,60)>.001f);
        MemoryBlock prior;
        p.getStateInformation(prior);
        const auto stillLive=[&]{
            MemoryBlock now;
            p.getStateInformation(now);
            return now==prior && p.engine.notes[60].down && play(p,-1)>.0001f;
        };
        p.setStateInformation(session.getData(),int(session.getSize()));
        UI_EXPECT(!waitLoad(p) && stillLive());
        auto missing=p.getRelinkRequest();
        UI_EXPECT(missing && missing->layer==0 && missing->sample=="Takes/Piano.wav");
        // Selecting a folder above the actual files does not guess between two Piano.wav files.
        UI_EXPECT(p.relinkSampleFolder(missing->token,audio) && !waitLoad(p) && stillLive());
        missing=p.getRelinkRequest();
        UI_EXPECT(missing && missing->layer==0 && missing->sample=="Takes/Piano.wav");
        UI_EXPECT(p.relinkSampleFolder(missing->token,newPiano) && !waitLoad(p) && stillLive());
        missing=p.getRelinkRequest();
        UI_EXPECT(missing && missing->layer==1 && missing->sample=="Takes/Piano.wav");
        UI_EXPECT(p.relinkSampleFolder(missing->token,newBass) && waitLoad(p) && !p.getRelinkRequest());
        UI_EXPECT(p.paths==original && matches(p,soft));
        for(int note:{60,62,67}){
            p.panic.store(true);
            UI_EXPECT(play(p,note)>.001f);
            UI_EXPECT(p.rack.part[note<65?0:1].notes[note].down);
        }
        p.getStateInformation(fixed);
        UI_EXPECT(p.savePreset(preset));
    }
    MemoryBlock checkPiano,checkBass;
    UI_EXPECT(piano.loadFileAsData(checkPiano) && bass.loadFileAsData(checkBass));
    UI_EXPECT(checkPiano==originalPiano && checkBass==originalBass);
    {
        auto restored=std::make_unique<Plugin>();
        restored->setStateInformation(fixed.getData(),int(fixed.getSize()));
        UI_EXPECT(waitLoad(*restored) && restored->paths==original && matches(*restored,soft));
    }
    // Ordinary SFZ import offers the same action, even without any saved patch.
    {
        auto imported=std::make_unique<Plugin>();
        imported->load(piano.getFullPathName());
        UI_EXPECT(!waitLoad(*imported));
        const auto missing=imported->getRelinkRequest();
        UI_EXPECT(missing && missing->layer==0 && missing->sample=="Takes/Piano.wav");
        UI_EXPECT(imported->relinkSampleFolder(missing->token,newPiano) && waitLoad(*imported));
        const auto& samples=imported->engine.bank.samples;
        UI_EXPECT(samples.size()==2 && samples[0].l==soft && samples[1].l==bright);
    }

    // A bank can disappear while the audio-folder chooser is open, including
    // during an ordinary import with no saved session to restore.
    {
        const auto initial=root.getChildFile("Late.sfz");
        const auto movedDir=root.getChildFile("Relocated instrument");
        const auto moved=movedDir.getChildFile(initial.getFileName());
        UI_EXPECT(initial.replaceWithText("<region> key=72 sample=Piano.wav"));
        auto imported=std::make_unique<Plugin>();
        imported->prepareToPlay(44100,256);
        imported->setNonRealtime(true);
        UI_EXPECT(play(*imported,60)>.001f);
        imported->load(initial.getFullPathName(),1);
        UI_EXPECT(!waitLoad(*imported));
        const auto audioRequest=imported->getRelinkRequest();
        UI_EXPECT(audioRequest && audioRequest->layer==1 && audioRequest->sample=="Piano.wav");
        UI_EXPECT(movedDir.createDirectory().wasOk() && initial.moveFileTo(moved));
        UI_EXPECT(imported->relinkSampleFolder(audioRequest->token,newPiano) && !waitLoad(*imported));
        const auto bankRequest=imported->getRelinkRequest();
        UI_EXPECT(bankRequest && bankRequest->sample.isEmpty() && bankRequest->path==initial.getFullPathName());
        UI_EXPECT(imported->relinkFolder(bankRequest->token,movedDir));
        if(!waitLoad(*imported)){
            const auto retry=imported->getRelinkRequest();
            UI_EXPECT(retry && retry->bankLocated && retry->path==moved.getFullPathName() && retry->sample=="Piano.wav");
            UI_EXPECT(imported->relinkSampleFolder(retry->token,newPiano) && waitLoad(*imported));
        }
        UI_EXPECT(imported->paths[1]==moved.getFullPathName() && !imported->getRelinkRequest());
        UI_EXPECT(imported->engine.notes[60].down && play(*imported,-1)>.0001f);
        const auto& samples=imported->rack.part[1].bank.samples;
        UI_EXPECT(samples.size()==1 && samples[0].l==soft);
    }
    // A foreign absolute sample path is never a directory relative to this bank.
    {
        const auto bank=root.getChildFile("Foreign.sfz");
       #if JUCE_WINDOWS
        const String foreign="/Volumes/Foreign/Takes/Piano.wav";
       #else
        const String foreign="Q:/Takes/Piano.wav";
        const auto decoy=root.getChildFile("./Q:").getChildFile("Takes/Piano.wav");
        UI_EXPECT(decoy.getParentDirectory().createDirectory().wasOk());
        UI_EXPECT(examples.getChildFile("Bright.wav").copyFileTo(decoy));
       #endif
        UI_EXPECT(bank.replaceWithText("<region> key=60 sample="+foreign));
        auto imported=std::make_unique<Plugin>();
        imported->load(bank.getFullPathName());
        UI_EXPECT(!waitLoad(*imported));
        const auto missing=imported->getRelinkRequest();
        UI_EXPECT(missing && missing->sample==foreign);
        UI_EXPECT(imported->relinkSampleFolder(missing->token,newPiano) && waitLoad(*imported));
        UI_EXPECT(imported->engine.bank.samples.size()==1 && imported->engine.bank.samples[0].l==soft);
    }

    // Move the entire kit. The saved preset must locate both maps without its old absolute directory.
    const auto stage=root.getChildFile("Stage");
    UI_EXPECT(kit.moveFileTo(stage));
    const auto portable=stage.getChildFile("Presets/Split.reborn");
    {
        auto player=std::make_unique<Plugin>();
        UI_EXPECT(player->loadPreset(portable) && waitLoad(*player) && !player->getRelinkRequest());
        UI_EXPECT(player->paths[0]==stage.getChildFile("Keys/Piano.sfz").getFullPathName());
        UI_EXPECT(player->paths[1]==stage.getChildFile("Bass/Bass.sfz").getFullPathName() && matches(*player,soft));
    }
    // If just one original comes back, it wins while its missing sibling continues to use the map.
    auto player=std::make_unique<Plugin>();
    player->prepareToPlay(44100,256);
    player->setNonRealtime(true);
    UI_EXPECT(player->loadPreset(portable) && waitLoad(*player) && matches(*player,soft));
    MemoryBlock resident;
    player->getStateInformation(resident);
    const auto returned=stage.getChildFile("Keys/Takes/Piano.wav");
    UI_EXPECT(returned.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(examples.getChildFile("Bright.wav").copyFileTo(returned));
    player->setStateInformation(resident.getData(),int(resident.getSize()));
    UI_EXPECT(waitLoad(*player) && matches(*player,bright));

    // Recalling identical SFZ paths must also notice when a resident sample has since moved.
    const auto reserve=stage.getChildFile("Reserve");
    UI_EXPECT(reserve.createDirectory().wasOk());
    UI_EXPECT(stage.getChildFile("Audio/Keys/Hammer.wav").moveFileTo(reserve.getChildFile("Hammer.wav")));
    UI_EXPECT(play(*player,62)>.001f);
    player->load(player->paths[0],0);
    UI_EXPECT(!waitLoad(*player) && player->engine.notes[62].down && play(*player,-1)>.0001f);
    const auto onDrop=player->getRelinkRequest();
    UI_EXPECT(onDrop && onDrop->sample=="Takes/Hammer.wav");
    player->setStateInformation(resident.getData(),int(resident.getSize()));
    UI_EXPECT(!waitLoad(*player) && play(*player,-1)>.0001f);
    const auto missing=player->getRelinkRequest();
    UI_EXPECT(missing && missing->layer==0 && missing->sample=="Takes/Hammer.wav");
    UI_EXPECT(player->relinkSampleFolder(missing->token,reserve) && waitLoad(*player));
    UI_EXPECT(matches(*player,bright));

    // Re-dropping an available bank is harmless while a note is held.
    UI_EXPECT(play(*player,62)>.001f);
    player->load(player->paths[0],0);
    UI_EXPECT(waitLoad(*player) && player->engine.notes[62].down && play(*player,-1)>.0001f);
    // Without the temporary original, both siblings now need different saved audio folders.
    UI_EXPECT(returned.deleteFile() && player->savePreset(portable));
    auto reopened=std::make_unique<Plugin>();
    UI_EXPECT(reopened->loadPreset(portable) && waitLoad(*reopened) && matches(*reopened,soft));
    return true;
}
}
