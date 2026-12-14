#pragma once

namespace reborn {
bool EditorTest::libraryBrowser(const File& previews) {
    StereoExample example;
    UI_EXPECT(example.write());
    auto makeBank=[&](String folder,String name,int key){
        const auto location=example.dir.getChildFile(folder);
        const auto file=location.getChildFile(name);
        if(location.createDirectory().failed())return String{};
        const auto wave=location.getChildFile("Pulse.wav");
        if(!wave.existsAsFile() && !example.dir.getChildFile("Pulse.wav").copyFileTo(wave))return String{};
        const auto region="<region> key="+String(key)+" offset=40960 end=163839 sample=Pulse.wav";
        return file.replaceWithText(region)?file.getFullPathName():String{};
    };
    const auto studio=makeBank("Studio/Keys","Velvet Keys.sfz",60);
    const auto stage=makeBank("Stage/Keys","Velvet Keys.sfz",61);
    const auto pad=makeBank("Studio","Air Pad.sfz",62);
    UI_EXPECT(studio.isNotEmpty() && stage.isNotEmpty() && pad.isNotEmpty());

    auto processor=std::make_unique<Plugin>();
    auto& p=*processor;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto search=[&](String text){editor.search.setText(text);editor.filterList();};
    auto visible=[&]{
        editor.filterList();
        StringArray paths;
        for(int i:editor.rows)paths.add(p.library[i]);
        return paths;
    };
    auto categoryWheel=[&](float delta){
        const auto pos=editor.libraryCategory().getCentre().toFloat()*editor.scale();
        const auto time=juce::Time::getCurrentTime();
        MouseEvent event(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys{},
                         1,0,0,0,0,&editor,&editor,time,pos,time,0,false);
        MouseWheelDetails movement{};
        movement.deltaY=delta;
        editor.mouseWheelMove(event,movement);
    };
    const auto ignored=example.dir.getChildFile("Pulse.wav").getFullPathName();
    const StringArray files{ignored,studio,stage,studio,pad};
    UI_EXPECT(!editor.isInterestedInFileDrag(StringArray{ignored}) && editor.isInterestedInFileDrag(files));
    editor.filesDropped(files,0,0);
    UI_EXPECT(waitLoad(p) && p.library.size()==8 && p.paths[0]==studio);
    const int studioId=p.library.indexOf(studio),stageId=p.library.indexOf(stage);
    UI_EXPECT(studioId>=5 && stageId!=studioId && p.label(studioId)==p.label(stageId));
    UI_EXPECT(editor.librarySubtitle(studioId).contains("Studio") && editor.librarySubtitle(stageId).contains("Stage"));

    for(int i=0;i<6;++i)categoryWheel(1);
    const StringArray banks{studio,stage,pad}, twins{studio,stage};
    UI_EXPECT(editor.category==6 && visible()==banks);
    search("vELvet");
    UI_EXPECT(visible()==twins && editor.libraryCounter()=="01  /  02");
    click({332,522});
    click({336,278});
    UI_EXPECT(editor.favourites && visible()==StringArray{studio});
    search("not-a-bank");
    UI_EXPECT(visible().isEmpty());
    click({1792,436});
    UI_EXPECT(p.paths[0]==studio);
    search("");
    UI_EXPECT(visible()==StringArray{studio});
    click({336,278});
    search("Velvet");
    UI_EXPECT(visible()==twins);
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[0])));
    UI_EXPECT(screenshot(editor,previews,"01-Bibliotheque"));

    click({1260,177});click({449,437});
    UI_EXPECT(editor.tab==5 && editor.target==1 && editor.activeLibraryId()<0);
    click({1790,278});
    UI_EXPECT(p.favs==StringArray{studio});
    // When the layer is empty, the back arrow selects the last matching bank.
    click({1501,436});
    UI_EXPECT(waitLoad(p) && p.paths[0]==studio && p.paths[1]==stage && editor.activeLibraryId()==stageId);
    click({1790,278});
    UI_EXPECT(p.favs.contains(studio) && p.favs.contains(stage));
    click({1792,436});
    UI_EXPECT(waitLoad(p) && p.paths[1]==studio);
    click({1501,436});
    UI_EXPECT(waitLoad(p) && p.paths[1]==stage && editor.libraryCounter()=="02  /  02");
    editor.setSize(1120,751);
    click({1792,436});click({1792,436});
    UI_EXPECT(waitLoad(p) && p.paths[1]==stage);
    editor.setSize(1866,1252);

    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1,61,.9f),0);
    p.processBlock(audio,midi);
    UI_EXPECT(p.rack.part[1].voice[0].key==61 && p.engine.voice[0].key<0);
    UI_EXPECT(audio.getMagnitude(1,0,256)>.0001f);
    click({1750,177});
    UI_EXPECT(!p.french && screenshot(editor,previews,"02-Library"));

    // Keep an existing query while the host restores the same files in a different order.
    search("Stage");
    UI_EXPECT(visible()==StringArray{stage});
    MemoryBlock original,reordered;
    p.getStateInformation(original);
    auto xml=AudioProcessor::getXmlFromBinary(original.getData(),int(original.getSize()));
    UI_EXPECT(xml!=nullptr);
    auto* first=xml->getChildByName("file");
    UI_EXPECT(first && first->getStringAttribute("path")==studio);
    xml->removeChildElement(first,false);
    xml->addChildElement(first);
    AudioProcessor::copyXmlToBinary(*xml,reordered);
    p.setStateInformation(reordered.getData(),int(reordered.getSize()));
    UI_EXPECT(waitLoad(p) && p.library.size()==8 && p.library.indexOf(stage)!=stageId);
    UI_EXPECT(visible()==StringArray{stage});
    UI_EXPECT(editor.activeLibraryId()==p.library.indexOf(stage) && p.paths[0]==studio && p.paths[1]==stage);
    return true;
}
}
