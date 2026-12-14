#pragma once
namespace reborn {
bool EditorTest::modulation(const File& previews) {
    Plugin proc;
    proc.prepareToPlay(48000,256);
    Editor editor(proc);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    click({572,178});
    UI_EXPECT(editor.tab==2 && proc.french && proc.published.routes==2);

    // At fixed rate, phase and depth, changing lag must move the curve itself.
    // Crop inside the plot so changing knob labels cannot satisfy the check.
    gesture(editor,{590,578},{590,559});
    gesture(editor,{807,578},{807,552});
    gesture(editor,{1024,578},{1024,560});
    gesture(editor,{1241,578},{1241,665});
    UI_EXPECT(editor.val(Rate)>2 && editor.val(Depth)>48 && editor.val(Phase)>0 && editor.val(Lag)==0);
    const Rectangle<int> plot(441,325,951,198);
    const auto direct=editor.createComponentSnapshot(plot);
    gesture(editor,{1241,578},{1241,506});
    const auto smoothed=editor.createComponentSnapshot(plot);
    UI_EXPECT(direct.isValid() && smoothed.isValid() && editor.val(Lag)>300);
    int changed=0;
    for(int y=0;y<plot.getHeight();y+=2)
        for(int x=0;x<plot.getWidth();x+=2)
            if(direct.getPixelAt(x,y)!=smoothed.getPixelAt(x,y))++changed;
    UI_EXPECT(changed>100);

    click(editor.modAdd().getCentre());click(editor.modAdd().getCentre());click(editor.modAdd().getCentre());
    UI_EXPECT(proc.published.routes==4 && proc.published.route[2].amount==0 && proc.published.route[2].active);
    const auto track=editor.modAmount(2);
    const auto centre=track.getCentre();
    gesture(editor,centre,{track.getRight()+30,centre.y});
    UI_EXPECT(proc.published.route[2].amount==100 && proc.published.route[1].amount==22);
    click({track.getRight()-14,centre.y});
    UI_EXPECT(proc.published.route[2].amount==100);
    gesture(editor,centre,{track.getX()-30,centre.y});
    UI_EXPECT(proc.published.route[2].amount==-100);
    click({1320,centre.y});
    UI_EXPECT(proc.published.route[2].amount==-100 && editor.drag==-1);
    const Point<int> offCentre(track.getX()+32,centre.y);
    gesture(editor,offCentre,offCentre,2);
    UI_EXPECT(proc.published.route[2].amount==0);

    // Select the mod wheel and pan with the same controls used on the faceplate.
    auto wheel=[&](Point<int> pt,float delta){
        const auto time=juce::Time::getCurrentTime();
        const auto pos=pt.toFloat();
        MouseEvent event(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys{},
                         1,0,0,0,0,&editor,&editor,time,pos,time,0,false);
        MouseWheelDetails movement{};
        movement.deltaY=delta;
        editor.mouseWheelMove(event,movement);
    };
    wheel(editor.modShape().getCentre(),1);
    gesture(editor,{1241,578},{1241,628});
    UI_EXPECT(proc.published.shape==1 && editor.val(Lag)>0 && editor.val(Lag)<200);
    wheel(editor.modSource(2).getCentre(),1);
    wheel(editor.modSource(2).getCentre(),1);
    for(int i=0;i<4;i++)wheel(editor.modTarget(2).getCentre(),1);
    UI_EXPECT(proc.published.route[2].src==2 && proc.published.route[2].dst==4);
    gesture(editor,centre,{track.getX()-30,centre.y});
    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    auto render=[&]{proc.processBlock(audio,midi);};
    midi.addEvent(MidiMessage::controllerEvent(1,1,127),0);
    midi.addEvent(MidiMessage::noteOn(1,60,juce::uint8(99)),1);
    render();
    UI_EXPECT(proc.engine.voice[0].key==60 && proc.engine.voice[0].pan<-.99);
    click(editor.modPower(2).getCentre());render();
    UI_EXPECT(!proc.engine.cfg.route[2].active && proc.engine.cfg.route[2].amount==-100);
    UI_EXPECT(std::abs(proc.engine.voice[0].pan)<.001);
    click(editor.modPower(2).getCentre());render();
    UI_EXPECT(proc.engine.voice[0].pan<-.99);

    // Deleting an earlier row must move the whole route, including bypass.
    editor.setSize(1120,751);
    click(editor.modPower(1).getCentre());
    click(editor.modRemove(0).getCentre());render();
    editor.setSize(1866,1252);
    UI_EXPECT(proc.engine.cfg.routes==3 && !proc.engine.cfg.route[0].active);
    UI_EXPECT(proc.engine.cfg.route[1].src==2 && proc.engine.cfg.route[1].dst==4 && proc.engine.voice[0].pan<-.99);
    click({editor.modAmount(2).getCentreX()+68,editor.modAmount(2).getCentreY()});
    const int filterAmount=proc.published.route[2].amount;
    UI_EXPECT(filterAmount>40 && filterAmount<70);
    UI_EXPECT(screenshot(editor,previews,"01-Matrice-de-modulation"));

    MemoryBlock saved;
    proc.writeState(saved,true);
    const float rate=editor.val(Rate),depth=editor.val(Depth),phase=editor.val(Phase),lag=editor.val(Lag);
    for(int i=0;i<3;i++)click(editor.modRemove(0).getCentre());
    gesture(editor,{590,578},{590,578},2);
    gesture(editor,{807,578},{807,578},2);
    gesture(editor,{1024,578},{1024,578},2);
    gesture(editor,{1241,578},{1241,578},2);
    wheel(editor.modShape().getCentre(),-1);
    UI_EXPECT(proc.published.routes==0 && proc.published.shape==0 && editor.val(Lag)!=lag);
    proc.readState(saved.getData(),int(saved.getSize()),true);
    UI_EXPECT(waitLoad(proc));
    midi.addEvent(MidiMessage::controllerEvent(1,1,127),0);
    midi.addEvent(MidiMessage::noteOn(1,60,juce::uint8(99)),1);
    render();
    UI_EXPECT(proc.engine.cfg.routes==3 && !proc.engine.cfg.route[0].active && proc.engine.cfg.route[0].amount==22);
    UI_EXPECT(proc.engine.cfg.shape==1 && proc.engine.cfg.route[2].amount==filterAmount);
    const auto& route=proc.engine.cfg.route[1];
    UI_EXPECT(route.active && route.src==2 && route.dst==4 && route.amount==-100 && proc.engine.voice[0].pan<-.99);
    UI_EXPECT(std::abs(editor.val(Rate)-rate)<.005f && editor.val(Depth)==depth
              && editor.val(Phase)==phase && editor.val(Lag)==lag);
    click({1750,177});
    UI_EXPECT(!proc.french && editor.sources[2]=="Mod wheel" && editor.targets[4]=="Pan");
    UI_EXPECT(screenshot(editor,previews,"02-Modulation-matrix"));
    return true;
}
}
