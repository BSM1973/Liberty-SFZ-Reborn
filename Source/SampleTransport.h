// The same controls move below the waveform when the graph is expanded.
int transportY()const{return zoom?958:663;}
Box previewButton()const{return {421,transportY(),173,40};}
Box loopButton()const{return {604,transportY(),42,40};}
Box reverseButton()const{return {656,transportY(),42,40};}
Box granularButton()const{return {715,transportY(),139,40};}
Box freezeButton()const{return {863,transportY(),90,40};}

Box midiModeButton()const{return {965,transportY(),66,40};}
Box sourceModeButton()const{return {1033,transportY(),82,40};}

// The top row of the graph stays above the draggable sample bounds.
Box previousRegionButton()const{return {waveBox().getX()+126,waveBox().getY()+4,36,28};}
Box nextRegionButton()const{return previousRegionButton().translated(42,0);}
Box followMidiButton()const{return {nextRegionButton().getRight()+8,previousRegionButton().getY(),131,28};}

Box regionMappingBounds()const{
    const int width=187;
    // Leave the mono/stereo waveform label intact at the right edge.
    return {waveBox().getRight()-203-width,followMidiButton().getY(),width,28};
}
Box regionFinderAnchor()const{
    const int left=followMidiButton().getRight()+13;
    return {left,followMidiButton().getY(),regionMappingBounds().getX()-8-left,28};
}

String regionSourceLabel(int index)const{
    const auto& bank=p.engine.bank;
    if(index<0 || index>=int(bank.zones.size()))return {};
    const auto& region=bank.zones[size_t(index)];
    const auto& name=bank.samples[size_t(region.sample)].sourceName;
    if(!name.empty())return String::fromUTF8(name.c_str());
    return tr("Racine ","Root ")+MidiMessage::getMidiNoteName(region.root,true,true,4);
}

void drawRegionNavigation(Graphics& g,int shown){
    const auto& zones=p.engine.bank.zones;
    const auto& region=zones[size_t(shown)];
    const auto prev=previousRegionButton(),next=nextRegionButton(),follow=followMidiButton();
    const Colour surface(0xff172335),outline(0xff34465d),disabled(0xff68768a);
    auto arrow=[&](Box b,int dir,bool enabled){
        g.setColour(surface);g.fillRoundedRectangle(b.toFloat(),5.f);
        g.setColour(outline);g.drawRoundedRectangle(b.toFloat().reduced(.6f),5.f,1.2f);
        const auto centre=b.getCentre().toFloat();
        Path glyph;
        glyph.startNewSubPath(centre.x-3*dir,centre.y-5);
        glyph.lineTo(centre.x+2*dir,centre.y);
        glyph.lineTo(centre.x-3*dir,centre.y+5);
        g.setColour(enabled?white:disabled);
        g.strokePath(glyph,PathStrokeType(2.f,PathStrokeType::curved,PathStrokeType::rounded));
    };
    arrow(prev,-1,shown>0);
    arrow(next,1,shown+1<int(zones.size()));
    const bool following=regionFollow();
    g.setColour(following?Colour(0xff1d3645):surface);g.fillRoundedRectangle(follow.toFloat(),5.f);
    g.setColour(following?Colour(0xff3d7184):outline);g.drawRoundedRectangle(follow.toFloat().reduced(.6f),5.f,1.2f);
    const Rectangle<float> dot(float(follow.getX()+11),float(follow.getCentreY()-3),6.f,6.f);
    g.setColour(following?cyan:white);
    if(following)g.fillEllipse(dot);else g.drawEllipse(dot,1.2f);
    text(g,follow.withTrimmedLeft(19),tr("Suivre MIDI","Follow MIDI"),16,following?cyan:white,true);

    const auto finder=regionFinderAnchor();
    g.setColour(surface);g.fillRoundedRectangle(finder.toFloat(),5.f);
    g.setColour(outline);g.drawRoundedRectangle(finder.toFloat().reduced(.6f),5.f,1.2f);
    g.setFont(Font(FontOptions(17.f,Font::bold)));g.setColour(white);
    g.drawText(regionSourceLabel(shown),finder.reduced(9,0).withTrimmedRight(15),Justification::centredLeft,true);
    const auto chevron=Point<float>(float(finder.getRight()-14),float(finder.getCentreY()));
    Path down;down.startNewSubPath(chevron.x-4,chevron.y-2);down.lineTo(chevron.x,chevron.y+2);
    down.lineTo(chevron.x+4,chevron.y-2);g.strokePath(down,PathStrokeType(1.7f));

    const auto mapping=regionMappingBounds();
    g.setColour(Colour(0xed101b2c));g.fillRect(mapping);
    const auto keys=MidiMessage::getMidiNoteName(region.lo,true,true,4)+String::charToString(0x2013)
                   +MidiMessage::getMidiNoteName(region.hi,true,true,4);
    const auto dynamics=tr("Vél. ","Vel. ")+String(region.lv)+String::charToString(0x2013)+String(region.hv);
    g.setFont(Font(FontOptions(16.f)));g.setColour(Colour(0xffa4b7ce));
    g.drawFittedText(keys+"  ·  "+dynamics,mapping,Justification::centredRight,1,.85f);
}

void transportIcon(Graphics& g,Box b,bool loop,bool active){
    if(!active){
        // Use the reference icon in both views, including its original border.
        g.setOpacity(1.f);
        g.drawImage(pages[tab],b.getX(),b.getY(),b.getWidth(),b.getHeight(),
                    b.getX(),663,b.getWidth(),b.getHeight());
        return;
    }
    badge(g,b,"",true);
    const float x=float(b.getCentreX()),y=float(b.getCentreY());
    Path path;
    path.startNewSubPath(x-9,y-1);
    if(loop)path.quadraticTo(x-9,y-6,x-5,y-6);
    else path.startNewSubPath(x-7,y-6);
    path.lineTo(x+8,y-6);
    path.startNewSubPath(x+4,y-10);path.lineTo(x+8,y-6);path.lineTo(x+4,y-2);
    path.startNewSubPath(x+9,y+1);
    if(loop)path.quadraticTo(x+9,y+6,x+5,y+6);
    else path.startNewSubPath(x+7,y+6);
    path.lineTo(x-8,y+6);
    path.startNewSubPath(x-4,y+2);path.lineTo(x-8,y+6);path.lineTo(x-4,y+10);
    g.setColour(cyan);g.strokePath(path,PathStrokeType(1.8f,PathStrokeType::curved,PathStrokeType::rounded));
}

void drawSampleTransport(Graphics& g,int shownRegion,int soundingRegion=-1){
    drawRegionNavigation(g,shownRegion);
    const bool playing=preview>=0 || sourceToken!=0;
    bool available=false;
    String hint;
    if(sourceMode){
        const auto& bank=p.engine.bank;
        const int index=playing && soundingRegion>=0?soundingRegion:shownRegion;
        const auto& region=bank.zones[size_t(index)];
        const auto& sample=bank.samples[size_t(region.sample)];
        const bool prepared=p.ioStatus.read().prepared;
        available=playing || (prepared && sourceRangeAvailable(index));
        if(!prepared)hint=tr("Moteur au repos","Engine idle");
        else if(!available)hint=tr("Plage de lecture vide","Empty playback range");
        else hint=tr("Source directe","Dry source")+" · "+String(sample.rate*.001,1)+" kHz";
    }else{
        const auto choice=auditionChoice(shownRegion);
        available=playing || choice.playable();
        hint=auditionHint(choice);
    }
    const auto b=previewButton();
    const auto ink=available?cyan:Colour(0xff93a2b7);
    badge(g,b,"",available);
    const float x=float(b.getX()+19),y=float(b.getCentreY());
    g.setColour(ink);
    if(playing)g.fillRoundedRectangle(x,y-5,10,10,1.3f);
    else{
        Path triangle;
        triangle.startNewSubPath(x,y-6);triangle.lineTo(x+10,y);triangle.lineTo(x,y+6);
        triangle.closeSubPath();g.strokePath(triangle,PathStrokeType(1.8f));
    }
    text(g,b.withTrimmedLeft(28),playing?tr("Arrêter","Stop"):tr("Préécoute","Play preview"),18,ink,true);
    transportIcon(g,loopButton(),true,s.loop);
    transportIcon(g,reverseButton(),false,s.reverse);
    if(tab==1){
        const bool granular=val(GranularOn)>.5f;
        badge(g,granularButton(),tr("Granulaire","Granular"),granular);
        badge(g,freezeButton(),tr("Gel","Freeze"),granular && s.mode!=1 && val(GrainFreeze)>.5f);
    }
    badge(g,midiModeButton(),"MIDI",!sourceMode);
    badge(g,sourceModeButton(),"Source",sourceMode);
    if(zoom){
        const Box icon(1382,264,31,31);
        fill(g,icon,Colour(0xff19212e));
        g.setColour(white);
        const float cx=float(icon.getCentreX()),cy=float(icon.getCentreY());
        for(float dx : {-1.f,1.f})for(float dy : {-1.f,1.f}){
            const auto corner=Point<float>(cx+4*dx,cy+4*dy);
            g.drawLine(corner.x+5*dx,corner.y,corner.x,corner.y,1.6f);
            g.drawLine(corner.x,corner.y,corner.x,corner.y+5*dy,1.6f);
        }
    }
    const Box info(1123,transportY()-4,299,50);
    fill(g,info,back);
    const auto count=String(shownRegion+1)+" / "+String(int(p.engine.bank.zones.size()));
    const auto source=p.selected<5?tr("DÉMO","DEMO"):String("SFZ");
    g.setColour(white);g.setFont(Font(FontOptions(16.f,Font::bold)));
    const bool differentVoice=playing && (sourceMode || !regionFollow()) && soundingRegion>=0 && soundingRegion!=shownRegion;
    const auto detail=differentVoice?tr("EN LECTURE ","PLAYING ")+String(soundingRegion+1):source;
    g.drawFittedText(tr("RÉGION ","REGION ")+count+"   ·   "+detail,info.withHeight(24),Justification::centredRight,1,.85f);
    g.setColour(available?cyan:Colour(0xffbac9da));
    g.drawFittedText(hint,info.withTrimmedTop(24),Justification::centredRight,1,.85f);
}

bool sampleTransportMouse(int x,int y){
    if(previousRegionButton().contains(x,y)){
        stepRegion(-1);return true;
    }
    if(nextRegionButton().contains(x,y)){
        stepRegion(1);return true;
    }
    if(followMidiButton().contains(x,y)){
        setRegionFollow(!regionFollow());return true;
    }
    if(regionFinderAnchor().contains(x,y)){
        openRegionFinder();return true;
    }
    if(midiModeButton().contains(x,y) || sourceModeButton().contains(x,y)){
        setSourceMode(sourceModeButton().contains(x,y));return true;
    }
    if(previewButton().contains(x,y)){
        if(preview>=0 || sourceToken!=0)stopPreview();else startAudition();
    }else if(loopButton().contains(x,y) || reverseButton().contains(x,y)){
        if(loopButton().contains(x,y))s.loop=!s.loop;
        else s.reverse=!s.reverse;
        p.publish();
        p.updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));
    }else if(tab==1 && (granularButton().contains(x,y)||freezeButton().contains(x,y))){
        auto toggle=[&](int i,float value){
            p.params[i]->beginChangeGesture();set(i,value);p.params[i]->endChangeGesture();
        };
        if(granularButton().contains(x,y))toggle(GranularOn,val(GranularOn)>.5f?0.f:1.f);
        else if(s.mode!=1){
            if(val(GranularOn)<.5f){toggle(GranularOn,1);toggle(GrainFreeze,1);}
            else toggle(GrainFreeze,val(GrainFreeze)>.5f?0.f:1.f);
        }
    }else return false;
    repaint();return true;
}
