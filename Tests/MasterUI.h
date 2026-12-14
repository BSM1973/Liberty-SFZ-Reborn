#pragma once

namespace reborn {
bool EditorTest::masterPanel(const File& previews) {
    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(48000,256);
    Editor editor(p);
    editor.setSize(1866,1252);
    const Point<int> speaker{1635,68},knob{1782,68},readout{1697,82};
    auto click=[&](Point<int> point,int clicks=1){gesture(editor,point,point,clicks);};
    auto wheel=[&](Point<int> point,float delta,bool fine=false){
        const auto now=juce::Time::getCurrentTime();
        const auto pos=point.toFloat()*editor.scale();
        const auto mods=ModifierKeys(fine?ModifierKeys::shiftModifier:0);
        MouseEvent ev(Desktop::getInstance().getMainMouseSource(),pos,mods,1,0,0,0,0,
                      &editor,&editor,now,pos,now,0,false);
        MouseWheelDetails w{};w.deltaY=delta;
        editor.mouseWheelMove(ev,w);
    };
    auto gainIs=[&](float db){return std::abs(editor.val(Master)-db)<.002f;};
    auto* master=p.params[Master];
    auto automate=[&](float db){master->setValue(master->convertTo0to1(db));};

    struct HostGestures final : AudioProcessorParameter::Listener {
        explicit HostGestures(AudioProcessorParameter& param):watched(param){watched.addListener(this);}
        ~HostGestures() override {watched.removeListener(this);}
        void parameterValueChanged(int,float) override {if(!open)valid=false;++values;}
        void parameterGestureChanged(int,bool begin) override {
            if(begin==open)valid=false;
            open=begin;
            if(begin)++starts;else ++ends;
        }
        AudioProcessorParameter& watched;
        int starts=0,ends=0,values=0;
        bool open=false,valid=true;
    };
    UI_EXPECT(p.french && gainIs(0) && !p.settings.mute);
    {
        HostGestures host(*master);
        gesture(editor,knob,knob.translated(0,40));
        UI_EXPECT(editor.val(Master)<-1.f);
        click(knob,2);
        UI_EXPECT(gainIs(0));
        editor.setSize(1120,751);
        click({1396,278});
        UI_EXPECT(editor.zoom);
        gesture(editor,readout,readout.translated(0,50));
        UI_EXPECT(editor.val(Master)<-1.f);
        click(readout,2);
        wheel(readout,-1);wheel(knob,1,true);
        UI_EXPECT(gainIs(-.9f) && host.valid && !host.open && host.starts==host.ends && host.starts==6 && host.values>=6);
    }
    // Host automation must repaint both the dB readout and the pointer.
    editor.setSize(1866,1252);
    auto changed=[&](Rectangle<int> crop,float db){
        const auto previous=editor.createComponentSnapshot(crop);
        automate(db);
        const auto current=editor.createComponentSnapshot(crop);
        int count=0;
        for(int y=0;y<current.getHeight();++y)
            for(int x=0;x<current.getWidth();++x)
                if(current.getPixelAt(x,y)!=previous.getPixelAt(x,y))++count;
        return count>12;
    };
    UI_EXPECT(changed({1656,68,85,25},-18.7f));
    UI_EXPECT(changed({1754,37,56,59},-6.3f) && gainIs(-6.3f));

    // Measure both channels after the actual layer pan, gain and output processing.
    p.mix.layer[0].pan=-65;
    p.publish();
    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    auto render=[&]{p.processBlock(audio,midi);};
    const Rectangle<int> meterTracks(1666,95,66,11);
    const auto unlit=editor.createComponentSnapshot(meterTracks);
    render();
    UI_EXPECT(audio.getMagnitude(0,256)==0 && p.outputMeter.read()[0]==0 && p.outputMeter.read()[1]==0);
    midi.addEvent(MidiMessage::noteOn(1,60,.85f),0);
    std::array<float,2> rendered{};
    for(int block=0;block<8;++block){
        render();
        for(int ch=0;ch<2;++ch)
            rendered[ch]=std::max(rendered[ch],audio.getMagnitude(ch,0,256));
    }
    const auto metered=p.outputMeter.read();
    UI_EXPECT(rendered[0]>rendered[1]*1.7f && rendered[1]>.0001f);
    // Eight buffers span 43 ms. At 30 dB/s the oldest peak can have fallen by 1.3 dB.
    for(int ch=0;ch<2;++ch)
        UI_EXPECT(metered[ch]>=rendered[ch]*.80f && metered[ch]<=rendered[ch]+.00001f);
    editor.timerCallback();
    UI_EXPECT(editor.masterPeaks[0]>editor.masterPeaks[1]*1.5f && editor.masterPeaks[1]>0);
    const auto lit=editor.createComponentSnapshot(meterTracks);
    int litPixels=0;
    for(int y=0;y<lit.getHeight();++y)
        for(int x=0;x<lit.getWidth();++x)
            if(lit.getPixelAt(x,y)!=unlit.getPixelAt(x,y))++litPixels;
    UI_EXPECT(litPixels>8);
    click({1396,278});
    UI_EXPECT(!editor.zoom && screenshot(editor,previews,"01-Master-Francais"));

    // Muting must work while zoomed, including after changing languages. Keep
    // the same note down so unmuting exercises the original voice and effects.
    click({1750,177});click({1396,278});click(speaker);
    UI_EXPECT(!p.french && editor.zoom && p.published.mute && gainIs(-6.3f));
    render();render();
    UI_EXPECT(audio.getMagnitude(0,256)==0 && p.engine.notes[60].down);
    editor.timerCallback();
    UI_EXPECT(screenshot(editor,previews,"02-Master-English"));
    MemoryBlock session,preset;
    p.getStateInformation(session);p.writeState(preset,true);
    click(speaker);
    render();render();
    UI_EXPECT(!p.published.mute && gainIs(-6.3f) && p.engine.notes[60].down && audio.getMagnitude(0,256)>.001f);

    for(bool usingPreset : {true,false}){
        if(p.settings.mute)click(speaker);
        automate(4.f);
        const auto& saved=usingPreset?preset:session;
        if(usingPreset)p.readState(saved.getData(),int(saved.getSize()),true);
        else p.setStateInformation(saved.getData(),int(saved.getSize()));
        UI_EXPECT(waitLoad(p) && p.published.mute && gainIs(-6.3f));
    }
    return true;
}
}
