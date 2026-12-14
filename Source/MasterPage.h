// Included in Editor. Geometry is in the original 1866 x 1252 faceplate.
std::array<float,2> masterPeaks{};
static Box masterSpeaker(){return {1610,32,49,72};}
static Box masterReadout(){return {1659,66,87,27};}
static Box masterKnob(){return {1746,32,73,71};}
static bool masterGainHit(int x,int y){
    return masterReadout().contains(x,y) || masterKnob().contains(x,y);
}

void drawMaster(Graphics& g){
    auto clear=[&](Box b){
        g.setGradientFill(ColourGradient(Colour(0xff202737),1613,30,
                                         Colour(0xff161c27),1820,106,false));
        g.fillRect(b);
    };
    if(p.french){
        const Box title(1662,44,74,21);
        clear(title);
        g.setColour(Colour(0xffa4b4c8));
        g.setFont(Font(FontOptions(Font::getDefaultMonospacedFontName(),16.f,Font::plain))
                  .withExtraKerningFactor(.11f));
        g.drawText("NIVEAU",title,Justification::centred,false);
    }
    if(s.mute){
        clear({1622,54,30,28});
        Path speaker;
        speaker.startNewSubPath(1628,65);speaker.lineTo(1632,65);
        speaker.lineTo(1638,60);speaker.lineTo(1638,76);
        speaker.lineTo(1632,71);speaker.lineTo(1628,71);speaker.closeSubPath();
        g.setColour(cyan);g.strokePath(speaker,PathStrokeType(2.f));
        g.drawLine(1642,64,1649,72,2.f);g.drawLine(1649,64,1642,72,2.f);
    }
    const float db=val(Master);
    if(std::abs(db)>.049f){
        clear({1751,37,62,54});
        constexpr float sweep=2.35619f, unity=1.135f;
        // The printed unity pointer sits at 65 degrees.
        const float angle=db<0 ? jmap(db,-60.f,0.f,-sweep,unity) : jmap(db,0.f,12.f,unity,sweep);
        Path track,arc;
        track.addCentredArc(1782,68,28,28,0,-sweep,sweep,true);
        const PathStrokeType stroke(2.f,PathStrokeType::curved,PathStrokeType::rounded);
        g.setColour(Colour(0xff344459));g.strokePath(track,stroke);
        g.setColour(cyan);
        if(angle>-sweep){
            arc.addCentredArc(1782,68,28,28,0,-sweep,angle,true);
            g.strokePath(arc,stroke);
        }
        g.setColour(Colour(0xff1b2533));g.fillEllipse(1761.f,47.f,42.f,42.f);
        g.setColour(Colour(0xff40536b));g.drawEllipse(1761.f,47.f,42.f,42.f,1.3f);
        const float dx=std::sin(angle),dy=-std::cos(angle);
        g.setColour(cyan);g.drawLine(1782+dx*7,68+dy*7,1782+dx*16,68+dy*16,2.f);
        auto value=masterReadout();
        clear(value);
        g.setColour(white);
        g.setFont(Font(FontOptions(Font::getDefaultMonospacedFontName(),20.f,Font::plain)));
        g.drawFittedText(String(db,1)+" dB",value,Justification::centred,1,.85f);
    }
    text(g,{1627,92,35,16},tr("G/D","L/R"),12,Colour(0xff9aaac0),true);
    for(size_t channel=0;channel<masterPeaks.size();++channel){
        const Rectangle<float> bar(1666.f,97.f+5.f*float(channel),65.f,3.f);
        g.setColour(Colour(0xff304055));g.fillRoundedRectangle(bar,1.f);
        const float peak=masterPeaks[channel];
        const float fraction=jlimit(0.f,1.f,1.f+Decibels::gainToDecibels(peak,-60.f)/60.f);
        if(fraction>0){
            g.setColour(peak>1.f?Colour(0xfff1a36e):channel==0?cyan:Colour(0xff82aaff));
            g.fillRoundedRectangle(bar.withWidth(bar.getWidth()*fraction),1.f);
        }
    }
}

bool masterMouseDown(int x,int y,const MouseEvent& e){
    if(masterSpeaker().contains(x,y)){
        s.mute=!s.mute;p.publish();
        p.updateHostDisplay(AudioProcessorListener::ChangeDetails{}.withNonParameterStateChanged(true));
        repaint();return true;
    }
    if(!masterGainHit(x,y))return false;
    auto* a=p.params[Master];
    drag=Master;origin=float(y);a->beginChangeGesture();
    if(e.getNumberOfClicks()>1 && val(Master)!=0.f)set(Master,0.f);
    startValue=a->getValue();repaint();
    return true;
}

void masterWheel(float delta,bool fine){
    const int current=roundToInt(val(Master)*10);
    const int next=jlimit(-600,120,current+(delta>0?1:-1)*(fine?1:10));
    if(next==current)return;
    auto* a=p.params[Master];a->beginChangeGesture();
    set(Master,float(next)*.1f);a->endChangeGesture();repaint();
}
