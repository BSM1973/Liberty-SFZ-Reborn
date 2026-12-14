#pragma once

namespace reborn {
bool EditorTest::librarySearch(const File& previews) {
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(44100,256);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto search=[&](const String& query){
        editor.search.selectAll();
        editor.search.insertTextAtCaret(query);
        editor.filterList();
    };
    auto only=[&](const String& path){
        editor.filterList();
        return editor.rows.size()==1 && p.library[editor.rows.front()]==path;
    };
    auto nextCategory=[&]{
        const auto pos=editor.libraryCategory().getCentre().toFloat();
        const auto now=juce::Time::getCurrentTime();
        MouseEvent event(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys{},
                         1,0,0,0,0,&editor,&editor,now,pos,now,0,false);
        MouseWheelDetails wheel{};
        wheel.deltaY=1;
        editor.mouseWheelMove(event,wheel);
    };

    UI_EXPECT(p.french);
    search("ATMOSPHERIC"); UI_EXPECT(only("Nocturne Air"));
    search("nApPe atmospherique"); UI_EXPECT(only("Nocturne Air"));
    const auto combiningAcute=String::charToString(0x301);
    search("feutre"+combiningAcute+" Aurora"); UI_EXPECT(only("Aurora Felt"));
    search("atlas    GRANULAIRE"); UI_EXPECT(only("Glass Atlas"));
    click({187,522});
    UI_EXPECT(waitLoad(p) && p.paths[0]=="Glass Atlas");
    nextCategory();
    UI_EXPECT(editor.category==1 && editor.rows.empty());
    nextCategory();
    UI_EXPECT(editor.category==2 && only("Glass Atlas"));
    click({336,278});
    UI_EXPECT(editor.favourites && editor.rows.empty());
    click({1790,278});
    UI_EXPECT(only("Glass Atlas") && p.favs.contains("Glass Atlas"));
    search("Texture granulaire");
    UI_EXPECT(only("Glass Atlas") && editor.librarySubtitle(1)=="Texture granulaire");
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[0])));
    UI_EXPECT(screenshot(editor,previews,"01-Recherche-Glass-Atlas"));

    // Both snapshots cover just the central category line. This catches the
    // stale English text even when the sidebar and the current card translate.
    const Rectangle<int> subtitleArea(424,337,320,26);
    const auto frenchSubtitle=editor.createComponentSnapshot(subtitleArea);
    click({1750,177});
    UI_EXPECT(!p.french && editor.search.getText()=="Texture granulaire" && only("Glass Atlas"));
    UI_EXPECT(editor.librarySubtitle(1).equalsIgnoreCase("Granular texture"));
    const auto englishSubtitle=editor.createComponentSnapshot(subtitleArea);
    int changedPixels=0;
    for(int y=0;y<subtitleArea.getHeight();++y)
        for(int x=0;x<subtitleArea.getWidth();++x)
            if(frenchSubtitle.getPixelAt(x,y)!=englishSubtitle.getPixelAt(x,y))++changedPixels;
    UI_EXPECT(changedPixels>20);
    search("granular atlas");
    UI_EXPECT(only("Glass Atlas") && screenshot(editor,previews,"02-Library-Glass-Atlas"));

    StereoExample example;
    UI_EXPECT(example.write());
    const auto folder=example.dir.getChildFile(String::fromUTF8("Prises d’été"));
    UI_EXPECT(folder.createDirectory().wasOk());
    UI_EXPECT(example.dir.getChildFile("Pulse.wav").copyFileTo(folder.getChildFile("Pulse.wav")));
    const auto evening=folder.getChildFile(String::fromUTF8("Nacré du soir.sfz"));
    const auto morning=folder.getChildFile(String::fromUTF8("Nacré du jour.sfz"));
    const String mapping="<region> key=60 sample=Pulse.wav";
    UI_EXPECT(evening.replaceWithText(mapping) && morning.replaceWithText(mapping));
    const auto path=evening.getFullPathName();
    editor.filesDropped(StringArray{path,morning.getFullPathName()},0,0);
    UI_EXPECT(waitLoad(p) && p.paths[0]==path && editor.category==0 && !editor.favourites);
    search("SOIR   ETE nacre"); UI_EXPECT(only(path));
    search(path); UI_EXPECT(only(path));
    const auto unaccented=folder.getChildFile("Nacre du soir.sfz");
    UI_EXPECT(unaccented.replaceWithText(mapping));
    editor.filesDropped(StringArray{path,unaccented.getFullPathName()},0,0);
    UI_EXPECT(waitLoad(p));
    search("nacre du soir"); UI_EXPECT(editor.rows.size()==2);
    search(path); UI_EXPECT(only(path));
    search(unaccented.getFullPathName()); UI_EXPECT(only(unaccented.getFullPathName()));
    search("nacre clarinette"); UI_EXPECT(editor.rows.empty());
    editor.search.clear();
    editor.filterList();
    UI_EXPECT(editor.search.isEmpty() && editor.rows.size()==8);
    return true;
}
}
