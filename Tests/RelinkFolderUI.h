#pragma once

namespace reborn {
bool EditorTest::relinkFolderUI(const File& examples,const File& previews) {
    const auto root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const auto banks=root.getChildFile("Sources");
    const auto bass=banks.getChildFile("Bass/Basse ronde.sfz");
    const auto piano=banks.getChildFile(String::fromUTF8("Keys/Piano feutré.sfz"));
    const auto preset=root.getChildFile("Concert.reborn");
    auto makeBank=[&](const File& file,const char* sample,int key){
        return file.getParentDirectory().createDirectory().wasOk()
            && examples.getChildFile(sample).copyFileTo(file.getSiblingFile(sample))
            && file.replaceWithText("<region> key="+String(key)+" sample="+sample);
    };
    UI_EXPECT(makeBank(bass,"Soft.wav",59) && makeBank(piano,"Bright.wav",60));
    {
        auto author=std::make_unique<Plugin>();
        author->loadSet({bass.getFullPathName(),piano.getFullPathName()},{});
        UI_EXPECT(waitLoad(*author));
        author->mix.layer[0].hi=59;
        author->mix.layer[1].lo=60;
        author->publish();
        UI_EXPECT(author->savePreset(preset));
    }
    // A folder can legally end in .sfz. Only its contents are playable.
    const auto library=root.getChildFile("Live library");
    const auto concert=library.getChildFile("Concert.sfz");
    UI_EXPECT(library.createDirectory().wasOk() && banks.moveFileTo(concert));
    const auto alternate=library.getChildFile("Archive").getChildFile(bass.getFileName());
    UI_EXPECT(makeBank(alternate,"Bright.wav",59));

    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto openPreset=[&]{editor.filesDropped(StringArray{preset.getFullPathName()},0,0);};
    auto paintBanner=[&]{
        const auto bounds=(editor.relinkTarget().toFloat()*editor.scale()).getSmallestIntegerContainer();
        return editor.createComponentSnapshot(bounds).isValid();
    };
    const auto previousPaths=p.paths;
    const auto previousLibrary=p.library;
    const StringArray searchRoot{library.getFullPathName()};
    UI_EXPECT(!editor.isInterestedInFileDrag(searchRoot));
    openPreset();
    UI_EXPECT(!waitLoad(p) && paintBanner() && editor.isInterestedInFileDrag(searchRoot));
    const auto first=p.getRelinkRequest();
    UI_EXPECT(first && first->layer==0 && first->path==bass.getFullPathName() && p.french);
    UI_EXPECT(first->issue==Plugin::FolderIssue::none);
    UI_EXPECT(editor.relinkTarget().contains(editor.relinkFolderButton()));
    UI_EXPECT(!editor.relinkButton().intersects(editor.relinkFolderButton()));
    UI_EXPECT(screenshot(editor,previews,"03-Dossier-SFZ"));

    // Simulate cancellation and selection at the native chooser's callback.
    editor.completeFolderRelink(first->token,File{});
    const auto cancelled=p.getRelinkRequest();
    UI_EXPECT(cancelled && cancelled->token==first->token);
    editor.completeFolderRelink(first->token,library);
    UI_EXPECT(!waitLoad(p) && paintBanner());
    const auto conflict=p.getRelinkRequest();
    UI_EXPECT(conflict && conflict->token!=first->token && conflict->issue==Plugin::FolderIssue::ambiguous);
    UI_EXPECT(conflict->path==bass.getFullPathName() && p.paths==previousPaths && p.library==previousLibrary);
    const auto hintFr=editor.relinkHint(conflict->issue);
    const Point<int> english{1750,177};
    gesture(editor,english,english);
    UI_EXPECT(!p.french && hintFr!=editor.relinkHint(conflict->issue));
    UI_EXPECT(editor.relinkHint(conflict->issue)!=editor.relinkHint(Plugin::FolderIssue::none));
    UI_EXPECT(screenshot(editor,previews,"04-Folder-Ambiguous"));

    editor.setSize(746,501);
    UI_EXPECT(paintBanner());
    const auto centre=(editor.relinkTarget().getCentre().toFloat()*editor.scale()).roundToInt();
    const StringArray files{concert.getFullPathName()};
    UI_EXPECT(editor.isInterestedInFileDrag(files));
    editor.fileDragEnter(files,10,200);
    editor.filesDropped(files,10,200);
    const auto outside=p.getRelinkRequest();
    UI_EXPECT(outside && outside->token==conflict->token && p.library==previousLibrary);

    // Reopening the preset between drag-enter and drop invalidates the first
    // gesture, including a chooser still referring to that previous request.
    editor.fileDragEnter(files,centre.x,centre.y);
    editor.openPresetFile(preset);
    UI_EXPECT(!waitLoad(p) && paintBanner());
    const auto current=p.getRelinkRequest();
    UI_EXPECT(current && current->token!=conflict->token);
    editor.completeFolderRelink(conflict->token,concert);
    editor.filesDropped(files,centre.x,centre.y);
    const auto afterStale=p.getRelinkRequest();
    UI_EXPECT(afterStale && afterStale->token==current->token && p.paths==previousPaths);

    editor.fileDragEnter(files,centre.x,centre.y);
    editor.filesDropped(files,centre.x,centre.y);
    UI_EXPECT(waitLoad(p) && !p.getRelinkRequest());
    UI_EXPECT(!editor.isInterestedInFileDrag(files));
    UI_EXPECT(p.paths[0]==concert.getChildFile("Bass").getChildFile(bass.getFileName()).getFullPathName());
    const auto expectedPiano=concert.getChildFile("Keys").getChildFile(piano.getFileName());
    const File actualPiano(p.paths[1]);
    UI_EXPECT(actualPiano.existsAsFile() && (actualPiano==expectedPiano
              || (actualPiano.getFileIdentifier()!=0 && actualPiano.getFileIdentifier()==expectedPiano.getFileIdentifier())));
    UI_EXPECT(!p.library.contains(concert.getFullPathName()) && p.mix.layer[0].hi==59 && p.mix.layer[1].lo==60);
    AudioBuffer<float> audio(2,256);
    for(int key:{59,60}){
        p.panic.store(true);
        MidiBuffer notes;
        notes.addEvent(MidiMessage::noteOn(1,key,.85f),0);
        p.processBlock(audio,notes);
        UI_EXPECT(p.rack.part[0].notes[key].down==(key==59) && p.rack.part[1].notes[key].down==(key==60));
        UI_EXPECT(audio.getMagnitude(0,256)>.0001f);
    }
    return true;
}
}
