#pragma once

namespace reborn {
bool EditorTest::regionBrowser(const File& examples,const File& previews) {
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(48000,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto next=[&]{click(editor.nextRegionButton().getCentre());};
    auto previous=[&]{click(editor.previousRegionButton().getCentre());};
    auto follow=[&]{click(editor.followMidiButton().getCentre());};
    auto preview=[&]{click(editor.previewButton().getCentre());};
    auto openFinder=[&]{click(editor.regionFinderAnchor().getCentre());};
    auto filter=[&](const String& query){
        editor.regionFinder->query.setText(query,false);
        editor.regionFinder->refresh();
        return editor.regionFinder->getNumRows();
    };
    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    auto render=[&]{p.processBlock(audio,midi);};
    auto send=[&](const MidiMessage& msg){midi.addEvent(msg,0);render();};
    auto selected=[&](int index,bool following){
        return editor.displayedRegion()==index && editor.regionFollow()==following;
    };

    editor.filesDropped(StringArray{examples.getChildFile("GlassKeys.sfz").getFullPathName()},0,0);
    UI_EXPECT(waitLoad(p) && selected(0,true) && p.zone.load()==0);
    UI_EXPECT(editor.regionSourceLabel(0)=="Soft.wav" && editor.regionSourceLabel(1)=="Bright.wav");
    previous();
    UI_EXPECT(selected(0,true));

    // No MIDI note has been received. Browse to Bright on the facade and verify
    // that the note from its preview really reaches the bright velocity layer.
    next();next();
    UI_EXPECT(selected(1,false) && p.zone.load()==0 && p.readPlayhead().region!=1);
    previous();
    openFinder();
    UI_EXPECT(editor.regionFinder && editor.regionFinder->isVisible());
    UI_EXPECT(editor.regionFinder->getNumRows()==2);
    UI_EXPECT(editor.regionFinder->query.keyPressed(KeyPress(KeyPress::downKey)));
    UI_EXPECT(editor.regionFinder->list.getSelectedRow()==1 && selected(0,false));
    UI_EXPECT(filter("absent-sample")==0 && filter("BRIGHT")==1);
    UI_EXPECT(screenshot(editor,previews,"03-Choisir-Region"));
    editor.regionFinder->query.onReturnKey();
    UI_EXPECT(!editor.regionFinder->isVisible() && selected(1,false));
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[1])));
    preview();
    float peak=0.f;
    for(int block=0;block<24;++block){
        render();peak=std::max(peak,audio.getMagnitude(0,256));
    }
    UI_EXPECT(peak>.001f && p.inputMonitor.previewSnapshot().note==60 && p.zone.load()==1);
    UI_EXPECT(p.engine.notes[60].velocity*127>=80.5 && p.readPlayhead().region==1);
    editor.timerCallback();
    UI_EXPECT(p.french && screenshot(editor,previews,"01-Regions-GlassKeys"));

    // This strip crosses the playhead below the header. Its waveform, trim and
    // grid are constant; its pixels should change only while its cursor moves.
    const auto strip=editor.waveBox().withTrimmedTop(48).withHeight(3);
    auto cursorMoves=[&]{
        const auto before=editor.createComponentSnapshot(strip);
        for(int i=0;i<12;++i)render();
        const auto after=editor.createComponentSnapshot(strip);
        for(int x=0;x<before.getWidth();++x)
            if(before.getPixelAt(x,1)!=after.getPixelAt(x,1))return true;
        return false;
    };
    UI_EXPECT(cursorMoves());

    // A soft external note changes the live region while Bright stays pinned.
    // Moving to Soft releases the preview key without releasing the external note.
    send(MidiMessage::noteOn(4,63,juce::uint8(34)));
    UI_EXPECT(p.zone.load()==0 && selected(1,false) && p.readPlayhead().region!=1);
    UI_EXPECT(!cursorMoves());
    previous();render();
    UI_EXPECT(selected(0,false) && editor.preview<0 && p.inputMonitor.previewSnapshot().note<0);
    UI_EXPECT(!p.engine.notes[60].down && p.engine.notes[63].down);
    previous();
    UI_EXPECT(selected(0,false));

    click({320,177});click({1750,177});click({1396,278});
    editor.setSize(1120,751);
    UI_EXPECT(editor.tab==1 && !p.french && editor.zoom && selected(0,false));
    next();
    UI_EXPECT(selected(1,false) && p.readPlayhead().region!=1);
    follow();
    UI_EXPECT(selected(0,true) && p.readPlayhead().region==0 && p.engine.notes[63].down);
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[0])));
    for(int i=0;i<32;++i)render();
    editor.setSize(1866,1252);editor.timerCallback();
    UI_EXPECT(screenshot(editor,previews,"02-Region-Follow"));

    // Follow can be disabled without stepping, then re-enabled after a real
    // MIDI region change. Browsing a layer B bank leaves layer A's choice alone.
    follow();
    send(MidiMessage::noteOn(6,67,juce::uint8(113)));
    UI_EXPECT(selected(0,false) && p.zone.load()==1 && p.readPlayhead().region!=0);
    follow();
    UI_EXPECT(selected(1,true) && p.readPlayhead().region==1);
    follow();
    openFinder();
    UI_EXPECT(editor.regionFinder->isVisible() && filter("1")==1);
    editor.regionFinder->query.onReturnKey();
    UI_EXPECT(selected(0,false) && !editor.regionFinder->isVisible());
    openFinder();
    UI_EXPECT(editor.regionFinder->isVisible() && filter("2")==1);
    editor.regionFinder->query.onEscapeKey();
    UI_EXPECT(selected(0,false) && !editor.regionFinder->isVisible());
    openFinder();
    next(); // Outside the open list: dismiss and move in a single click.
    UI_EXPECT(selected(1,false) && !editor.regionFinder->isVisible());
    p.load(names[1],1);
    UI_EXPECT(waitLoad(p) && selected(1,false) && editor.regionSourceLabel(1)=="Bright.wav");
    send(MidiMessage::noteOff(6,67));send(MidiMessage::noteOff(4,63));
    openFinder();
    UI_EXPECT(editor.regionFinder->isVisible());
    p.load(names[0]);
    UI_EXPECT(waitLoad(p));
    editor.timerCallback();
    UI_EXPECT(selected(0,true) && !editor.regionFinder->isVisible());
    return true;
}
}
