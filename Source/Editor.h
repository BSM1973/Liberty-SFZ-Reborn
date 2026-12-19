class Editor final:public AudioProcessorEditor,private Timer,public FileDragAndDropTarget {
 friend struct EditorTest;
 Plugin& p;
 Settings& s;
 Image pages[5];
 TextEditor search;
 std::unique_ptr<FileChooser> chooser;
 int tab=0,oct=2,note=-1,drag=-1,category=0,scroll=0,preview=-1;
 int fxPage=0, fxSelected=-1;
 bool draggingEq=false;
 SpectrumView spectrum;
 WaveformPreview wavePreview;
 float origin=0,startValue=0;
 bool favourites=false,zoom=false;
 std::vector<int> rows;
 int lastCategory=-1,lastActiveId=-2,lastLibraryLayer=-1;
 std::uint64_t lastLibraryRevision=0;
 StringArray libraryFolders,librarySearchIndex;
#if REBORN_FACTORY_ONLY
 StringPairArray packNames;
#endif
 String lastQuery;
 StringArray lastStars;
 bool lastFavourites=false;
 using Box=Rectangle<int>;
 struct Dial {int id,x,y;};
 std::vector<Dial> knobs;
 Colour cyan{0xff78e6f4},violet{0xffb19cff},white{0xffd5e4f2},back{0xff171e29};
 StringArray filters{"LP 24","LP 12","HP 12","BP 12"},modes{"Classic","One shot","Loop"},waves{"Sine","Triangle","Saw","Square"},
 curves{"Natural","Soft","Hard","Fixed"},sources{"LFO 1","Velocity","Mod wheel","Pressure"},targets{"Filter cutoff","Texture","Pitch","Volume","Pan"},effects{"Saturator","Ping-Pong Delay","Reverb","8-Band EQ","Compressor","Chorus","Phaser","Flanger","Shimmer","Bitcrusher"};
 float scale()const{return getWidth()/1866.f;}
 float val(int i)const{return p.params[i]->convertFrom0to1(p.params[i]->getValue());}
 void set(int i,float v){
    if(i==Start)v=jmin(v,val(End)-1);
    if(i==End)v=jmax(v,val(Start)+1);
    p.params[i]->setValueNotifyingHost(p.params[i]->convertTo0to1(v));
 }
 std::uint32_t previewReset=0;
 bool wasFrench=false;
 bool presetDirtyCached=true;
 int presetRefresh=0;
 void timerCallback()override{
    ScopedLock guard(p.ui);syncPreview();syncRegionFinder();syncSwitchEditor();
   #if REBORN_FACTORY_ONLY
    if(p.removalNotice){
        const auto notice=std::move(*p.removalNotice);
        p.removalNotice.reset();
        const auto message=notice.outcome.wasOk()
            ? tr("Librairie placée dans la corbeille : ","Library moved to the trash: ")+notice.name
            : notice.outcome.getErrorMessage();
        showLibraryMessage(message);
    }
   #endif
    if(wasFrench!=p.french){words();wasFrench=p.french;}
     if(++presetRefresh>=6){presetRefresh=0;presetDirtyCached=p.presetDirty();}
    masterPeaks=p.outputMeter.read();
    if(tab==4 && fxSelected>=0) spectrum.update(p.outputTap, juce::Time::getMillisecondCounterHiRes());
    repaint();
 }
 struct MenuSkin final : LookAndFeel_V4 {
    MenuSkin(){
        setColour(PopupMenu::backgroundColourId,Colour(0xff111c2a));
        setColour(PopupMenu::textColourId,Colour(0xffe1eaf4));
        setColour(PopupMenu::highlightedBackgroundColourId,Colour(0xff245363));
        setColour(PopupMenu::highlightedTextColourId,Colour(0xffa4f5ff));
        setColour(PopupMenu::headerTextColourId,Colour(0xff85dce7));
    }
    Font getPopupMenuFont() override { return Font(FontOptions(16.f)); }
    void drawPopupMenuBackground(Graphics& g,int width,int height) override {
        const auto bounds=Rectangle<float>(0.f,0.f,float(width),float(height)).reduced(1.f);
        g.setColour(Colour(0xff111c2a));
        g.fillRoundedRectangle(bounds,10.f);
        g.setColour(Colour(0xff4b7187));
        g.drawRoundedRectangle(bounds,10.f,1.3f);
    }
 };
 PopupMenu::Options menuOptions(PopupMenu& popup,Box anchor){
    static MenuSkin skin;
    popup.setLookAndFeel(&skin);
    // JUCE target areas are screen coordinates, even with an embedded parent.
    // Parenting the popup to this editor confines its window to the plugin.
    const auto area=anchor.toFloat().transformedBy(AffineTransform::scale(scale())).toNearestInt();
    const auto screenArea=localAreaToGlobal(area);
    const auto direction=area.getCentreY()>getHeight()/2
        ? PopupMenu::Options::PopupDirection::upwards
        : PopupMenu::Options::PopupDirection::downwards;
    return PopupMenu::Options().withTargetComponent(this).withParentComponent(this)
        .withTargetScreenArea(screenArea).withPreferredPopupDirection(direction)
        .withMinimumWidth(jmin(getWidth(),jmax(180,area.getWidth())))
        .withStandardItemHeight(34).withMaximumNumColumns(1);
 }
 void menu(StringArray list,std::function<void(int)> f,Box anchor,int selected){
    PopupMenu m;
    for(int i=0;i<list.size();++i)m.addItem(i+1,list[i],true,i==selected);
    const auto options=menuOptions(m,anchor);
    m.showMenuAsync(options,[safe=Component::SafePointer<Editor>(this),f](int n){
        if(safe&&n){ScopedLock guard(safe->p.ui);f(n-1);safe->p.publish();}
    });
 }
#if !REBORN_FACTORY_ONLY
 void choose(){
    const int layer=libraryLayer();
    chooser=std::make_unique<FileChooser>(tr("Ouvrir des SFZ","Open SFZ files"),File{},"*.sfz");
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectMultipleItems,[safe=Component::SafePointer<Editor>(this),layer](const FileChooser& c){
        if(!safe)return;
        StringArray paths;
        for(auto f:c.getResults())if(f.existsAsFile())paths.add(f.getFullPathName());
        ScopedLock guard(safe->p.ui);
        safe->importReferences(paths,layer);
    });
 }
#endif
 static bool isPresetDrop(const StringArray& files){
    return files.size()==1 && File::isAbsolutePath(files[0]) && files[0].endsWithIgnoreCase(".reborn");
 }
#if REBORN_FACTORY_ONLY
 bool isInterestedInFileDrag(const StringArray& files)override{
    return isPresetDrop(files) && File(files[0]).existsAsFile();
 }
 void filesDropped(const StringArray& files,int,int)override{
    if(isInterestedInFileDrag(files))openPresetFile(File(files[0]));
 }
#else
 static bool isFolderDrop(const StringArray& files){
    return files.size()==1 && File::isAbsolutePath(files[0]) && File(files[0]).isDirectory();
 }
 static bool isDroppedBank(const String& path){
    return Plugin::isSfzReference(path) && !File(path).isDirectory();
 }
 bool isInterestedInFileDrag(const StringArray& files)override{
    if(files.size()==1){
        if(isFolderDrop(files))return p.getRelinkRequest().has_value();
        return isPresetDrop(files) || Plugin::isSfzReference(files[0]);
    }
    return std::any_of(files.begin(),files.end(),isDroppedBank);
 }
 void filesDropped(const StringArray& files,int x,int y)override{
    const bool folder=isFolderDrop(files);
    if(dropOnRelink(files,x,y,folder) || folder)return;
    if(isPresetDrop(files)){
        openPresetFile(File(files[0]));
        return;
    }
    StringArray banks;
    for(const auto& path:files)if(isDroppedBank(path))banks.add(path);
    ScopedLock guard(p.ui);
    importReferences(banks,libraryLayer());
 }
#endif
 void layout(){
    knobs={{Character,1564,632},{Motion,1731,632},{Space,1564,832},{Texture,1731,832}};
    if(tab==0)knobs.insert(knobs.end(),{{Attack,487,913},{Decay,598,913},{Sustain,710,913},{Release,821,913},{Cutoff,1088,913},{Resonance,1277,913}});
    if(tab==1&&val(GranularOn)>.5f){
        for(int i=0;i<5;i++)knobs.push_back({GrainSize+i,525+197*i,891});
    }else if(tab==1)for(int i=0;i<4;i++)knobs.push_back({Start+i,590+217*i,890});
    if(tab==2)knobs.insert(knobs.end(),{{Rate,595,578},{Depth,811,578},{Phase,1028,578},{Lag,1244,578}});
    if(tab==3)knobs.insert(knobs.end(),{{Sensitivity,647,578},{Pressure,917,578},{Bend,1190,578},{Glide,598,857}});
    if (tab == 4) layoutFx();
 }
 void fill(Graphics& g,Box b,Colour c){g.setColour(c);g.fillRect(b);}
 void text(Graphics& g,Box b,String t,float size,Colour c,bool bold=false,bool left=false){
    g.setColour(c);g.setFont(Font(FontOptions(size,bold?Font::bold:Font::plain)));
    g.drawText(t,b,left?Justification::centredLeft:Justification::centred,true);
 }
 void badge(Graphics& g,Box b,String t,bool on=false,float fontSize=19,float minTextScale=1.f){
    g.setColour(on?Colour(0xff203d4e):Colour(0xff121924));g.fillRoundedRectangle(b.toFloat(),5);
    g.setColour(on?cyan:Colour(0xff34455d));g.drawRoundedRectangle(b.toFloat(),5,1.4f);
    if(minTextScale<1.f){
        g.setColour(on?cyan:white);g.setFont(Font(FontOptions(fontSize)));
        g.drawFittedText(t,b.reduced(3,0),Justification::centred,1,minTextScale);
    }else text(g,b,t,fontSize,on?cyan:white);
 }
 #include "LayerPage.h"
 static Box presetBar(){return {403,1008,1035,34};}
 static Box presetOpenButton(){return {838,1008,176,34};}
 static Box presetSaveButton(){return {1020,1008,194,34};}
 static Box presetSaveAsButton(){return {1220,1008,218,34};}
 void drawPresetBar(Graphics& g){
    fill(g,presetBar(),back);
    const auto name=p.currentPresetFile==File{}?tr("Sans nom","Untitled"):p.currentPresetFile.getFileNameWithoutExtension();
    g.setColour(presetDirtyCached?cyan:white);g.setFont(Font(FontOptions(19.f)));
    g.drawFittedText(tr("Preset : ","Preset: ")+name+(presetDirtyCached?" *":""),Box(414,1008,414,34),Justification::centredLeft,1,.75f);
    badge(g,presetOpenButton(),tr("Ouvrir","Open"),false,19.f,.8f);
    badge(g,presetSaveButton(),tr("Enregistrer","Save"),false,19.f,.8f);
    badge(g,presetSaveAsButton(),tr("Enregistrer sous…","Save as…"),false,19.f,.8f);
 }
 bool presetBarMouse(int x,int y){
    if(!presetBar().contains(x,y))return false;
    if(presetOpenButton().contains(x,y))presetFile(false);
    else if(presetSaveButton().contains(x,y))saveCurrentPreset();
    else if(presetSaveAsButton().contains(x,y))presetFile(true);
    return true;
 }
 #include "MidiPage.h"
 #include "Language.h"
 #include "FxPage.h"
 #include "ModulationPage.h"
 #include "PlayPage.h"
 #include "MacroPage.h"
 #include "MasterPage.h"
 #include "StatusPage.h"
#if !REBORN_FACTORY_ONLY
 #include "RelinkPage.h"
#endif
 void dial(Graphics& g,Dial d){
    int i=d.id,x=d.x,y=d.y;
    if(isMacro(i)){drawMacro(g,d);return;}
    if(std::abs(val(i)-specs[i].def)<.0001f&&i<Drive)return;
    auto col=(i==Cutoff||i==Resonance||i==Transpose||i>=Rate)?violet:cyan;
    float radius=28.f;
    const bool fxDial = tab == 4 && i >= Drive;
    if (!fxDial) fill(g,{x-int(radius)-4,y-int(radius)-4,int(radius)*2+8,int(radius)*2+8},back);
    auto angle=-2.36f+4.72f*p.params[i]->getValue();
    for(int j=0;j<2;j++){
        Path arc;arc.addCentredArc(float(x),float(y),radius,radius,0,-2.36f,j?angle:2.36f,true);
        g.setColour(j?col:Colour(0xff35485e));g.strokePath(arc,PathStrokeType(2.f));
    }
    g.setColour(Colour(0xff364960));g.drawEllipse(x-radius*.75f,y-radius*.75f,radius*1.5f,radius*1.5f,1.6f);
    g.setColour(col);g.drawLine(x+std::sin(angle)*radius*.32f,y-std::cos(angle)*radius*.32f,x+std::sin(angle)*radius*.64f,y-std::cos(angle)*radius*.64f,2);
    String v=String(int(val(i)))+"%";
    if(i==Cutoff)v=String(val(i)*.001f,2)+" kHz";
    if(i==Rate)v=String(val(i),2)+" Hz";
    if(i==Attack||i==Decay||i==Release||i==Glide||i==Lag||i==Fade)v=String(int(val(i)))+" ms";
    if(i==Transpose||i==Bend)v=String(int(val(i)))+" st";
    if(i==GrainSize||i==Scatter)v=String(int(val(i)))+" ms";
    if(i==GrainPitch)v=String(int(val(i)))+" st";
    if(i==Phase)v=String(int(val(i)))+String::charToString(176);
    if(i>=EqGain0&&i<=EqGain7)v=String(val(i),1)+" dB";
    if(i==ShimmerPitch)v=String(int(val(i)))+" st";
    if(i==Time && fxDial && fxSelected>=0)v=String(roundToInt(fx::delayMs(val(i))))+" ms";
    if(i==CompThreshold || i==CompMakeup)v=String(val(i),1)+" dB";
    if(i==LimiterThreshold)v=String(val(i),1)+" dB";
    if(i==CompRatio)v=String(val(i),1)+" : 1";
    if(i==CompAttack||i==CompRelease||i==LimiterRelease)v=String(val(i),1)+" ms";
    if(i==ChorusRate||i==PhaserRate||i==FlangerRate)v=String(val(i),2)+" Hz";
    if(i==CrusherBits)v=String(int(val(i)))+" bit";
    Box b(x-51,y+60,102,24);
    if (!fxDial) fill(g,b,back);
    text(g,b,v,17,col);
    if (i >= Drive) {
        Box name(x-92, y+33, 184, 30);
        if (!fxDial) fill(g,name,back);
        String label = fxDial ? parameterLabel(i) : String(specs[i].name);
        if (fxDial && i>=EqGain0 && i<=EqGain7) label = hzLabel(fx::bandHz[i-EqGain0]);
        text(g,name,label,19,white,true);
    }
 }
 template<class F> void graph(Graphics& g,Box b,Colour c,F fn){
    fill(g,b,Colour(0xff151f30));g.setColour(Colour(0xff2a3a51));
    for(int i=0;i<=10;i++)g.drawVerticalLine(b.getX()+i*b.getWidth()/10,float(b.getY()),float(b.getBottom()));
    for(int i=0;i<=4;i++)g.drawHorizontalLine(b.getY()+i*b.getHeight()/4,float(b.getX()),float(b.getRight()));
    Path path;
    for(int i=0;i<=500;i++){
        double t=i/500.;auto x=float(b.getX()+t*b.getWidth()),y=float(b.getBottom()-5-(b.getHeight()-10)*jlimit(0.,1.,double(fn(t))));
        if(i)path.lineTo(x,y);else path.startNewSubPath(x,y);
    }
    g.setColour(c);g.strokePath(path,PathStrokeType(2.4f));
 }
 #include "RegionSelection.h"
 #include "AuditionPage.h"
 #include "SampleTransport.h"
 #include "RegionFinder.h"
 Box waveBox()const{return zoom?Box(416,374,1008,541):Box(424,374,994,242);}
 int waveX(double fraction)const{
    const auto b=waveBox();
    return b.getX()+29+roundToInt(jlimit(0.,1.,fraction)*(b.getWidth()-62));
 }
 float wavePercent(float x)const{return jlimit(0.f,100.f,100*(x-waveX(0))/(waveX(1)-waveX(0)));}
 #include "LoopOverlay.h"
 const WaveformPreview::Data& waveData(const Region& region) {
    const auto& sample=p.engine.bank.samples[region.sample];
    return wavePreview.select(p.waveformRevision,region.sample,sample,region.sourceRange(sample.size()));
 }
 void waveform(Graphics& g,int z,const Plugin::Playhead& frame){
    const auto& bank=p.engine.bank;
    const auto& region=bank.zones[z];
    const auto& source=bank.samples[region.sample];
    const auto& overview=waveData(region);
    const Box b=waveBox();
    const int y=b.getCentreY();
    if(zoom){
        g.setColour(back);
        g.fillRoundedRectangle(400.f,368.f,1041.f,642.f,12.f);
        g.setColour(Colour(0xff34455d));g.drawRoundedRectangle(b.toFloat().expanded(1.f),5.f,1.4f);
        for(int i=0;i<=4;i++)text(g,{waveX(i*.25)-34,b.getBottom()+8,68,30},String(i*25)+"%",16,white);
    }
    fill(g,b,Colour(0xff101b2c));
    g.setColour(Colour(0xff22344b));
    for(int j=1;j<8;j++)g.drawVerticalLine(b.getX()+j*b.getWidth()/8,float(b.getY()),float(b.getBottom()));
    for(int j=1;j<5;j++)g.drawHorizontalLine(b.getY()+j*b.getHeight()/5,float(b.getX()),float(b.getRight()));
    g.drawHorizontalLine(y,float(waveX(0)),float(waveX(1)));
    const auto status=overview.status.load(std::memory_order_acquire);
    if(status==WaveformPreview::Status::ready){
        for(int i=0;i<WaveformPreview::columns;i++){
            float t=(i+.5f)/WaveformPreview::columns;
            float a=jmin(b.getHeight()*.42f,overview.peaks[i]*b.getHeight()*.58f);
            if(a>0){
                g.setColour(cyan.interpolatedWith(violet,t));
                g.fillRect(float(waveX(t))-1.35f,y-a,2.7f,2*a);
            }
        }
    }else{
        const String message=status==WaveformPreview::Status::reading ?
            tr("Analyse de la forme d’onde","Reading waveform")+"   "+String(overview.percent.load())+" %" :
            tr("Forme d’onde indisponible","Waveform unavailable");
        text(g,b,message,19,white);
    }
    for(int i:{Start,End}){
        int pos=waveX(val(i)*.01);
        fill(g,{pos,b.getY()+36,1,b.getHeight()-42},i==Start?cyan:violet);
        fill(g,{pos-5,b.getBottom()-16,11,12},i==Start?cyan:violet);
    }
    if(frame.region==z){
        const int cursor=waveX(frame.position);
        fill(g,{cursor,b.getY()+34,1,b.getHeight()-38},cyan);
        Path pointer;
        pointer.startNewSubPath(float(cursor-5),float(b.getY()+34));
        pointer.lineTo(float(cursor+5),float(b.getY()+34));
        pointer.lineTo(float(cursor),float(b.getY()+42));pointer.closeSubPath();
        g.setColour(cyan);g.fillPath(pointer);
        for(int i=0;i<frame.grainCount;++i){
            const auto& marker=frame.grains[size_t(i)];
            float power=jlimit(0.f,1.f,marker.power);
            float gx=float(waveX(marker.pos)),gy=y+marker.pan*b.getHeight()*.26f;
            float radius=4+power*7;
            Colour col=(i%2?violet:cyan);
            g.setColour(col.withAlpha(power*.22f));
            g.fillEllipse(gx-radius*2,gy-radius*2,radius*4,radius*4);
            g.setColour(col.withAlpha(.2f+.8f*power));
            g.drawVerticalLine(roundToInt(gx),float(b.getY()+40),float(b.getBottom()-22));
            g.fillEllipse(gx-radius,gy-radius,2*radius,2*radius);
        }
    }
    drawLoopOverlay(g,region,region.sourceRange(source.size()));
    text(g,b.withHeight(38).reduced(18,0),tr("RÉGION  ","REGION  ")+String(z+1).paddedLeft('0',2),16,white,false,true);
    const String label=source.r.empty()?tr("ONDE MONO","MONO WAVEFORM"):tr("ONDE STÉRÉO","STEREO WAVEFORM");
    text(g,{b.getRight()-196,b.getY(),184,38},label,16,cyan);
 }
 #include "LibraryPage.h"
 void centre(Graphics& g){
    if(tab<=1){
        if(p.selected){
            // The empty strip over the reference title keeps its horizontal panel gradient.
            g.drawImage(pages[tab],418,250,810,117,418,248,810,1);
            g.setColour(cyan);g.fillEllipse(422.f,265.f,8.f,8.f);
            const auto source=p.selected<names.size() ? tr("MOTEUR  /  DÉMONSTRATION","SAMPLE ENGINE   /   DEMO SOURCE")
#if REBORN_FACTORY_ONLY
                : ExpansionContent::contains(p.paths[0]) ? tr("MOTEUR  /  EXTENSION","SAMPLE ENGINE   /   EXPANSION")
                : tr("MOTEUR  /  BANQUE INTÉGRÉE","SAMPLE ENGINE   /   FACTORY BANK");
#else
                : tr("MOTEUR  /  SFZ","SAMPLE ENGINE   /   SFZ");
#endif
            text(g,{440,252,782,32},source,18,cyan,false,true);
            text(g,{422,284,798,52},p.label(p.selected),48,white,true,true);
            text(g,{424,337,798,26},categoryName(soundCategory(p.selected)),18,white,false,true);
        }
        const int shownRegion=displayedRegion();
        if(shownRegion<0)return;
        if(tab==0 && !zoom){
            drawPlayEnvelope(g,shownRegion,p.engine.bank.zones[shownRegion]);
            drawPlayFilter(g);
        }else if(tab==1 && !zoom){
            if(val(GranularOn)>.5f){
                fill(g,{411,794,1019,203},back);
                text(g,{424,797,986,38},s.mode==1?
                    tr("Lecture unique : gel désactivé","One shot playback disables freeze"):
                    tr("Durée indépendante de la hauteur  /  Double-clic pour réinitialiser","Independent time and pitch  /  Double-click to reset"),20,cyan,false,true);
            }else{
                fill(g,{420,797,845,38},back);
                text(g,{424,797,835,38},tr("Bornes de lecture, fondu et transposition","Trim boundaries and playback settings"),20,white,false,true);
            }
            if(p.french||s.mode)badge(g,{1299,751,125,36},modes[s.mode]);
        }
        const auto frame=auditionPlayhead();
        waveform(g,shownRegion,frame);
        drawSampleTransport(g,shownRegion,frame.region);
    }else if(tab==2){
        drawModulation(g);
    }else if(tab==3){
        if(p.french||s.curve)badge(g,{1305,253,115,44},curves[s.curve]);
        s.p[Sensitivity]=val(Sensitivity);
        const Box plot(422,312,997,229);
        graph(g,plot,cyan,[&](double t){return s.velocity(t);});
        const auto key=p.performanceKey.load(std::memory_order_relaxed);
        if(key.note>=0){
            Graphics::ScopedSaveState clip(g);
            g.reduceClipRegion(plot);
            const float x=float(plot.getX()+(plot.getWidth()-1)*key.input/127.);
            const float y=float(plot.getBottom()-5-(plot.getHeight()-10)*key.output/127.);
            g.setColour(cyan.withAlpha(.25f));
            g.drawVerticalLine(roundToInt(x),y,float(plot.getBottom()));
            g.fillEllipse(x-10,y-10,20,20);
            g.setColour(cyan);g.fillEllipse(x-4,y-4,8,8);
        }
        const auto voices=String(s.voices)+(s.voices==1?tr(" voix"," voice"):tr(" voix"," voices"));
        if(p.french||s.voices!=32)badge(g,{1287,710,133,44},voices);
        if(s.legato)badge(g,{779,860,87,40},"Legato",true);
        fill(g,{1008,844,386,72},back);
        text(g,{1013,848,380,36},voices+"  /  "+(s.legato?String("Legato"):tr("Redéclenchement","Retrigger")),23,white,false,true);
        const auto reading=key.note<0 ? tr("Jouez sur le clavier ci-dessous.","Play the keys below to audition.") :
            String("A   /   ")+MidiMessage::getMidiNoteName(key.note,true,true,4)
              +tr("   ·   Vélocité ","   ·   Velocity ")+String(int(key.input))+"  "+String::charToString(0x2192)+"  "+String(int(key.output));
        text(g,{1013,884,393,26},reading,18,key.note<0?white:cyan,false,true);
    }else if(tab==4){
        drawFx(g);
    }
 }
 #include "ArticulationPage.h"
 #include "KeyboardPage.h"
 void paint(Graphics& g)override{
    ScopedLock guard(p.ui);syncPreview();g.fillAll(back);g.addTransform(AffineTransform::scale(scale()));
    g.drawImageAt(pages[tab>=5?0:tab],0,0);
    fill(g,{45,1213,1350,33},Colour(0xff0d111a));
    auto& bank=p.engine.bank;
    String info=p.status;
    if(info=="READY")info=tr("PRÊT","READY");
    if(info=="LOADING")info=tr("CHARGEMENT","LOADING");
    if(info=="Invalid preset")info=tr("Preset invalide","Invalid preset");
    if(info=="Invalid session")info=tr("Session invalide","Invalid session");
    if(bank.stream)info+="    /    STREAM    GAPS (frames) "+String(bank.stream->misses.load())+"    ERR "+String(bank.stream->errors.load());
    int sw=p.currentSwitch.load();
    if(!bank.articulations.empty()){
        info+="    /    "+tr("Articulations : ","Articulations: ")+String(int(bank.articulations.size()));
        if(sw>=0&&sw<128)info+="    /    KS "+String(sw)+" "+String::fromUTF8(bank.selectionLabel(sw).c_str());
    }else if(sw>=0&&sw<128)info+="    /    KS "+String(sw)+" "+String::fromUTF8(bank.labels[sw].c_str());
    text(g,{50,1213,1330,33},"LIBERTY SFZ REBORN    /    "+info,17,cyan,false,true);
    drawMaster(g);
    library(g);layout();if(tab==5)layersPage(g);else if(tab==6)midiPage(g);else if(tab==7)managerDraw(g);else centre(g);
    for(auto d:knobs)if(!zoom||d.x>1450)dial(g,d);
    keyboard(g);captions(g);drawMacroBank(g);drawPresetBar(g);
#if !REBORN_FACTORY_ONLY
    drawRelink(g);
#endif
    drawStatus(g);
 }
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{
    ScopedLock guard(p.ui);int x=int(e.x/scale()),y=int(e.y/scale());
    if(w.deltaY==0 || (statusOpen && statusPanel().contains(x,y)))return;
    if(tab==7&&managerArea().contains(x,y)){if(switchEditing||automationEditing)return;refreshManager();managerPage=jlimit(0,managerPages()-1,managerPage+(w.deltaY<0?1:-1));repaint();return;}
    if(masterGainHit(x,y)){masterWheel(w.deltaY,e.mods.isShiftDown());return;}
    layout();
    for(const auto& d:knobs)if(isMacro(d.id) && macroCell(d).contains(x,y)){
        const int step=e.mods.isShiftDown()?1:5;
        const int current=roundToInt(val(d.id));
        const int next=jlimit(0,100,current+(w.deltaY>0?step:-step));
        if(next!=current){
            auto* param=p.params[d.id];
            param->beginChangeGesture();set(d.id,float(next));param->endChangeGesture();
        }
        repaint();return;
    }
    if(tab==0 && !zoom && playFilterMenu().contains(x,y) && w.deltaY!=0){
        s.filter=jlimit(0,filters.size()-1,s.filter+(w.deltaY>0?1:-1));
        p.publish();return;
    }
    if(tab==2 && modulationWheel(x,y,w.deltaY)){p.publish();return;}
    if(libraryCategory().contains(x,y) && w.deltaY!=0){
        category=jlimit(0,categoryCount(),category+(w.deltaY>0?1:-1));
        scroll=0;filterList();repaint();return;
    }
    if(Box(43,480,317,415).contains(x,y) && w.deltaY!=0){
        scroll+=w.deltaY<0?1:-1;filterList();repaint();return;
    }
    for(auto d:knobs)if((!zoom||d.x>1450)&&std::abs(x-d.x)<47&&std::abs(y-d.y)<56){
        auto a=p.params[d.id];a->beginChangeGesture();set(d.id,a->convertFrom0to1(jlimit(0.f,1.f,a->getValue()+w.deltaY*.1f)));a->endChangeGesture();
    }
 }
 void mouseMove(const MouseEvent& e)override{
    const int next=hit(int(e.x/scale()),int(e.y/scale()));
    if(next!=keyboardHover){keyboardHover=next;repaint();}
 }
 void mouseExit(const MouseEvent&)override{if(keyboardHover>=0){keyboardHover=-1;repaint();}}
 void mouseDown(const MouseEvent& e)override{
    ScopedLock guard(p.ui);syncPreview();syncRegionFinder();
    int x=int(e.x/scale()),y=int(e.y/scale());
    if(regionFinder && regionFinder->isVisible()){
        closeRegionFinder();
        if(tab<=1 && regionFinderAnchor().contains(x,y))return;
    }
    auto at=[&](int a,int b,int w,int h){return Box(a,b,w,h).contains(x,y);};
    if(statusMouseDown(x,y))return;
#if !REBORN_FACTORY_ONLY
    if(relinkMouseDown(x,y))return;
#endif
    layout();filterList();
    if(presetBarMouse(x,y))return;
    if(managerButton().contains(x,y)){toggleManager();return;}
    if(tab==7&&managerArea().contains(x,y)){managerMouse(x,y);return;}
     if(at(1556,150,266,55)){p.setLanguage(x<1690);wasFrench=p.french;words();return;}
    if(at(1373,145,173,64)){closeSwitchEditor();tab=6;zoom=false;return;}
    if(tab==6&&at(400,241,1041,770)){midiMouse(x,y,e);return;}
    if(at(1170,145,200,64)){closeSwitchEditor();tab=5;zoom=false;return;}
    if(tab==5&&at(400,241,1041,770)){layersMouse(x,y,e);return;}
    if(at(34,145,1130,64)){closeSwitchEditor();tab=x<210?0:x<455?1:x<698?2:x<956?3:4;zoom=false;return;}
    if(masterMouseDown(x,y,e))return;
    for(int index=0;index<2;++index)if(macroBankButton(index).contains(x,y)){
        p.selectMacroBank(index);repaint();return;
    }
    if(at(1770,509,44,44)){
        for(int i=Character;i<=Texture;i++)if(roundToInt(val(i))!=roundToInt(specs[i].def)){
            p.params[i]->beginChangeGesture();set(i,specs[i].def);p.params[i]->endChangeGesture();
        }
        repaint();return;
    }
    if(libraryMouse(x,y))return;
    if(at(1686,1133,106,38)){oct=jlimit(-1,7,oct+(x<1723?-1:x>1754?1:0));keyboardHover=-1;repaint();return;}
    if(at(44,1083,66,108)){drag=-2;mouseDrag(e);return;}
    if(at(120,1083,66,108)){drag=-3;mouseDrag(e);return;}
    if(pianoBounds().contains(x,y)){drag=-4;mouseDrag(e);return;}
    if(tab<=1&&at(1376,258,44,45)){zoom=!zoom;repaint();return;}
    if(tab<=1 && sampleTransportMouse(x,y))return;
    if(tab<=1&&waveBox().withTrimmedTop(32).contains(x,y)){
        drag=std::abs(x-waveX(val(Start)*.01))<std::abs(x-waveX(val(End)*.01))?Start:End;
        p.params[drag]->beginChangeGesture();origin=-1;mouseDrag(e);return;
    }
    if(zoom&&x<1450)return;
    for(auto d:knobs)if(isMacro(d.id)?macroCell(d).contains(x,y):(std::abs(x-d.x)<48&&std::abs(y-d.y)<55)){
        drag=d.id;origin=float(y);auto a=p.params[drag];a->beginChangeGesture();
        if(e.getNumberOfClicks()>1)set(drag,specs[drag].def);
        startValue=a->getValue();return;
    }
    if(tab<=1){
        if(tab==0 && playFilterMenu().contains(x,y))
            menu(filters,[this](int i){s.filter=i;},playFilterMenu(),s.filter);
        if(tab==1 && at(1298,750,128,40))menu(modes,[this](int i){s.mode=i;},{1298,750,128,40},s.mode);
    }else if(tab==2){
        modulationMouse(x,y,e.getNumberOfClicks()>1);
    }else if(tab==3){
        if(at(1303,250,122,51))menu(curves,[this](int i){s.curve=i;},{1303,250,122,51},s.curve);
        if(at(1285,710,140,48))menu({tr("1 voix","1 voice"),tr("8 voix","8 voices"),tr("16 voix","16 voices"),tr("32 voix","32 voices"),tr("64 voix","64 voices")},[this](int i){s.voices=i?4<<i:1;},{1285,710,140,48},s.voices==1?0:s.voices==8?1:s.voices==16?2:s.voices==32?3:4);
        if(at(778,858,91,46))s.legato=!s.legato;
    }else if(tab==4){
        fxMouse(x,y,e.getNumberOfClicks()>1);
    }
    p.publish();
 }
 void mouseDrag(const MouseEvent& e)override{
    ScopedLock guard(p.ui);float x=e.x/scale(),y=e.y/scale();
    if(drag>=0){
        if(draggingEq)set(drag,eqGainAt(y));
        else if(origin<0)set(drag,wavePercent(x));
        else set(drag,p.params[drag]->convertFrom0to1(jlimit(0.f,1.f,startValue+(origin-y)/(e.mods.isShiftDown()?1600.f:190.f))));
        if(drag==Master)repaint();
    }else if(drag==-2)p.pitch=jlimit(-1.f,1.f,(1126-y)/26);
    else if(drag==-3)p.wheel=jlimit(0.f,1.f,(1152-y)/52);
    else if(drag==-4){
        const int n=hit(int(x),int(y));keyboardHover=n;if(n==note)return;
        const float velocity=jlimit(.12f,1.f,(y-1060)/125);
        if(s.legato && n>=0 && note>=0){
            p.keys.noteOn(mouseChannel,n,velocity);
            p.keys.noteOff(mouseChannel,note,0);
        }else{
            releaseKey(note,mouseChannel);
            if(n>=0)p.keys.noteOn(mouseChannel,n,velocity);
        }
        note=n;
    }else if(drag==-5)pad(x,y);
    else if(drag==-6){
        float speed=editCol==4?12.f:editCol==2?.25f:1.f;
        if(e.mods.isShiftDown())speed=editCol==4?1.f:speed*.2f;
        edit(startValue+(origin-y)*speed);
    }else if(drag==-7)midiDrag(y,e.mods.isShiftDown());
    else if(drag<=-10 && tab==2){
        const int row=-10-drag;
        if(row<s.routes){s.route[row].amount=modAmountAt(x,row);p.publish();}
    }
 }
 void mouseUp(const MouseEvent&)override{finish();}
 void finish(){if(drag==-5)for(auto* a:p.xy)a->endChangeGesture();if(drag>=0)p.params[drag]->endChangeGesture();if(drag==-2)p.pitch=0;releaseKey(note,mouseChannel);drag=-1;draggingEq=false;}
 void resized()override{
    layoutRegionFinder();layoutSwitchFields();
    auto k=scale();search.setBounds(Box(86,326,264,44).toFloat().transformedBy(AffineTransform::scale(k)).toNearestInt());search.setFont(Font(FontOptions(21*k)));
 }
public:
 explicit Editor(Plugin& proc):AudioProcessorEditor(proc),p(proc),s(proc.settings){
    const char* data[]={BinaryData::p0_png,BinaryData::p1_png,BinaryData::p2_png,BinaryData::p3_png,BinaryData::p4_png};
    int sizes[]={BinaryData::p0_pngSize,BinaryData::p1_pngSize,BinaryData::p2_pngSize,BinaryData::p3_pngSize,BinaryData::p4_pngSize};
    for(int i=0;i<5;i++)pages[i]=ImageCache::getFromMemory(data[i],sizes[i]);
    search.addMouseListener(&statusSearchClick,true);
    search.setComponentID("library-search");
    addAndMakeVisible(search);search.setColour(TextEditor::backgroundColourId,Colour(0xff121923));
    search.setColour(TextEditor::outlineColourId,Colours::transparentBlack);
    search.setColour(TextEditor::focusedOutlineColourId,cyan);search.setTextToShowWhenEmpty("Search instruments",Colour(0xff9aafc9));
    switchNoteField.setComponentID("keyswitch-note");
    switchNameField.setComponentID("keyswitch-name");
    for(auto* field:{&switchNoteField,&switchNameField}){
        addChildComponent(*field);field->setColour(TextEditor::backgroundColourId,Colour(0xff121923));
        field->setColour(TextEditor::outlineColourId,Colour(0xff506475));
        field->setColour(TextEditor::focusedOutlineColourId,cyan);
        field->setColour(TextEditor::textColourId,white);
    }
    switchNoteField.setInputRestrictions(3,"0123456789");switchNameField.setInputRestrictions(64);
    words();wasFrench=p.french;
    search.onTextChange=[this]{repaint();};
    setResizable(true,true);setResizeLimits(746,501,2239,1502);getConstrainer()->setFixedAspectRatio(1866./1252.);
    setSize(1120,751);startTimerHz(24);
 }
 ~Editor()override{stopTimer();closeSwitchEditor();search.removeMouseListener(&statusSearchClick);finish();stopPreview();}
};

