// The same controls move below the waveform when the graph is expanded.
int transportY()const{return zoom?958:663;}
Box previewButton()const{return {421,transportY(),173,40};}
Box loopButton()const{return {604,transportY(),42,40};}
Box reverseButton()const{return {656,transportY(),42,40};}
Box granularButton()const{return {715,transportY(),184,40};}
Box freezeButton()const{return {910,transportY(),157,40};}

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

void drawSampleTransport(Graphics& g,int shownRegion){
    const auto choice=auditionChoice(shownRegion);
    const bool playing=preview>=0,available=playing||choice.playable();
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
    const Box info(1082,transportY()-4,340,50);
    fill(g,info,back);
    const auto count=String(shownRegion+1)+" / "+String(int(p.engine.bank.zones.size()));
    const auto source=p.selected<5?tr("DÉMO","DEMO"):String("SFZ");
    g.setColour(white);g.setFont(Font(FontOptions(16.f,Font::bold)));
    g.drawText(tr("RÉGION ","REGION ")+count+"   ·   "+source,info.withHeight(24),Justification::centredRight);
    g.setColour(available?cyan:Colour(0xffbac9da));
    g.drawFittedText(auditionHint(choice),info.withTrimmedTop(24),Justification::centredRight,1,.85f);
}

bool sampleTransportMouse(int x,int y){
    if(previewButton().contains(x,y)){
        if(preview>=0)stopPreview();else startAudition();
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
