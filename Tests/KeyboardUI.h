#pragma once

namespace reborn {
bool EditorTest::keyboardPanel(const File& previews) {
    auto instance=std::make_unique<Plugin>();
    auto& p=*instance;
    p.prepareToPlay(48000,256);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    MidiBuffer midi;
    AudioBuffer<float> audio(2,256);
    auto render=[&]{p.processBlock(audio,midi);};
    auto send=[&](const MidiMessage& message){midi.addEvent(message,0);render();};

    // Test the footprint of every black accidental, including the white key
    // exposed immediately below it. The original drawing starts at C2.
    UI_EXPECT(editor.oct==2 && editor.hit(205,1165)==-1 && editor.hit(1646,1165)==-1);
    UI_EXPECT(editor.hit(253,1100)==36 && editor.hit(268,1100)==37 && editor.hit(297,1100)==38);
    UI_EXPECT(editor.hit(268,1165)==36 && editor.hit(284,1165)==38);
    for(int k=0;k<36;++k){
        const auto key=editor.keyBox(k);
        UI_EXPECT(editor.hit(key.getCentreX(),MidiMessage::isMidiNoteBlack(k)?1102:1165)==36+k);
    }
    const auto cLabel=editor.keyBox(0).withTrimmedTop(78).withHeight(23);
    const auto defaultLabel=editor.createComponentSnapshot(cLabel);
    for(int i=0;i<6;++i)click({1773,1151});
    UI_EXPECT(editor.oct==7 && editor.hit(224,1165)==96);
    UI_EXPECT(editor.hit(editor.keyBox(31).getCentreX(),1165)==127);
    UI_EXPECT(editor.hit(editor.keyBox(32).getCentreX(),1102)==-1 && editor.hit(1640,1165)==-1);
    const auto highLabel=editor.createComponentSnapshot(cLabel);
    int different=0;
    for(int y=0;y<highLabel.getHeight();++y)
        for(int x=0;x<highLabel.getWidth();++x)
            if(defaultLabel.getPixelAt(x,y)!=highLabel.getPixelAt(x,y))++different;
    UI_EXPECT(different>10);
    for(int i=0;i<9;++i)click({1702,1151});
    UI_EXPECT(editor.oct==-1 && editor.hit(224,1165)==0);
    for(int i=0;i<3;++i)click({1773,1151});
    UI_EXPECT(editor.oct==2);

    const Rectangle<int> surface(206,1083,1440,108);
    auto snapshot=[&]{return editor.createComponentSnapshot(surface);};
    auto pixel=[&](const Image& image,int x,int y){return image.getPixelAt(x-surface.getX(),y-surface.getY());};
    auto distance=[](Colour a,Colour b){
        return std::abs(int(a.getRed())-b.getRed())+std::abs(int(a.getGreen())-b.getGreen())+
               std::abs(int(a.getBlue())-b.getBlue());
    };
    const auto idle=snapshot();
    send(MidiMessage::noteOn(10,36,juce::uint8(99)));
    const auto held=snapshot();
    const auto idleWhite=pixel(idle,231,1162),heldWhite=pixel(held,231,1162);
    UI_EXPECT(distance(idleWhite,heldWhite)>35);
    // This pixel lies over C's white shape but belongs to the top of C sharp.
    UI_EXPECT(distance(pixel(idle,265,1105),pixel(held,265,1105))<8);
    send(MidiMessage::controllerEvent(10,64,127));
    send(MidiMessage::noteOff(10,36));
    send(MidiMessage::noteOn(2,37,juce::uint8(86)));
    send(MidiMessage::noteOn(2,55,juce::uint8(100)));
    const auto chord=snapshot();
    const auto pedalWhite=pixel(chord,231,1162);
    UI_EXPECT(distance(pedalWhite,idleWhite)>35 && distance(pedalWhite,heldWhite)>35);
    UI_EXPECT(distance(pixel(chord,265,1105),pixel(idle,265,1105))>35);
    UI_EXPECT(screenshot(editor,previews,"01-Clavier-MIDI"));
    click({1750,177});
    UI_EXPECT(!p.french && screenshot(editor,previews,"02-MIDI-Keys"));
    send(MidiMessage::controllerEvent(10,64,0));
    const auto lifted=snapshot();
    UI_EXPECT(distance(pixel(lifted,231,1162),idleWhite)<8);
    UI_EXPECT(distance(pixel(lifted,265,1105),pixel(chord,265,1105))<8);
    send(MidiMessage::allSoundOff(2));

    // Measure the fundamental of the actual rendered factory piano while
    // dragging one mouse press from C4 to G4 at the default plug-in size.
    editor.set(Attack,0);editor.set(Release,1);editor.set(Motion,0);
    std::fill_n(p.settings.fx,FxCount,false);
    p.settings.routes=0;
    p.publish();
    editor.setSize(1120,751);
    Point<int> c(editor.keyBox(24).getCentreX(),1163),g(editor.keyBox(31).getCentreX(),1163);
    const auto time=juce::Time::getCurrentTime();
    auto eventAt=[&](Point<int> position,bool dragging){
        const auto down=c.toFloat()*editor.scale();
        return MouseEvent(Desktop::getInstance().getMainMouseSource(),position.toFloat()*editor.scale(),
                          ModifierKeys::leftButtonModifier,1,0,0,0,0,&editor,&editor,time,down,time,1,dragging);
    };
    auto pitch=[&]{
        for(int i=0;i<12;++i)render();
        int crossings=0;
        float previous=audio.getSample(0,255);
        for(int i=0;i<48;++i){
            render();
            for(int j=0;j<audio.getNumSamples();++j){
                const float sample=audio.getSample(0,j);
                if(previous<=0 && sample>0)++crossings;
                previous=sample;
            }
        }
        return crossings*(48000./(48*256));
    };
    editor.mouseDown(eventAt(c,false));
    UI_EXPECT(std::abs(pitch()-261.63)<10);
    editor.mouseDrag(eventAt(g,true));
    UI_EXPECT(std::abs(pitch()-392.00)<10 && !p.engine.notes[60].down && p.engine.notes[67].down);
    editor.mouseUp(eventAt(g,true));render();
    UI_EXPECT(!p.engine.notes[67].down);

    // Independent owners of C4: external channel 1, preview and mouse.
    send(MidiMessage::noteOn(1,60,juce::uint8(100)));
    click({501,683});render();
    UI_EXPECT(editor.preview==60);
    editor.mouseDown(eventAt(c,false));render();
    send(MidiMessage::noteOff(1,60));
    UI_EXPECT(p.engine.notes[60].down);
    editor.mouseUp(eventAt(c,true));render();
    UI_EXPECT(p.engine.notes[60].down);
    click({501,683});render();
    UI_EXPECT(editor.preview<0 && !p.engine.notes[60].down);

    editor.setSize(1866,1252);
    auto previewButton=[&]{return editor.createComponentSnapshot({422,664,170,37});};
    auto differentPixels=[](const Image& a,const Image& b){
        int count=0;
        for(int y=0;y<a.getHeight();++y)
            for(int x=0;x<a.getWidth();++x)
                if(a.getPixelAt(x,y)!=b.getPixelAt(x,y))++count;
        return count;
    };
    const auto idleButton=previewButton();
    click({501,683});render();
    UI_EXPECT(editor.preview>=0 && differentPixels(idleButton,previewButton())>20);
    send(MidiMessage::allSoundOff(4));
    editor.timerCallback();
    UI_EXPECT(editor.preview<0 && differentPixels(idleButton,previewButton())==0);

    // A click can restart preview between the audio reset and the next GUI refresh.
    // The following refresh must keep that new note, including after a session recall.
    MemoryBlock session;
    p.getStateInformation(session);
    click({501,683});render();
    for(int reset=0;reset<3;++reset){
        if(reset==0)send(MidiMessage::allSoundOff(4));
        if(reset==1){p.panic=true;render();}
        if(reset==2){
            p.setStateInformation(session.getData(),int(session.getSize()));
            UI_EXPECT(waitLoad(p));
        }
        click({501,683});render();editor.timerCallback();
        UI_EXPECT(editor.preview>=0 && p.engine.notes[editor.preview].down);
    }
    click({501,683});render();
    UI_EXPECT(editor.preview<0);
    // Visual keyswitch regression: exercise real mouse and MIDI paths with
    // an authored SFZ, a gap, a black key and two independent layers.
    p.player.clear();p.keys.reset();p.inputMonitor.clear();
    auto sample=[](string){Sample s;s.l.assign(4096,.2f);return s;};
    p.engine.bank=parse("<global> sw_lokey=36 sw_hikey=40 sw_default=36 "
                        "<region> key=60 sw_last=36 sw_label=Soft sample=a "
                        "<region> key=60 sw_last=38 sw_label=Bright sample=b "
                        "<region> key=60 sw_last=39 sw_label=Marcato sample=c "
                        "<region> key=61 sw_down=60 sw_label=Hold sample=d",sample);
    p.rack.part[1].bank=parse("<global> sw_default=48 "
                             "<region> key=64 sw_last=48 sw_label=Layer B sample=e",sample);
    p.rack.reset();render();
    const auto keyMarker=[&](int n){
        const auto bounds=editor.keyBox(n-36);
        return pixel(snapshot(),bounds.getCentreX(),bounds.getY()+6);
    };
    UI_EXPECT(distance(keyMarker(36),editor.switchActive())<5);
    UI_EXPECT(distance(keyMarker(48),editor.switchActive())<5);
    UI_EXPECT(distance(keyMarker(37),editor.switchGap())<5);
    UI_EXPECT(distance(keyMarker(39),editor.switchIdle())<5);
    UI_EXPECT(editor.keyboardLegend(38).label=="Bright"&&editor.keyboardLegend(37).roles==0);
    UI_EXPECT(editor.keyboardLegend(60).roles&keyboardDown);
    UI_EXPECT(!editor.keyboardLegend(60).reserved);
    click({editor.keyBox(2).getCentreX(),1165});render();
    UI_EXPECT(p.currentSwitch==38&&distance(keyMarker(38),editor.switchActive())<5);
    UI_EXPECT(distance(keyMarker(36),editor.switchIdle())<5&&distance(keyMarker(48),editor.switchActive())<5);
    send(MidiMessage::noteOn(10,39,juce::uint8(99)));send(MidiMessage::noteOff(10,39));
    UI_EXPECT(p.currentSwitch==39&&distance(keyMarker(39),editor.switchActive())<5);
    UI_EXPECT(editor.keyboardDetail(39,editor.keyboardLegend(39)).contains("Marcato"));
    send(MidiMessage::controllerEvent(10,64,127));
    send(MidiMessage::noteOn(10,60,juce::uint8(99)));snapshot();UI_EXPECT(editor.keyboardState.isHeld(60));
    send(MidiMessage::noteOff(10,60));snapshot();UI_EXPECT(!editor.keyboardState.isHeld(60));
    send(MidiMessage::controllerEvent(10,64,0));
    click({1600,177});UI_EXPECT(p.french);
    UI_EXPECT(screenshot(editor,previews,"03-Keyswitch-Clavier"));
    send(MidiMessage::allSoundOff(10));
    UI_EXPECT(distance(keyMarker(36),editor.switchActive())<5);
    UI_EXPECT(distance(keyMarker(39),editor.switchIdle())<5);
    return true;
}
}

