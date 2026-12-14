#pragma once

namespace reborn {
bool EditorTest::regionSource(const File& examples,const File& previews) {
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto play=[&]{click(editor.previewButton().getCentre());};
    auto selectSource=[&]{click(editor.sourceModeButton().getCentre());};
    auto selectMidi=[&]{click(editor.midiModeButton().getCentre());};
    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    auto render=[&]{p.processBlock(audio,midi);};

    editor.filesDropped(StringArray{examples.getChildFile("Alternance.sfz").getFullPathName()},0,0);
    UI_EXPECT(waitLoad(p) && !editor.sourceMode && editor.regionSourceLabel(0)=="Soft.wav");
    click(editor.nextRegionButton().getCentre());
    UI_EXPECT(editor.displayedRegion()==1 && editor.regionSourceLabel(1)=="Bright.wav");
    selectSource();
    UI_EXPECT(editor.sourceMode);
    play();
    const auto cancelled=editor.sourceToken;
    UI_EXPECT(cancelled!=0 && p.sourceAuditionRunning(cancelled));
    play();render();
    UI_EXPECT(!p.sourceAuditionRunning(cancelled) && audio.getMagnitude(0,256)==0);

    play();
    const auto first=editor.sourceToken;
    UI_EXPECT(first!=0 && first!=cancelled);
    for(int block=0;block<5;++block)render();
    UI_EXPECT(p.readSourceCursor().token==first && p.readSourceCursor().region==1);
    UI_EXPECT(p.readSourceCursor().position>.01f && p.readSourceCursor().position<.02f);
    const auto visible=editor.auditionPlayhead();
    UI_EXPECT(visible.region==1 && visible.position==p.readSourceCursor().position && visible.grainCount==0);
    UI_EXPECT(p.readPlayhead().region<0 && p.zone.load()==0 && p.engine.notes[60].next==0);
    UI_EXPECT(p.inputMonitor.previewSnapshot().note<0 && !p.engine.notes[60].down);
    UI_EXPECT(p.ioStatus.read().audioActive && !p.ioStatus.read().midiActive);

    // Compare the actual output against the two source WAVs. Normalisation
    // removes gain differences; Bright contains different upper harmonics.
    auto similarity=[&](int region){
        const auto& bank=p.engine.bank;
        const auto& reference=bank.samples[bank.zones[region].sample].l;
        double dot=0,observed=0,expected=0;
        for(int i=0;i<256;++i){
            const double x=audio.getSample(0,i), y=reference[1024+i];
            dot+=x*y;observed+=x*x;expected+=y*y;
        }
        return dot/std::sqrt(observed*expected);
    };
    UI_EXPECT(audio.getMagnitude(0,256)>.01f && similarity(1)>.99 && similarity(1)>similarity(0)+.02);
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[1])));
    editor.timerCallback();
    UI_EXPECT(p.french && screenshot(editor,previews,"01-Source-Alternance"));

    // A held external key must survive leaving source mode. Play a different
    // key so the untouched C4 round robin can be checked independently.
    midi.addEvent(MidiMessage::noteOn(5,66,juce::uint8(96)),0);render();
    selectMidi();render();
    UI_EXPECT(!p.sourceAuditionRunning(first) && p.engine.notes[66].down && !editor.sourceMode);
    midi.addEvent(MidiMessage::noteOff(5,66),0);render();
    play();render();
    UI_EXPECT(editor.preview==60 && p.zone.load()==0 && p.engine.notes[60].next==1);
    play();render();
    play();render();
    UI_EXPECT(p.zone.load()==1 && p.engine.notes[60].next==2);
    play();render();

    click({320,177});click({1750,177});click({1396,278});
    editor.setSize(1120,751);
    UI_EXPECT(!p.french && editor.tab==1 && editor.zoom && editor.displayedRegion()==1);
    selectSource();play();
    const auto playing=editor.sourceToken;
    for(int i=0;i<82;++i)render();
    UI_EXPECT(p.readSourceCursor().token==playing && p.readSourceCursor().region==1);
    editor.setSize(1866,1252);editor.timerCallback();
    UI_EXPECT(screenshot(editor,previews,"02-Source-Zoom"));
    // The sample is two seconds long at 44.1 kHz.
    for(int i=0;i<270;++i)render();
    editor.timerCallback();
    UI_EXPECT(editor.sourceToken==0 && !p.sourceAuditionRunning(playing) && p.readSourceCursor().region<0);

    play();
    const auto fromEditor=editor.sourceToken;
    const auto replacement=p.startSourceAudition(0);
    UI_EXPECT(replacement!=0 && replacement!=fromEditor);
    p.stopSourceAudition(fromEditor);render();
    UI_EXPECT(p.sourceAuditionRunning(replacement) && p.readSourceCursor().region==0);
    p.panic.store(true);render();
    UI_EXPECT(!p.sourceAuditionRunning(replacement) && p.readSourceCursor().region<0);

    editor.timerCallback();play();
    const auto oldBank=editor.sourceToken;
    UI_EXPECT(oldBank!=0 && p.sourceAuditionRunning(oldBank));
    p.load(examples.getChildFile("GlassKeys.sfz").getFullPathName());
    UI_EXPECT(waitLoad(p));
    editor.timerCallback();render();
    UI_EXPECT(editor.sourceToken==0 && !p.sourceAuditionRunning(oldBank) && p.readSourceCursor().region<0);
    p.settings.curve=3;p.publish();
    UI_EXPECT(editor.displayedRegion()==0 && !editor.auditionChoice().playable());
    if(!editor.sourceMode)selectSource();
    play();
    for(int i=0;i<8;++i)render();
    UI_EXPECT(p.readSourceCursor().region==0 && audio.getMagnitude(0,256)>.01f && !p.engine.notes[60].down);
    const auto restarted=editor.sourceToken;
    p.releaseResources();editor.timerCallback();
    UI_EXPECT(!p.sourceAuditionRunning(restarted) && editor.sourceToken==0 && p.readSourceCursor().region<0);
    return true;
}
}
