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
 int lastSize=-1,lastCategory=-1;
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
 bool wasFrench=false;
 void timerCallback()override{
    ScopedLock guard(p.ui);
    if(wasFrench!=p.french){words();wasFrench=p.french;}
    if(tab==4 && fxSelected>=0) spectrum.update(p.outputTap, juce::Time::getMillisecondCounterHiRes());
    repaint();
 }
 void filterList(){
    auto query=search.getText();
    if(lastSize!=p.library.size()||lastCategory!=category||lastFavourites!=favourites||
       lastQuery!=query||(favourites&&lastStars!=p.favs)){
        lastSize=p.library.size();lastCategory=category;lastFavourites=favourites;
        lastQuery=query;lastStars=p.favs;
        rows.clear();
        for(int i=0;i<lastSize;i++){
            if(favourites&&!p.favs.contains(p.library[i]))continue;
            if(category&&category!=jmin(i,5)+1)continue;
            if(query.isEmpty()||p.label(i).containsIgnoreCase(query))rows.push_back(i);
        }
    }
    scroll=jlimit(0,jmax(0,int(rows.size())-5),scroll);
 }
 void star(int i){auto a=p.library[i];if(p.favs.contains(a))p.favs.removeString(a);else p.favs.add(a);}
 void menu(StringArray list,std::function<void(int)> f){
    PopupMenu m;int id=1;for(auto a:list)m.addItem(id++,a);
    m.showMenuAsync(PopupMenu::Options().withTargetComponent(this),[safe=Component::SafePointer<Editor>(this),f](int n){
        if(safe&&n){ScopedLock guard(safe->p.ui);f(n-1);safe->p.publish();}
    });
 }
 void choose(){
    chooser=std::make_unique<FileChooser>("Open SFZ",File{},"*.sfz");
    chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::canSelectMultipleItems,[safe=Component::SafePointer<Editor>(this)](const FileChooser& c){
        StringArray paths;
        for(auto f:c.getResults())if(f.existsAsFile())paths.add(f.getFullPathName());
        if(safe)safe->filesDropped(paths,0,0);
    });
 }
 bool isInterestedInFileDrag(const StringArray& files)override{
    for(auto& path:files)if(path.endsWithIgnoreCase(".sfz"))return true;
    return false;
 }
 void filesDropped(const StringArray& files,int,int)override{
    ScopedLock guard(p.ui);
    String first;
    for(auto& path:files)if(path.endsWithIgnoreCase(".sfz")){
        if(first.isEmpty())first=path;
        p.library.addIfNotAlreadyThere(path);
    }
    if(first.isEmpty())return;
    category=0;favourites=false;search.clear();scroll=p.library.indexOf(first);assignSound(first);
 }
 void layout(){
    knobs={{Master,1782,68},{Character,1564,632},{Motion,1731,632},{Space,1564,832},{Texture,1731,832}};
    if(tab==0)knobs.insert(knobs.end(),{{Attack,487,913},{Decay,598,913},{Sustain,710,913},{Release,821,913},{Cutoff,1088,913},{Resonance,1277,913}});
    if(tab==1&&val(GranularOn)>.5f){
        for(int i=0;i<5;i++)knobs.push_back({GrainSize+i,525+197*i,891});
    }else if(tab==1||tab==2)for(int i=0;i<4;i++)knobs.push_back({(tab==1?Start:Rate)+i,590+217*i,tab==1?890:578});
    if(tab==3)knobs.insert(knobs.end(),{{Sensitivity,647,578},{Pressure,917,578},{Bend,1190,578},{Glide,598,857}});
    if (tab == 4) layoutFx();
 }
 void fill(Graphics& g,Box b,Colour c){g.setColour(c);g.fillRect(b);}
 void text(Graphics& g,Box b,String t,float size,Colour c,bool bold=false,bool left=false){
    g.setColour(c);g.setFont(Font(FontOptions(size,bold?Font::bold:Font::plain)));
    g.drawText(t,b,left?Justification::centredLeft:Justification::centred,true);
 }
 void badge(Graphics& g,Box b,String t,bool on=false){
    g.setColour(on?Colour(0xff203d4e):Colour(0xff121924));g.fillRoundedRectangle(b.toFloat(),5);
    g.setColour(on?cyan:Colour(0xff34455d));g.drawRoundedRectangle(b.toFloat(),5,1.4f);
    text(g,b,t,19,on?cyan:white);
 }
 #include "LayerPage.h"
 #include "MidiPage.h"
 #include "Language.h"
 #include "FxPage.h"
 void dial(Graphics& g,Dial d){
    int i=d.id,x=d.x,y=d.y;bool big=i>=Character&&i<=Texture;
    if(std::abs(val(i)-specs[i].def)<.0001f&&i<Drive)return;
    auto col=(i==Motion||i==Texture||i==Cutoff||i==Resonance||i==Transpose||i>=Rate)?violet:cyan;
    float radius=big?48.f:28.f;
    const bool fxDial = tab == 4 && i >= Drive;
    if (!fxDial) fill(g,{x-int(radius)-4,y-int(radius)-4,int(radius)*2+8,int(radius)*2+8},back);
    auto angle=-2.36f+4.72f*p.params[i]->getValue();
    for(int j=0;j<2;j++){
        Path arc;arc.addCentredArc(float(x),float(y),radius,radius,0,-2.36f,j?angle:2.36f,true);
        g.setColour(j?col:Colour(0xff35485e));g.strokePath(arc,PathStrokeType(big?3.5f:2.f));
    }
    g.setColour(Colour(0xff364960));g.drawEllipse(x-radius*.75f,y-radius*.75f,radius*1.5f,radius*1.5f,1.6f);
    g.setColour(col);g.drawLine(x+std::sin(angle)*radius*.32f,y-std::cos(angle)*radius*.32f,x+std::sin(angle)*radius*.64f,y-std::cos(angle)*radius*.64f,big?3:2);
    String v=String(int(val(i)))+"%";
    if(i==Master)v=String(val(i),1)+" dB";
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
    Box b=i==Master?Box(1654,66,95,30):Box(x-51,y+(big?88:60),102,24);
    if (!fxDial) fill(g,b,back);
    text(g,b,v,i==Master?21:17,col);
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
 Box waveBox()const{return zoom?Box(416,374,1008,565):Box(424,374,994,242);}
 int waveX(double fraction)const{
    const auto b=waveBox();
    return b.getX()+29+roundToInt(jlimit(0.,1.,fraction)*(b.getWidth()-62));
 }
 float wavePercent(float x)const{return jlimit(0.f,100.f,100*(x-waveX(0))/(waveX(1)-waveX(0)));}
 const WaveformPreview::Data& waveData(const Region& region) {
    const auto& sample=p.engine.bank.samples[region.sample];
    return wavePreview.select(p.waveformRevision,region.sample,sample,region.sourceRange(sample.size()));
 }
 void waveform(Graphics& g){
    const auto& bank=p.engine.bank;
    const int z=jlimit(0,int(bank.zones.size())-1,p.zone.load());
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
    const int cursor=waveX(p.position.load());
    fill(g,{cursor,b.getY()+34,1,b.getHeight()-38},cyan);
    Path pointer;
    pointer.startNewSubPath(float(cursor-5),float(b.getY()+34));
    pointer.lineTo(float(cursor+5),float(b.getY()+34));
    pointer.lineTo(float(cursor),float(b.getY()+42));pointer.closeSubPath();
    g.setColour(cyan);g.fillPath(pointer);
    if(val(GranularOn)>.5f){
        int count=p.grainCount.load(std::memory_order_acquire);
        for(int i=0;i<count;i++){
            const auto& marker=p.grainMarkers[i];
            float power=jlimit(0.f,1.f,marker.power.load());
            float gx=float(waveX(marker.pos.load())),gy=y+marker.pan.load()*b.getHeight()*.26f;
            float radius=4+power*7;
            Colour col=(i%2?violet:cyan);
            g.setColour(col.withAlpha(power*.22f));
            g.fillEllipse(gx-radius*2,gy-radius*2,radius*4,radius*4);
            g.setColour(col.withAlpha(.2f+.8f*power));
            g.drawVerticalLine(roundToInt(gx),float(b.getY()+40),float(b.getBottom()-22));
            g.fillEllipse(gx-radius,gy-radius,2*radius,2*radius);
        }
    }
    text(g,b.withHeight(38).reduced(18,0),tr("RÉGION  ","REGION  ")+String(z+1).paddedLeft('0',2),16,white,false,true);
    const String label=source.r.empty()?tr("ONDE MONO","MONO WAVEFORM"):tr("ONDE STÉRÉO","STEREO WAVEFORM");
    text(g,{b.getRight()-196,b.getY(),184,38},label,16,cyan);
 }
 void library(Graphics& g){
    filterList();int id=tab==5?p.library.indexOf(p.paths[target]):p.selected;
    if(favourites)badge(g,{316,259,42,42},"*",true);
    if(category)badge(g,{44,387,315,44},cats[category-1],true);
    fill(g,{320,446,38,30},back);text(g,{320,446,38,30},String(int(rows.size())).paddedLeft('0',2),17,white);
    for(int k=0;k<5;k++){
        int y=480+k*83,i=k+scroll<int(rows.size())?rows[k+scroll]:-1;
        Box b(43,y,317,83);
        if(i!=k||id!=0){
            fill(g,b,back);
            if(i<0)continue;
            if(id==i)badge(g,b.reduced(1),"",true);
            g.drawImage(pages[0],52,y+15,53,53,52,495+(i%5)*83,53,53);
            text(g,{118,y+12,197,34},p.label(i),22,white,true,true);
            text(g,{118,y+44,197,24},cats[jmin(5,i)],15,white,false,true);
            text(g,{315,y+20,34,40},String::charToString(0x2606),24,white);
        }
        if(i>=0&&p.favs.contains(p.library[i]))text(g,{315,y+20,34,40},String::charToString(0x2605),24,cyan);
    }
    id=p.selected;
    if(id||p.library.size()!=5){
        fill(g,{1480,306,330,92},back);g.drawImage(pages[0],1484,314,73,73,52,495+(id%5)*83,53,53);
        text(g,{1572,318,232,42},p.label(id),29,white,true,true);
        text(g,{1572,358,230,30},cats[jmin(id,5)],17,white,false,true);
        fill(g,{1550,415,185,43},back);text(g,{1550,415,185,43},String(id+1)+"  /  "+String(p.library.size()),19,white);
    }
    if(p.favs.contains(p.library[id]))badge(g,{1770,257,42,40},String::charToString(0x2605),true);
 }
 void centre(Graphics& g){
    if(tab<=1){
        if(p.selected){
            // The empty strip over the reference title keeps its horizontal panel gradient.
            g.drawImage(pages[tab],418,250,810,117,418,248,810,1);
            g.setColour(cyan);g.fillEllipse(422.f,265.f,8.f,8.f);
            const auto source=p.selected<5 ? tr("MOTEUR  /  DÉMONSTRATION","SAMPLE ENGINE   /   DEMO SOURCE")
                                           : tr("MOTEUR  /  SFZ","SAMPLE ENGINE   /   SFZ");
            text(g,{440,252,782,32},source,18,cyan,false,true);
            text(g,{422,284,798,52},p.label(p.selected),48,white,true,true);
            text(g,{424,337,798,26},cats[jmin(5,p.selected)],18,white,false,true);
        }
        fill(g,{1100,658,325,49},back);
        const int regions=int(p.engine.bank.zones.size());
        const auto count=regions==1?tr(" RÉGION"," REGION"):tr(" RÉGIONS"," REGIONS");
        text(g,{1100,658,325,49},String(regions)+count+"   /   "+(p.selected<5?tr("DÉMO","DEMO"):String("SFZ")),17,white);
        badge(g,{421,663,173,40},preview<0?tr("Préécoute","Play preview"):String("Stop"),true);
        if(s.loop)badge(g,{604,663,42,40},"L",true);
        if(s.reverse)badge(g,{656,663,42,40},"R",true);
        if(tab==1){
            bool enabled=val(GranularOn)>.5f;
            badge(g,{715,663,184,40},tr("Granulaire","Granular"),enabled);
            badge(g,{910,663,157,40},tr("Gel","Freeze"),enabled&&s.mode!=1&&val(GrainFreeze)>.5f);
        }
        if(tab==0){
            if(s.filter)badge(g,{1326,752,98,35},filters[s.filter]);
            if(val(Attack)!=24||val(Decay)!=370||val(Sustain)!=72||val(Release)!=1160){
                double a=.04+.19*std::sqrt(val(Attack)/5000.),d=.05+.22*std::sqrt(val(Decay)/5000.),r=.06+.35*std::sqrt(val(Release)/8000.),h=val(Sustain)/100.;
                graph(g,{418,797,472,71},cyan,[=](double t){return t<a?t/a:t<a+d?1-(1-h)*(t-a)/d:t<1-r?h:h*(1-t)/r;});
            }
            if(s.filter||val(Cutoff)!=3810||val(Resonance)!=24)
                graph(g,{951,797,472,71},violet,[&](double t){
                    double x=std::log(30*std::pow(667.,t)/val(Cutoff)),q=std::exp(-x*x*10);
                    return s.filter==3?q:.75/(1+std::exp(x*(s.filter==2?-4:s.filter==0?6:3)))+q*val(Resonance)*.003;
                });
        }else{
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
        waveform(g);
    }else if(tab==2){
        if(p.french||s.shape)badge(g,{1301,253,119,44},waves[s.shape]);
        s.p[Phase]=val(Phase);
        graph(g,{422,312,997,229},violet,[&](double t){return .5+s.wave(t*val(Rate)*1.2)*val(Depth)*.005;});
        fill(g,{418,770,1009,231},back);
        for(int i=0;i<s.routes;i++){
            int y=775+58*i;auto a=s.route[i];
            badge(g,{424,y,42,40},String::charToString(0x23fb),a.active);
            badge(g,{478,y,251,40},sources[a.src]);badge(g,{775,y,251,40},targets[a.dst]);
            fill(g,{1039,y+15,250,10},white);int len=(100+a.amount)*250/200;
            fill(g,{1039,y+15,len,10},cyan);g.setColour(Colours::white);g.fillEllipse(1025.f+len,y+7.f,28,26);
            text(g,{1296,y,75,40},String(a.amount)+"%",18,cyan);badge(g,{1376,y,40,40},"x");
        }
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
 Box keyBox(int n)const{
    static constexpr int index[]={0,1,1,2,2,3,4,4,5,5,6,6};
    int x=206+int((n/12*7+index[n%12])*68.55);
    return MidiMessage::isMidiNoteBlack(n)?Box(x-20,1083,39,68):Box(x,1083,65,108);
 }
 int hit(int x,int y){
    if(!Box(206,1083,1440,108).contains(x,y))return -1;
    for(int n=0;n<36;++n)
        if(MidiMessage::isMidiNoteBlack(n)&&keyBox(n).contains(x,y))return (oct+1)*12+n;
    static constexpr int whites[]={0,2,4,5,7,9,11};
    const int whiteKey=(x-206)*21/1440;
    return (oct+1+whiteKey/7)*12+whites[whiteKey%7];
 }
 void stop(int& k){if(k>=0)p.keys.noteOff(1,k,0);k=-1;}
 void keyboard(Graphics& g){
    for(int i=0;i<36;i++){
        int n=(oct+1)*12+i;
        auto b=keyBox(i);
        if(oct!=2&&i%12==0){
            auto label=b.withTrimmedTop(74).withHeight(23).reduced(10,0);
            fill(g,label,Colour(0xffd5deeb));text(g,label,"C"+String(n/12-1),17,back);
        }
        if(p.engine.bank.switches[n])fill(g,{b.getX()+4,b.getY()+3,b.getWidth()-8,9},p.currentSwitch.load()==n?cyan:violet);
        if(p.keys.isNoteOnForChannels(65535,n)){
            g.setColour(cyan.withAlpha(.64f));g.fillRoundedRectangle(b.toFloat(),5);
        }
    }
    if(oct!=2){fill(g,{1723,1134,29,34},back);text(g,{1723,1134,29,34},String(oct),21,white);}
    for(int i=0;i<2;i++){
        int x=i?142:66;float v=i?p.wheel.load():.5f+.5f*p.pitch.load();
        if(v!=(i?0.f:.5f)){
            fill(g,{x,1096,22,62},Colour(0xff233549));fill(g,{x,1147-int(50*v),22,10},cyan);
        }
    }
 }
 void paint(Graphics& g)override{
    ScopedLock guard(p.ui);g.fillAll(back);g.addTransform(AffineTransform::scale(scale()));
    g.drawImageAt(pages[tab>=5?0:tab],0,0);
    badge(g,{1388,47,184,43},"MIDI   /   AUDIO",true);
    fill(g,{45,1213,1350,33},Colour(0xff0d111a));
    auto& bank=p.engine.bank;
    String info=p.status;
    if(info=="READY")info=tr("PRÊT","READY");
    if(info=="LOADING")info=tr("CHARGEMENT","LOADING");
    if(info=="Invalid preset")info=tr("Preset invalide","Invalid preset");
    if(bank.stream)info+="    /    STREAM    GAPS (frames) "+String(bank.stream->misses.load())+"    ERR "+String(bank.stream->errors.load());
    int sw=p.currentSwitch.load();
    if(sw>=0&&sw<128)info+="    /    KS "+String(sw)+" "+String::fromUTF8(bank.labels[sw].c_str());
    text(g,{50,1213,1330,33},"LIBERTY SFZ REBORN    /    "+info,17,cyan,false,true);
    if(s.mute)badge(g,{1614,43,44,48},"M",true);
    library(g);layout();if(tab==5)layersPage(g);else if(tab==6)midiPage(g);else centre(g);
    for(auto d:knobs)if(!zoom||d.x>1450)dial(g,d);
    keyboard(g);captions(g);
 }
 void mouseWheelMove(const MouseEvent& e,const MouseWheelDetails& w)override{
    ScopedLock guard(p.ui);int x=int(e.x/scale()),y=int(e.y/scale());
    if(x<378){scroll+=w.deltaY<0?1:-1;filterList();return;}
    for(auto d:knobs)if((!zoom||d.x>1450)&&std::abs(x-d.x)<47&&std::abs(y-d.y)<56){
        auto a=p.params[d.id];a->beginChangeGesture();set(d.id,a->convertFrom0to1(jlimit(0.f,1.f,a->getValue()+w.deltaY*.1f)));a->endChangeGesture();
    }
 }
 void mouseDown(const MouseEvent& e)override{
    ScopedLock guard(p.ui);
    int x=int(e.x/scale()),y=int(e.y/scale());
    auto at=[&](int a,int b,int w,int h){return Box(a,b,w,h).contains(x,y);};
    layout();filterList();
    if(at(1556,150,266,55)){wasFrench=p.french=x<1690;words();return;}
    if(at(1373,145,173,64)){tab=6;zoom=false;return;}
    if(tab==6&&at(400,241,1041,770)){midiMouse(x,y,e);return;}
    if(at(1170,145,200,64)){tab=5;zoom=false;return;}
    if(tab==5&&at(400,241,1041,770)){layersMouse(x,y,e);return;}
    if(at(34,145,1130,64)){tab=x<210?0:x<455?1:x<698?2:x<956?3:4;zoom=false;return;}
    if(at(1386,45,190,49)){
        AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,"Liberty SFZ Reborn",String(REBORN_VERSION)+"   /   Liberty Music Software\n"+tr("Déposez un SFZ. Glissez les potentiomètres verticalement. Double-cliquez pour les réinitialiser.","Drop an SFZ. Drag dials vertically. Double-click to reset."));return;
    }
    if(at(1610,32,49,72))s.mute=!s.mute;
    if(at(1770,509,44,44))for(int i=Character;i<=Texture;i++){p.params[i]->beginChangeGesture();set(i,specs[i].def);p.params[i]->endChangeGesture();}
    if(at(315,258,45,44)){favourites=!favourites;scroll=0;}
    if(at(43,385,317,47)){StringArray options=cats;options.insert(0,tr("Toutes les catégories","All categories"));menu(options,[this](int i){category=i;scroll=0;});}
    if(at(43,480,317,415)){
        int k=scroll+(y-480)/83;
        if(k<int(rows.size())){int i=rows[k];if(x>311)star(i);else{assignSound(p.library[i]);}}
    }
    if(at(43,941,317,54))choose();
    if(at(1770,256,43,42))star(p.selected);
    if(at(1480,415,43,43)||at(1771,415,44,43)){
        if(rows.empty())return;
        int n=int(rows.size());
        auto it=std::find(rows.begin(),rows.end(),tab==5?p.library.indexOf(p.paths[target]):p.selected);
        int k=it==rows.end()?(x<1600?n-1:0):(int(it-rows.begin())+(x<1600?-1:1)+n)%n;
        assignSound(p.library[rows[k]]);scroll=jlimit(jmax(0,k-4),k,scroll);
    }
    if(at(1686,1133,106,38))oct=jlimit(-1,6,oct+(x<1723?-1:x>1754?1:0));
    if(at(44,1082,142,111)){drag=x<115?-2:-3;mouseDrag(e);return;}
    if(at(206,1083,1440,108)){drag=-4;mouseDrag(e);return;}
    if(tab<=1&&at(1376,258,44,45)){zoom=!zoom;return;}
    if(tab<=1&&waveBox().withTrimmedTop(32).contains(x,y)){
        drag=std::abs(x-waveX(val(Start)*.01))<std::abs(x-waveX(val(End)*.01))?Start:End;
        p.params[drag]->beginChangeGesture();origin=-1;mouseDrag(e);return;
    }
    if(zoom&&x<1450)return;
    if(tab==1&&(at(715,663,184,40)||at(910,663,157,40))){
        auto toggle=[&](int i,float v){
            p.params[i]->beginChangeGesture();set(i,v);p.params[i]->endChangeGesture();
        };
        if(x<900)toggle(GranularOn,val(GranularOn)>.5f?0.f:1.f);
        else if(s.mode!=1){
            if(val(GranularOn)<.5f){toggle(GranularOn,1);toggle(GrainFreeze,1);}
            else toggle(GrainFreeze,val(GrainFreeze)>.5f?0.f:1.f);
        }
        return;
    }
    for(auto d:knobs)if(std::abs(x-d.x)<(d.x>1450&&d.id!=Master?70:48)&&std::abs(y-d.y)<(d.x>1450&&d.id!=Master?84:55)){
        drag=d.id;origin=float(y);auto a=p.params[drag];a->beginChangeGesture();
        if(e.getNumberOfClicks()>1)set(drag,specs[drag].def);
        startValue=a->getValue();return;
    }
    if(tab<=1){
        if(at(421,662,175,43)){
            if(preview>=0)stop(preview);
            else{auto& z=p.engine.bank.zones[size_t(jlimit(0,int(p.engine.bank.zones.size())-1,p.zone.load()))];preview=jlimit(0,127,jlimit(jmin(z.lo,z.hi),jmax(z.lo,z.hi),60));p.keys.noteOn(1,preview,.8f);}
        }
        if(at(603,661,45,44))s.loop=!s.loop;
        if(at(655,661,44,44))s.reverse=!s.reverse;
        if(at(1298,750,128,40)){
            if(tab==0)menu(filters,[this](int i){s.filter=i;});
            else menu(modes,[this](int i){s.mode=i;});
        }
    }else if(tab==2){
        if(at(1300,251,122,49))menu(waves,[this](int i){s.shape=i;});
        if(at(1312,710,111,45)&&s.routes<4)s.route[s.routes++]=Route{};
        for(int i=0;i<s.routes;i++)if(at(423,774+i*58,996,43)){
            if(x<470)s.route[i].active=!s.route[i].active;
            else if(x<735)menu(sources,[this,i](int n){s.route[i].src=n;});
            else if(x<1030)menu(targets,[this,i](int n){s.route[i].dst=n;});
            else if(x<1369){drag=-10-i;mouseDrag(e);}
            else{for(int j=i+1;j<s.routes;j++)s.route[j-1]=s.route[j];--s.routes;}
            break;
        }
    }else if(tab==3){
        if(at(1303,250,122,51))menu(curves,[this](int i){s.curve=i;});
        if(at(1285,710,140,48))menu({tr("1 voix","1 voice"),tr("8 voix","8 voices"),tr("16 voix","16 voices"),tr("32 voix","32 voices"),tr("64 voix","64 voices")},[this](int i){s.voices=i?4<<i:1;});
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
    }else if(drag==-2)p.pitch=jlimit(-1.f,1.f,(1126-y)/26);
    else if(drag==-3)p.wheel=jlimit(0.f,1.f,(1152-y)/52);
    else if(drag==-4){
        const int n=hit(int(x),int(y));if(n==note)return;
        const float velocity=jlimit(.12f,1.f,(y-1060)/125);
        if(s.legato && n>=0 && note>=0){
            p.keys.noteOn(1,n,velocity);
            p.keys.noteOff(1,note,0);
        }else{
            stop(note);
            if(n>=0)p.keys.noteOn(1,n,velocity);
        }
        note=n;
    }else if(drag==-5)pad(x,y);
    else if(drag==-6){
        float speed=editCol==4?12.f:editCol==2?.25f:1.f;
        if(e.mods.isShiftDown())speed=editCol==4?1.f:speed*.2f;
        edit(startValue+(origin-y)*speed);
    }else if(drag==-7)midiDrag(y,e.mods.isShiftDown());
    else if(drag<=-10){s.route[-10-drag].amount=jlimit(-100,100,int((x-1039)*.8f)-100);p.publish();}
 }
 void mouseUp(const MouseEvent&)override{finish();}
 void finish(){if(drag==-5)for(auto* a:p.xy)a->endChangeGesture();if(drag>=0)p.params[drag]->endChangeGesture();if(drag==-2)p.pitch=0;stop(note);drag=-1;draggingEq=false;}
 void resized()override{
    auto k=scale();search.setBounds(Box(86,326,264,44).toFloat().transformedBy(AffineTransform::scale(k)).toNearestInt());search.setFont(Font(FontOptions(21*k)));
 }
public:
 explicit Editor(Plugin& proc):AudioProcessorEditor(proc),p(proc),s(proc.settings){
    const char* data[]={BinaryData::p0_png,BinaryData::p1_png,BinaryData::p2_png,BinaryData::p3_png,BinaryData::p4_png};
    int sizes[]={BinaryData::p0_pngSize,BinaryData::p1_pngSize,BinaryData::p2_pngSize,BinaryData::p3_pngSize,BinaryData::p4_pngSize};
    for(int i=0;i<5;i++)pages[i]=ImageCache::getFromMemory(data[i],sizes[i]);
    addAndMakeVisible(search);search.setColour(TextEditor::backgroundColourId,Colour(0xff121923));
    search.setColour(TextEditor::outlineColourId,Colours::transparentBlack);
    search.setColour(TextEditor::focusedOutlineColourId,cyan);search.setTextToShowWhenEmpty("Search instruments",Colour(0xff9aafc9));
    words();wasFrench=p.french;
    search.onTextChange=[this]{scroll=0;};
    setResizable(true,true);setResizeLimits(746,501,2239,1502);getConstrainer()->setFixedAspectRatio(1866./1252.);
    setSize(1120,751);startTimerHz(24);
 }
 ~Editor()override{stopTimer();finish();stop(preview);}
};
