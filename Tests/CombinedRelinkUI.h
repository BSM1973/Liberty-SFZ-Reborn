#pragma once

namespace reborn {
bool EditorTest::combinedRelinkUI(const File& examples,const File& previews) {
    const auto root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const auto sfz=root.getChildFile("Studio/Clavier.sfz");
    const auto wav=sfz.getSiblingFile("Prises").getChildFile("Piano-E4.wav");
    const auto preset=root.getChildFile("Concert.reborn");
    UI_EXPECT(wav.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(examples.getChildFile("Bright.wav").copyFileTo(wav));
    UI_EXPECT(sfz.replaceWithText("<region> key=64 sample=Prises/Piano-E4.wav"));
    {
        auto studio=std::make_unique<Plugin>();
        studio->loadSet({names[1],sfz.getFullPathName()},{});
        UI_EXPECT(waitLoad(*studio));
        studio->mix.layer[0].hi=63;
        studio->mix.layer[1].lo=64;
        studio->publish();
        UI_EXPECT(studio->savePreset(preset));
    }
    const auto bank=root.getChildFile("Concert/Banques/Clavier live.sfz");
    const auto audio=root.getChildFile("Concert/Audio");
    UI_EXPECT(bank.getParentDirectory().createDirectory().wasOk() && audio.createDirectory().wasOk());
    UI_EXPECT(sfz.moveFileTo(bank) && wav.moveFileTo(audio.getChildFile(wav.getFileName())));

    auto player=std::make_unique<Plugin>();
    auto& p=*player;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto paintBanner=[&]{
        const auto bounds=(editor.relinkTarget().toFloat()*editor.scale()).getSmallestIntegerContainer();
        return editor.createComponentSnapshot(bounds).isValid();
    };
    auto dropOnBanner=[&](const File& selected){
        const auto pt=(editor.relinkTarget().getCentre().toFloat()*editor.scale()).roundToInt();
        const StringArray files{selected.getFullPathName()};
        editor.fileDragEnter(files,pt.x,pt.y);
        editor.filesDropped(files,pt.x,pt.y);
    };
    const auto prior=p.paths;
    editor.filesDropped(StringArray{preset.getFullPathName()},0,0);
    UI_EXPECT(!waitLoad(p) && paintBanner());
    const auto missingBank=p.getRelinkRequest();
    UI_EXPECT(missingBank && missingBank->layer==1 && missingBank->path==sfz.getFullPathName());
    UI_EXPECT(missingBank->sample.isEmpty() && !missingBank->bankLocated && editor.relinkLocatedBank(*missingBank).isEmpty());

    dropOnBanner(bank);
    UI_EXPECT(!waitLoad(p) && paintBanner());
    const auto missingAudio=p.getRelinkRequest();
    UI_EXPECT(missingAudio && missingAudio->token!=missingBank->token && missingAudio->layer==1);
    UI_EXPECT(missingAudio->bankLocated && missingAudio->path==bank.getFullPathName());
    UI_EXPECT(missingAudio->sample=="Prises/Piano-E4.wav" && p.paths==prior);
    UI_EXPECT(p.french && editor.relinkTitle(*missingAudio)==String::fromUTF8("Audio manquant · Couche B"));
    UI_EXPECT(editor.relinkLocatedBank(*missingAudio)==String::fromUTF8("SFZ retrouvé · ")+bank.getFileName());
    UI_EXPECT(editor.relinkFileName(*missingAudio)==wav.getFileName());
    UI_EXPECT(screenshot(editor,previews,"07-SFZ-et-audio"));

    // This directory really contains the WAV. A delayed response from the old
    // SFZ chooser must still leave the new audio request intact.
    editor.completeFolderRelink(missingBank->token,audio);
    UI_EXPECT(!waitLoad(p));
    const auto pending=p.getRelinkRequest();
    UI_EXPECT(pending && pending->token==missingAudio->token && p.paths==prior);
    const Point<int> english{1750,177};
    gesture(editor,english,english);
    UI_EXPECT(!p.french && editor.relinkTitle(*pending)==String::fromUTF8("Missing audio · Layer B"));
    UI_EXPECT(editor.relinkLocatedBank(*pending)==String::fromUTF8("Located SFZ · ")+bank.getFileName());
    UI_EXPECT(screenshot(editor,previews,"08-Located-SFZ"));

    editor.setSize(746,501);
    UI_EXPECT(paintBanner() && editor.isInterestedInFileDrag(StringArray{audio.getFullPathName()}));
    dropOnBanner(audio);
    UI_EXPECT(waitLoad(p) && !p.getRelinkRequest());
    UI_EXPECT(p.paths[1]==bank.getFullPathName() && p.mix.layer[0].hi==63 && p.mix.layer[1].lo==64);
    AudioBuffer<float> block(2,256);
    MidiBuffer notes;
    notes.addEvent(MidiMessage::noteOn(1,64,.85f),0);
    p.processBlock(block,notes);
    UI_EXPECT(!p.rack.part[0].notes[64].down && p.rack.part[1].notes[64].down && block.getMagnitude(0,256)>.0001f);
    return true;
}
}
