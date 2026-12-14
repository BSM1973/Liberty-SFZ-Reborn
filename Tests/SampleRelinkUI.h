#pragma once

namespace reborn {
bool EditorTest::sampleRelinkUI(const File& examples,const File& previews) {
    const auto root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const auto oldAudio=root.getChildFile("Samples");
    const auto audioFolder=root.getChildFile("Concert audio");
    const auto sfz=root.getChildFile("Piano.sfz");
    const auto preset=root.getChildFile("Concert.reborn");
    UI_EXPECT(oldAudio.createDirectory().wasOk());
    UI_EXPECT(examples.getChildFile("Bright.wav").copyFileTo(oldAudio.getChildFile("Bright.wav")));
    UI_EXPECT(sfz.replaceWithText("<region> key=66 sample=Samples/Bright.wav"));
    {
        auto author=std::make_unique<Plugin>();
        author->loadSet({names[1],sfz.getFullPathName()},{});
        UI_EXPECT(waitLoad(*author));
        author->mix.layer[0].hi=65;
        author->mix.layer[1].lo=66;
        author->publish();
        UI_EXPECT(author->savePreset(preset));
    }
    UI_EXPECT(oldAudio.moveFileTo(audioFolder));
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    const auto prior=p.paths;
    const auto priorLibrary=p.library;
    auto openPreset=[&]{editor.filesDropped(StringArray{preset.getFullPathName()},0,0);};
    auto paintBanner=[&]{
        const auto bounds=(editor.relinkTarget().toFloat()*editor.scale()).getSmallestIntegerContainer();
        return editor.createComponentSnapshot(bounds).isValid();
    };
    openPreset();
    UI_EXPECT(!waitLoad(p) && p.paths==prior && paintBanner());
    const auto first=p.getRelinkRequest();
    UI_EXPECT(first && first->layer==1 && first->path==sfz.getFullPathName() && first->sample.isNotEmpty());
    UI_EXPECT(editor.relinkFileName(*first)=="Bright.wav" && p.french);
    UI_EXPECT(editor.relinkTitle(*first)==String::fromUTF8("Audio manquant · Couche B"));
    const auto frenchHint=editor.relinkHint(*first);
    UI_EXPECT(screenshot(editor,previews,"05-Dossier-audio"));

    // Cancelling the audio picker is a no-op. Its target must directly contain
    // Bright.wav, so choosing the parent of the concert folder should fail.
    editor.completeFolderRelink(first->token,File{});
    const auto cancelled=p.getRelinkRequest();
    UI_EXPECT(cancelled && cancelled->token==first->token);
    editor.completeFolderRelink(first->token,root);
    UI_EXPECT(!waitLoad(p) && paintBanner());
    const auto retry=p.getRelinkRequest();
    UI_EXPECT(retry && retry->sample==first->sample && p.paths==prior && p.library==priorLibrary);
    UI_EXPECT(retry->issue==Plugin::FolderIssue::notFound && editor.relinkHint(*retry)!=frenchHint);
    const Point<int> english{1750,177};
    gesture(editor,english,english);
    UI_EXPECT(!p.french && editor.relinkTitle(*retry)==String::fromUTF8("Missing audio · Layer B"));
    UI_EXPECT(editor.relinkHint(*first)!=frenchHint);
    UI_EXPECT(screenshot(editor,previews,"06-Samples-Folder"));

    editor.setSize(746,501);
    UI_EXPECT(paintBanner());
    const StringArray dropped{audioFolder.getFullPathName()};
    const auto centre=(editor.relinkTarget().getCentre().toFloat()*editor.scale()).roundToInt();
    UI_EXPECT(editor.isInterestedInFileDrag(dropped));
    editor.fileDragEnter(dropped,10,200);
    editor.filesDropped(dropped,10,200);
    const auto outside=p.getRelinkRequest();
    UI_EXPECT(outside && outside->token==retry->token && p.library==priorLibrary);

    // The pending audio drag and native dialog both become stale if a new
    // recall now asks for an SFZ. The same folder can in fact contain that SFZ.
    editor.fileDragEnter(dropped,centre.x,centre.y);
    const auto movedSfz=audioFolder.getChildFile(sfz.getFileName());
    UI_EXPECT(sfz.moveFileTo(movedSfz));
    editor.openPresetFile(preset);
    UI_EXPECT(!waitLoad(p) && paintBanner());
    const auto missingBank=p.getRelinkRequest();
    UI_EXPECT(missingBank && missingBank->sample.isEmpty() && missingBank->token!=retry->token);
    editor.completeFolderRelink(retry->token,audioFolder);
    editor.filesDropped(dropped,centre.x,centre.y);
    UI_EXPECT(!waitLoad(p));
    const auto stillMissing=p.getRelinkRequest();
    UI_EXPECT(stillMissing && stillMissing->token==missingBank->token && p.paths==prior);

    UI_EXPECT(movedSfz.moveFileTo(sfz));
    openPreset();
    UI_EXPECT(!waitLoad(p) && paintBanner());
    const auto current=p.getRelinkRequest();
    UI_EXPECT(current && current->sample==first->sample);
    editor.fileDragEnter(dropped,centre.x,centre.y);
    editor.filesDropped(dropped,centre.x,centre.y);
    UI_EXPECT(waitLoad(p) && !p.getRelinkRequest());
    UI_EXPECT(p.paths[1]==sfz.getFullPathName() && p.mix.layer[1].lo==66);
    UI_EXPECT(!p.library.contains(audioFolder.getFullPathName()));
    AudioBuffer<float> block(2,256);
    MidiBuffer notes;
    notes.addEvent(MidiMessage::noteOn(1,66,.85f),0);
    p.processBlock(block,notes);
    UI_EXPECT(!p.rack.part[0].notes[66].down && p.rack.part[1].notes[66].down);
    UI_EXPECT(block.getMagnitude(0,256)>.0001f);
    return true;
}
}
