#pragma once

namespace reborn {
bool EditorTest::macroPanel(const File& previews) {
    auto plugin=std::make_unique<Plugin>();
    auto& p=*plugin;
    p.prepareToPlay(48000,256);
    Editor editor(p);
    editor.setSize(1866,1252);
    const Point<int> character{1564,632}, motion{1731,632}, space{1564,832}, texture{1731,832};
    using Values=std::array<int,4>;
    const Values factory{64,38,52,26};
    auto read=[&]{
        return Values{roundToInt(editor.val(Character)),roundToInt(editor.val(Motion)),
                      roundToInt(editor.val(Space)),roundToInt(editor.val(Texture))};
    };
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto bank=[&](int i){click(editor.macroBankButton(i).getCentre());};
    auto move=[&](Point<int> point,int dy){gesture(editor,point,point.translated(0,dy));};
    auto wheel=[&](Point<int> point,float delta,bool fine=false){
        const auto time=juce::Time::getCurrentTime();
        const auto pos=point.toFloat()*editor.scale();
        MouseEvent event(Desktop::getInstance().getMainMouseSource(),pos,
                         ModifierKeys(fine?ModifierKeys::shiftModifier:0),1,0,0,0,0,
                         &editor,&editor,time,pos,time,0,false);
        MouseWheelDetails w{};w.deltaY=delta;
        editor.mouseWheelMove(event,w);
    };
    auto hostValue=[&](int id,float v){
        p.params[id]->setValueNotifyingHost(p.params[id]->convertTo0to1(v));
    };

    // Count actual parameter notifications a host can receive from the editor.
    struct GestureLog final : AudioProcessorParameter::Listener {
        explicit GestureLog(AudioProcessorParameter& param):parameter(param){parameter.addListener(this);}
        ~GestureLog() override {parameter.removeListener(this);}
        void parameterGestureChanged(int,bool starting) override {
            if(starting){if(open)valid=false;open=true;++starts;}
            else {if(!open)valid=false;open=false;++ends;}
        }
        void parameterValueChanged(int,float) override {if(!open)valid=false;++changes;}
        AudioProcessorParameter& parameter;
        int starts=0,ends=0,changes=0;
        bool open=false,valid=true;
    } log(*p.params[Character]);

    UI_EXPECT(p.french && p.macroBanks.active==0 && read()==factory);
    move(character,65);move(motion,-45);move(space,50);move(texture,-68);
    const auto a=read();
    UI_EXPECT(a[0]<factory[0] && a[1]>factory[1] && a[2]<factory[2] && a[3]>factory[3]);
    UI_EXPECT(log.valid && log.starts==1 && log.ends==1 && log.changes>0);
    UI_EXPECT(screenshot(editor,previews,"01-Macros-A"));
    bank(1);
    UI_EXPECT(p.macroBanks.active==1 && read()==a && log.starts==1);

    // Edits, double-click and independent host automation all belong to B.
    editor.setSize(1120,751);
    click({1260,177});UI_EXPECT(editor.tab==5);
    move(character,-94);
    const int changed=read()[0];
    wheel(character.translated(55,50),-1);
    UI_EXPECT(read()[0]==changed-5);
    wheel(character,1,true);
    UI_EXPECT(read()[0]==changed-4);
    move(motion,70);
    gesture(editor,motion,motion,2);
    UI_EXPECT(read()[1]==factory[1]);
    move(space,-80);
    click({1445,177});UI_EXPECT(editor.tab==6);
    const auto textureCell=Rectangle<int>(1684,779,96,164).toFloat()
        .transformedBy(AffineTransform::scale(editor.scale())).toNearestInt();
    const auto beforeAutomation=editor.createComponentSnapshot(textureCell);
    hostValue(Texture,9);hostValue(Master,-7);
    const auto afterAutomation=editor.createComponentSnapshot(textureCell);
    int changedPixels=0;
    for(int y=0;y<beforeAutomation.getHeight();++y)
        for(int x=0;x<beforeAutomation.getWidth();++x)
            if(beforeAutomation.getPixelAt(x,y)!=afterAutomation.getPixelAt(x,y))++changedPixels;
    UI_EXPECT(changedPixels>20);
    const auto b=read();
    UI_EXPECT(b[0]>a[0] && b[1]!=a[1] && b[2]>a[2] && b[3]==9);
    MidiBuffer midi;AudioBuffer<float> audio(2,256);
    auto engineMatches=[&](const Values& target){
        p.processBlock(audio,midi);
        for(int i=0;i<4;++i)
            if(roundToInt(p.engine.cfg.p[Character+i])!=target[size_t(i)])return false;
        return roundToInt(p.engine.cfg.p[Master])==-7;
    };
    UI_EXPECT(engineMatches(b));
    const int beforeSwitch=log.starts;
    bank(0);
    UI_EXPECT(read()==a && engineMatches(a) && log.starts==beforeSwitch+1);
    bank(1);
    UI_EXPECT(read()==b && engineMatches(b) && log.starts==beforeSwitch+2);
    click({1750,177});click({1030,177});editor.setSize(1866,1252);
    UI_EXPECT(!p.french && editor.tab==4 && screenshot(editor,previews,"02-Macros-B"));

    click({1792,531});
    UI_EXPECT(read()==factory && p.macroBanks.active==1 && engineMatches(factory));
    bank(0);
    UI_EXPECT(read()==a && engineMatches(a));
    bank(1);
    UI_EXPECT(read()==factory && log.valid && !log.open && log.starts==log.ends);
    return true;
}
}
