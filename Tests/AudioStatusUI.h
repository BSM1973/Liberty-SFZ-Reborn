#pragma once

namespace reborn {
bool EditorTest::audioStatus(const File& previews) {
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    Editor editor(p);
    editor.setSize(1866,1252);
    auto status=[&]{return p.ioStatus.read();};
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    const auto badge=editor.statusButton().getCentre();
    auto lamps=[&]{
        const Rectangle<int> area(1399,61,86,15);
        const auto image=editor.createComponentSnapshot(area);
        return std::array<Colour,2>{image.getPixelAt(1405-area.getX(),68-area.getY()),
                                    image.getPixelAt(1477-area.getX(),68-area.getY())};
    };
    UI_EXPECT(!status().prepared && status().sampleRate==0 && !editor.statusOpen);
    p.prepareToPlay(48000,512);
    UI_EXPECT(status().prepared && status().sampleRate==48000 && status().blockFrames==0);
    MidiBuffer midi;
    AudioBuffer<float> audio(2,256);
    auto render=[&]{p.processBlock(audio,midi);};
    auto send=[&](const MidiMessage& msg){midi.addEvent(msg,0);render();};
    // 213 ms of real audio processing outlasts either lamp's 160 ms hold.
    auto advance=[&]{for(int block=0;block<40;++block)render();};
    render();
    UI_EXPECT(status().blockFrames==256 && !status().midiActive && !status().audioActive);
    click(badge);
    UI_EXPECT(editor.statusOpen && p.french && screenshot(editor,previews,"01-Etat-Silence"));
    click({1210,177}); // The Layers tab is underneath the open panel.
    UI_EXPECT(editor.statusOpen && editor.tab==0);
    const auto idle=lamps();

    send(MidiMessage::programChange(1,2));
    UI_EXPECT(!status().midiActive && !status().audioActive);
    send(MidiMessage::controllerEvent(1,1,93));
    UI_EXPECT(status().midiActive && !status().audioActive && audio.getMagnitude(0,256)==0);
    const auto midiOnly=lamps();
    UI_EXPECT(midiOnly[0]!=idle[0] && midiOnly[1]==idle[1]);
    advance();
    UI_EXPECT(!status().midiActive && !status().audioActive);

    // Clicking an underlying command outside the popover dismisses it and
    // performs that command in the same gesture, including at a reduced scale.
    editor.setSize(1120,751);
    click({1635,68});
    UI_EXPECT(!editor.statusOpen && p.settings.mute);
    send(MidiMessage::noteOn(5,60,juce::uint8(110)));
    advance();
    UI_EXPECT(p.engine.notes[60].down && audio.getMagnitude(0,256)==0 && !status().audioActive);
    send(MidiMessage::pitchWheel(5,8192));
    UI_EXPECT(status().midiActive && !status().audioActive);
    click({1635,68});advance();
    UI_EXPECT(p.engine.notes[60].down && audio.getMagnitude(0,256)>.001f);
    UI_EXPECT(!status().midiActive && status().audioActive);
    click({1750,177});click({1396,278});click(badge);
    UI_EXPECT(!p.french && editor.zoom && editor.statusOpen);
    editor.setSize(1866,1252);
    render();
    const auto audioOnly=lamps();
    UI_EXPECT(audioOnly[0]==idle[0] && audioOnly[1]!=idle[1]);
    send(MidiMessage::channelPressureChange(5,50));
    UI_EXPECT(status().midiActive && status().audioActive);
    editor.timerCallback();
    UI_EXPECT(screenshot(editor,previews,"02-Status-Playing"));
    UI_EXPECT(editor.keyPressed(KeyPress(KeyPress::escapeKey)) && !editor.statusOpen && editor.zoom);
    click(badge);click(badge);UI_EXPECT(!editor.statusOpen);
    click(badge);click(editor.statusClose().getCentre());UI_EXPECT(!editor.statusOpen);
    click({1396,278});
    send(MidiMessage::allSoundOff(5));advance();

    // On-screen keyboard and preview each pass through the same MIDI meter.
    const Point<int> key{editor.keyBox(24).getCentreX(),1164};
    click(key);render();
    UI_EXPECT(status().midiActive);
    advance();
    UI_EXPECT(!status().midiActive);
    click({501,683});render();
    UI_EXPECT(editor.preview>=0 && p.engine.notes[editor.preview].down && status().midiActive);
    click({501,683});render();
    UI_EXPECT(editor.preview<0);
    p.releaseResources();
    UI_EXPECT(!status().prepared && status().blockFrames==0 && status().sampleRate==0);
    UI_EXPECT(!status().midiActive && !status().audioActive);
    p.prepareToPlay(96000,1024);
    UI_EXPECT(status().prepared && status().sampleRate==96000 && status().blockFrames==0);
    audio.setSize(2,137);
    render();
    UI_EXPECT(status().blockFrames==137 && !status().midiActive && !status().audioActive);
    return true;
}
}
