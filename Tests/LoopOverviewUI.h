#pragma once

namespace reborn {
bool EditorTest::loopOverview(const File& examples,const File& previews) {
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto next=[&]{click(editor.nextRegionButton().getCentre());};
    auto loopButton=[&]{click(editor.loopButton().getCentre());};
    auto source=[&]{click(editor.sourceModeButton().getCentre());};
    auto midi=[&]{click(editor.midiModeButton().getCentre());};
    auto plan=[&]{
        const auto& region=p.engine.bank.zones[size_t(editor.displayedRegion())];
        const auto& sample=p.engine.bank.samples[size_t(region.sample)];
        return editor.waveLoop(region,region.sourceRange(sample.size()));
    };
    using Kind=PlaybackLoop::Kind;
    auto matches=[&](Kind kind,int first,int limit){
        const auto current=plan();
        return current.kind==kind && current.range.first==first && current.range.limit==limit;
    };
    auto caption=[&]{return editor.loopCaption(plan().kind);};
    auto dragStart=[&](int fromPercent,int toPercent){
        const int y=editor.waveBox().getBottom()-10;
        gesture(editor,{editor.waveX(fromPercent*.01),y},{editor.waveX(toPercent*.01),y});
    };
    // Capture only the painted bracket row, without the caption or waveform header.
    auto bracket=[&]{
        const int left=editor.waveX(0),right=editor.waveX(1);
        return editor.createComponentSnapshot({left,editor.waveBox().getBottom()-22,right-left+1,1});
    };
    auto differsAt=[&](const Image& a,const Image& b,double fraction){
        const int x=editor.waveX(fraction)-editor.waveX(0);
        return a.getPixelAt(x,0)!=b.getPixelAt(x,0);
    };

    editor.filesDropped(StringArray{examples.getChildFile("Boucles.sfz").getFullPathName()},0,0);
    UI_EXPECT(waitLoad(p) && editor.tab==0 && p.french && editor.displayedRegion()==0);
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[0])));
    UI_EXPECT(matches(Kind::sfzSustain,11025,33075) && caption().contains("tenue"));
    const auto sustainBracket=bracket();
    source();
    UI_EXPECT(!plan().active() && caption().isEmpty());
    const auto hidden=bracket();
    UI_EXPECT(!differsAt(sustainBracket,hidden,.12) && differsAt(sustainBracket,hidden,.125));
    UI_EXPECT(differsAt(sustainBracket,hidden,.25) && differsAt(sustainBracket,hidden,.375));
    UI_EXPECT(!differsAt(sustainBracket,hidden,.38));
    midi();

    // Hold the preview beyond the authored end. The playback cursor has wrapped
    // inside the same interval that the Play page marked before triggering it.
    click(editor.previewButton().getCentre());
    AudioBuffer<float> audio(2,256);
    MidiBuffer notes;
    for(int i=0;i<148;++i)p.processBlock(audio,notes);
    const auto cursor=p.readPlayhead();
    UI_EXPECT(cursor.region==0 && cursor.position>=.125f && cursor.position<.375f);
    editor.timerCallback();
    UI_EXPECT(screenshot(editor,previews,"01-Boucle-SFZ-Tenue"));
    click(editor.previewButton().getCentre());
    p.processBlock(audio,notes);

    click({320,177});next();
    UI_EXPECT(editor.tab==1 && editor.displayedRegion()==1);
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[1])));
    UI_EXPECT(matches(Kind::sfzContinuous,22050,44100) && caption().contains("continue"));
    click({1750,177});click({1396,278});
    UI_EXPECT(!p.french && editor.zoom && caption().contains("continuous"));
    dragStart(0,40);
    UI_EXPECT(matches(Kind::sfzContinuous,35280,44100));
    loopButton();
    UI_EXPECT(matches(Kind::forcedSFZ,35280,44100) && caption().contains("forced"));
    loopButton();
    dragStart(40,55);
    UI_EXPECT(!plan().active() && caption().isEmpty());
    loopButton();
    UI_EXPECT(matches(Kind::trim,48510,88200) && caption().contains("Next note"));
    source();
    UI_EXPECT(matches(Kind::trim,48510,88200) && caption().contains("Source"));

    // Source repeats the entire trim even when it overlaps a valid authored loop.
    dragStart(55,20);
    UI_EXPECT(matches(Kind::trim,17640,88200));
    const auto sourceBracket=bracket();
    loopButton();
    const auto sourceOff=bracket();
    UI_EXPECT(!plan().active() && !differsAt(sourceBracket,sourceOff,.18));
    UI_EXPECT(differsAt(sourceBracket,sourceOff,.23) && differsAt(sourceBracket,sourceOff,.85));
    loopButton();
    UI_EXPECT(screenshot(editor,previews,"02-Source-Loop-Zoom"));

    midi();
    UI_EXPECT(matches(Kind::forcedSFZ,22050,44100));
    p.settings.mode=1;p.publish();
    UI_EXPECT(!plan().active() && caption().isEmpty());
    source();
    UI_EXPECT(matches(Kind::trim,17640,88200));
    return true;
}
}
