#pragma once

namespace reborn {
bool EditorTest::play(const File& previews) {
    StereoExample example;
    Plugin proc;
    proc.prepareToPlay(48000,256);
    Editor editor(proc);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    click({108,178});
    UI_EXPECT(editor.tab==0 && proc.french && proc.published.filter==0);

    // Compare only the inside of each graph, excluding its menu and knob labels.
    auto envelope=[&]{return editor.createComponentSnapshot(editor.playEnvelopePlot().reduced(3));};
    auto filter=[&]{return editor.createComponentSnapshot(editor.playFilterPlot().reduced(3));};
    auto changed=[](const Image& a,const Image& b){
        int count=0;
        for(int y=0;y<a.getHeight();y+=2)
            for(int x=0;x<a.getWidth();x+=2)
                if(a.getPixelAt(x,y)!=b.getPixelAt(x,y))++count;
        return count;
    };
    const Image initialEnv=envelope(),initialFilter=filter();
    UI_EXPECT(initialEnv.isValid() && initialFilter.isValid());
    // The original faceplate's ADSR lettering must be fully covered beside the new time label.
    const auto clearedLabel=editor.createComponentSnapshot({851,760,38,22});
    for(int x=0;x<clearedLabel.getWidth();++x)
        for(int y=1;y<clearedLabel.getHeight();++y)
            UI_EXPECT(std::abs(int(clearedLabel.getPixelAt(x,y).getBlue())-clearedLabel.getPixelAt(x,0).getBlue())<5);

    // Repeat the same attack with fresh voices and measure its first 16 ms.
    AudioBuffer<float> audio(2,256);
    MidiBuffer midi;
    auto note=[&](int key){
        midi.addEvent(MidiMessage::allSoundOff(1),0);
        midi.addEvent(MidiMessage::noteOn(1,key,juce::uint8(99)),1);
        proc.processBlock(audio,midi);
    };
    auto attackPeak=[&]{
        note(60);
        float peak=audio.getMagnitude(0,0,256);
        for(int i=0;i<2;++i){
            proc.processBlock(audio,midi);
            peak=std::max(peak,audio.getMagnitude(0,0,256));
        }
        return peak;
    };
    const float fast=attackPeak();
    gesture(editor,{487,913},{487,836});
    const float slow=attackPeak();
    UI_EXPECT(editor.val(Attack)>200 && fast>.001f && slow>0 && slow<fast*.25f);
    UI_EXPECT(changed(initialEnv,envelope())>60 && changed(initialFilter,filter())==0);
    gesture(editor,{598,913},{598,895});
    gesture(editor,{710,913},{710,963});
    gesture(editor,{821,913},{821,930});
    UI_EXPECT(editor.val(Decay)>370 && editor.val(Sustain)<60 && editor.val(Release)<1160);
    const Image editedEnv=envelope();
    gesture(editor,{1564,632},{1564,715});
    const Image characterFilter=filter();
    UI_EXPECT(editor.val(Character)<30 && changed(initialFilter,characterFilter)>60);
    gesture(editor,{1088,913},{1088,938});
    const Image cutoffFilter=filter();
    gesture(editor,{1277,913},{1277,847});
    const Image resonant=filter();
    UI_EXPECT(changed(characterFilter,cutoffFilter)>60 && changed(cutoffFilter,resonant)>60);
    UI_EXPECT(changed(editedEnv,envelope())==0);

    auto stepMode=[&](float direction){
        const auto time=juce::Time::getCurrentTime();
        const auto pos=editor.playFilterMenu().getCentre().toFloat()*editor.scale();
        MouseEvent event(Desktop::getInstance().getMainMouseSource(),pos,ModifierKeys{},
                         1,0,0,0,0,&editor,&editor,time,pos,time,0,false);
        MouseWheelDetails movement{};
        movement.deltaY=direction;
        editor.mouseWheelMove(event,movement);
    };
    Image previous=resonant;
    for(int mode=1;mode<=3;++mode){
        stepMode(1);
        const Image next=filter();
        UI_EXPECT(proc.published.filter==mode && changed(previous,next)>60);
        previous=next;
    }
    editor.setSize(1120,751);
    stepMode(-1);
    editor.setSize(1866,1252);
    note(60);
    UI_EXPECT(proc.engine.cfg.filter==2 && proc.engine.cfg.p[Resonance]==editor.val(Resonance));
    UI_EXPECT(screenshot(editor,previews,"01-Lecture"));

    MemoryBlock saved;
    proc.writeState(saved,true);
    const Image savedEnv=envelope(),savedFilter=filter();
    const float attack=editor.val(Attack),character=editor.val(Character);
    gesture(editor,{487,913},{487,913},2);
    gesture(editor,{1564,632},{1564,632},2);
    stepMode(-1);
    UI_EXPECT(editor.val(Attack)==24 && editor.val(Character)==64 && proc.published.filter==1);
    proc.readState(saved.getData(),int(saved.getSize()),true);
    UI_EXPECT(waitLoad(proc));
    note(60);
    UI_EXPECT(proc.engine.cfg.filter==2 && editor.val(Attack)==attack && editor.val(Character)==character);
    UI_EXPECT(changed(savedEnv,envelope())==0 && changed(savedFilter,filter())==0);
    click({1750,177});
    UI_EXPECT(!proc.french && screenshot(editor,previews,"02-Play"));

    // Two SFZ keys share a sample and panel settings but carry different envelopes.
    UI_EXPECT(example.write());
    UI_EXPECT(example.bank.replaceWithText("<group> sample=Pulse.wav\n"
        "<region> key=60 ampeg_attack=0 ampeg_decay=0.1 ampeg_sustain=85 ampeg_release=0.2\n"
        "<region> key=61 ampeg_attack=0.1 ampeg_decay=0.6 ampeg_sustain=30 ampeg_release=0.8\n"));
    editor.filesDropped(StringArray{example.bank.getFullPathName()},0,0);
    UI_EXPECT(waitLoad(proc));
    note(60);
    const Image key60=envelope(),commonFilter=filter();
    note(61);
    UI_EXPECT(proc.zone.load()==1 && changed(key60,envelope())>60);
    UI_EXPECT(changed(commonFilter,filter())==0);

    // The true response near Nyquist changes when a host reopens the device.
    gesture(editor,{1088,913},{1088,725});
    gesture(editor,{1564,632},{1564,440});
    const Image at48k=filter();
    proc.releaseResources();
    proc.prepareToPlay(32000,256);
    const Image at32k=filter();
    UI_EXPECT(changed(at48k,at32k)>60);
    proc.releaseResources();
    proc.prepareToPlay(48000,256);
    UI_EXPECT(changed(at48k,filter())==0);
    return true;
}
}
