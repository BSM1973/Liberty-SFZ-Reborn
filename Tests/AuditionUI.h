#pragma once

namespace reborn {
bool EditorTest::audition(const File& examples,const File& previews) {
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(48000,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto play=[&]{click(editor.previewButton().getCentre());};
    MidiBuffer midi;
    AudioBuffer<float> audio(2,256);
    auto render=[&]{p.processBlock(audio,midi);};
    auto send=[&](const MidiMessage& msg){midi.addEvent(msg,0);render();};
    auto level=[&]{
        float peak=0;
        for(int i=0;i<16;++i){render();peak=std::max(peak,audio.getMagnitude(0,256));}
        return peak;
    };
    auto wheel=[&](Point<int> pt) {
        const auto now=juce::Time::getCurrentTime();
        const auto pos=pt.toFloat()*editor.scale();
        MouseEvent ev(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys{},1,0,0,0,0,
                      &editor,&editor,now,pos,now,0,false);
        MouseWheelDetails w{};w.deltaY=1.f;editor.mouseWheelMove(ev,w);
    };
    auto recordedVelocity=[&]{return roundToInt(p.engine.notes[60].velocity*127);};

    editor.filesDropped(StringArray{examples.getChildFile("GlassKeys.sfz").getFullPathName()},0,0);
    UI_EXPECT(waitLoad(p) && p.zone.load()==0 && p.engine.bank.zones.size()==2);
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[0])));
    const auto soft=editor.auditionChoice();
    UI_EXPECT(soft.playable() && soft.note==60);
    play();
    UI_EXPECT(level()>.001f && editor.preview==60 && p.engine.notes[60].down);
    UI_EXPECT(recordedVelocity()>=1 && recordedVelocity()<=80 && p.zone.load()==0);
    UI_EXPECT(p.inputMonitor.previewSnapshot().note==60);
    editor.timerCallback();
    UI_EXPECT(p.french && screenshot(editor,previews,"01-Preecoute-GlassKeys"));

    // Start in compact Play, then reach Stop from its expanded waveform.
    click({1396,278});
    UI_EXPECT(editor.zoom && editor.previewButton().getY()>editor.waveBox().getBottom());
    play();render();
    UI_EXPECT(editor.preview<0 && !p.engine.notes[60].down);
    const auto cutoff=editor.val(Cutoff);
    wheel({1088,913});
    UI_EXPECT(editor.val(Cutoff)==cutoff);

    // GlassKeys' soft zone cannot sound with the Fixed (127) velocity curve.
    p.settings.curve=3;p.publish();
    const auto impossible=editor.auditionChoice();
    UI_EXPECT(!impossible.playable() && impossible.problem==AuditionChoice::Problem::noVelocity);
    UI_EXPECT(editor.auditionHint(impossible)==String::fromUTF8("Vélocité hors plage"));
    play();render();
    UI_EXPECT(editor.preview<0 && !p.engine.notes[60].down && p.inputMonitor.previewSnapshot().note<0);
    p.settings.curve=0;p.publish();

    send(MidiMessage::noteOn(4,64,juce::uint8(122)));
    send(MidiMessage::noteOff(4,64));
    UI_EXPECT(p.zone.load()==1 && readyWave(editor.waveData(p.engine.bank.zones[1])));
    click({320,177});click({1750,177});click({1396,278});
    UI_EXPECT(editor.tab==1 && !p.french && editor.zoom);
    editor.setSize(1120,751);
    click(editor.loopButton().getCentre());click(editor.reverseButton().getCentre());
    UI_EXPECT(p.published.loop && p.published.reverse);
    const auto selected=editor.auditionChoice();
    UI_EXPECT(selected.note==60 && selected.velocity>0);
    const auto start=editor.val(Start),end=editor.val(End);
    play();
    UI_EXPECT(level()>.001f && p.engine.cfg.loop && p.engine.cfg.reverse);
    UI_EXPECT(editor.preview==60 && p.zone.load()==1 && recordedVelocity()>=81 && recordedVelocity()<=127);
    UI_EXPECT(p.position.load()>.5f && editor.val(Start)==start && editor.val(End)==end);
    wheel({590,890});UI_EXPECT(editor.val(Start)==start);
    editor.setSize(1866,1252);editor.timerCallback();
    UI_EXPECT(screenshot(editor,previews,"02-Audition-Zoom"));

    // Releasing the preview must leave an external owner of the same key playing.
    send(MidiMessage::noteOn(7,60,juce::uint8(114)));
    play();render();
    UI_EXPECT(editor.preview<0 && p.engine.notes[60].down);
    send(MidiMessage::noteOff(7,60));
    UI_EXPECT(!p.engine.notes[60].down);

    // Load B, then replace A directly while the preview is held. The unrelated
    // external note in the unchanged second layer must retain its owner.
    p.load(names[1],1);UI_EXPECT(waitLoad(p));
    send(MidiMessage::noteOn(8,67,juce::uint8(115)));
    play();render();
    UI_EXPECT(editor.preview==60 && p.rack.part[1].notes[67].down);
    p.load(names[0]);UI_EXPECT(waitLoad(p));
    editor.timerCallback();render();
    UI_EXPECT(editor.preview<0 && p.inputMonitor.previewSnapshot().note<0);
    UI_EXPECT(p.rack.part[1].notes[67].down && !p.rack.part[1].notes[60].down);
    send(MidiMessage::noteOff(8,67));
    UI_EXPECT(!p.rack.part[1].notes[67].down);
    return true;
}
}
