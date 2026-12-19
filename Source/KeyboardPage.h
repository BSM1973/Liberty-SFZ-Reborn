// The three octaves use the key boundaries of the 1866 x 1252 faceplate.
static constexpr int mouseChannel=1,previewChannel=2;
static Box pianoBounds(){return {206,1083,1440,108};}
static constexpr int keyCount=36;

static int whiteEdge(int whiteIndex){
    return pianoBounds().getX()+whiteIndex*pianoBounds().getWidth()/21;
}
static Box keyBox(int semitone){
    static constexpr int positions[]={0,1,1,2,2,3,4,4,5,5,6,6};
    const int slot=semitone/12*7+positions[semitone%12];
    const int x=whiteEdge(slot),top=pianoBounds().getY();
    if(MidiMessage::isMidiNoteBlack(semitone))return {x-19,top,39,68};
    return {x,top,whiteEdge(slot+1)-x-3,pianoBounds().getHeight()};
}
int hit(int x,int y)const{
    if(!pianoBounds().contains(x,y))return -1;
    const int base=(oct+1)*12;
    // A black key owns its whole upper rectangle, even where it overlaps a white key.
    for(bool black : {true,false}){
        for(int i=0;i<keyCount;++i){
            if(MidiMessage::isMidiNoteBlack(i)!=black)continue;
            auto b=keyBox(i);
            if(!black)b=b.withWidth(b.getWidth()+3);
            if(b.contains(x,y))return base+i<=127?base+i:-1;
        }
    }
    return -1;
}
void releaseKey(int& noteToRelease,int channel){
    if(noteToRelease>=0)p.keys.noteOff(channel,noteToRelease,0);
    noteToRelease=-1;
}
void stopPreview(){
    releaseKey(preview,previewChannel);
    if(sourceToken!=0){
        p.stopSourceAudition(sourceToken);
        sourceToken=0;
    }
}
void syncPreview(){
    if(sourceToken!=0 && !p.sourceAuditionRunning(sourceToken))sourceToken=0;
    if(preview<0)return;
    if(auditionBankRevision!=p.waveformRevision){stopPreview();return;}
    const auto afterBlock=p.inputMonitor.previewSnapshot();
    if(afterBlock.revision==previewReset)return;
    previewReset=afterBlock.revision;
    if(afterBlock.note!=preview)stopPreview();
}

// The keyboard keeps the faceplate geometry and the existing MIDI event path.
struct KeyboardLegend {
    bool reserved=false;
    std::uint8_t roles=0;
    String label;
};
KeyboardLegend keyboardLegend(int n)const{
    KeyboardLegend result;
    if(n<0||n>127)return result;
    const int authored=p.switchMapping.authored(n);
    if(authored<0){result.reserved=true;result.label=String::fromUTF8(midiNoteName(n).c_str());return result;}
    bool ambiguous=false;
    for(int layer=0;layer<4;++layer){
        const auto& bank=p.rack.part[layer].bank;
        result.reserved|=bank.switches[authored];
        const auto roles=bank.keyboardRoles[authored];
        result.roles|=roles;
        if(!roles)continue;
        const auto& custom=p.switchNames[layer][authored];
        const auto& name=bank.keyboardLabels[authored];
        if(custom.isEmpty()&&name.empty())ambiguous=true;
        else{
            const auto next=custom.isNotEmpty()?custom:String::fromUTF8(name.c_str());
            if(result.label.isEmpty())result.label=next;
            else if(result.label!=next)ambiguous=true;
        }
    }
    if((result.reserved||result.roles)&&(ambiguous||result.label.isEmpty()))result.label=String::fromUTF8(midiNoteName(n).c_str());
    return result;
}
int keyboardHover=-1;
KeyboardSwitchState keyboardState;
static Colour switchIdle(){return Colour(0xffd9ab66);}
static Colour switchActive(){return Colour(0xff78e6f4);}
static Colour switchMomentary(){return Colour(0xffb19cff);}
static Colour switchGap(){return Colour(0xff657184);}
String keyboardDetail(int n,const KeyboardLegend& info)const{
    String result=String::fromUTF8(midiNoteName(n).c_str())+" ("+String(n)+")";
    const int authored=p.switchMapping.authored(n);
    if(authored<0)return result+"  /  "+tr("Note réassignée vers ","Note reassigned to ")+String(p.switchMapping.target[n]);
    if(authored!=n)result+="  /  SFZ "+String(authored);
    if(!info.roles)return result+"  /  "+tr("Commande non assignée","Unassigned switch");
    if(info.roles&keyboardPersistent)result+="  /  KS";
    if(info.roles&(keyboardDown|keyboardUp))result+="  /  "+tr("Momentané","Momentary");
    if(info.roles&keyboardPrevious)result+="  /  "+tr("Note précédente","Previous note");
    if(!info.reserved)result+="  /  "+tr("Non réservée","Non-reserved");
    for(int i=0;i<4;++i){
        const auto& bank=p.rack.part[i].bank;
        if(!bank.keyboardRoles[authored])continue;
        const auto& name=bank.keyboardLabels[authored];
        const auto& custom=p.switchNames[i][authored];
        if(name.empty()&&custom.isEmpty())continue;
        result+="  /  "+letter(i)+": "+(custom.isNotEmpty()?custom:String::fromUTF8(name.c_str()));
    }
    return result;
}
void keyboard(Graphics& g){
    p.keyboardSwitchDisplay.read(keyboardState);
    const int base=(oct+1)*12;
    bool hasControls=false;
    for(const auto& part:p.rack.part)
        hasControls|=!part.bank.articulations.empty()||!part.bank.switchDomains.empty();
    for(int i=0;i<keyCount;++i){
        const int n=base+i;
        const auto b=keyBox(i);
        const bool valid=n<128,black=MidiMessage::isMidiNoteBlack(i);
        const int authored=p.switchMapping.authored(n);
        const auto state=valid&&authored>=0?p.inputMonitor.state(authored):InputMonitor::State::off;
        const auto legend=keyboardLegend(n);
        const bool marked=legend.reserved||legend.roles!=0;
        const bool labelC=oct!=2 && i%12==0;
        if(valid && state==InputMonitor::State::off && !marked && !labelC)continue;
        Graphics::ScopedSaveState save(g);
        if(!black){
            // Preserve the raised black keys and their shadows above the white key.
            for(int side : {-1,1}){
                const int near=i+side;
                if(near>=0 && near<keyCount && MidiMessage::isMidiNoteBlack(near))
                    g.excludeClipRegion(keyBox(near).expanded(2,3));
            }
        }
        if(labelC && !marked){
            const auto label=b.withTrimmedTop(74).withHeight(23).reduced(9,0);
            fill(g,label,Colour(0xffd5deeb));
            if(valid)text(g,label,"C"+String(n/12-1),17,back);
        }
        const bool selected=authored>=0&&keyboardState.isSelected(authored);
        const bool held=authored>=0&&keyboardState.isHeld(authored);
        Colour ink=selected?switchActive():held?switchMomentary():
            !legend.roles?switchGap():(legend.roles&keyboardPersistent)?switchIdle():switchMomentary();
        if(legend.reserved){
            // Control notes do not acquire a pedal-sustained highlight.
            g.setColour(ink.withAlpha(selected||held?.82f:state==InputMonitor::State::held?.62f:.42f));
            g.fillRoundedRectangle(b.toFloat(),4.f);
        }else if(!valid || state!=InputMonitor::State::off){
            Colour noteInk=valid?(state==InputMonitor::State::held?cyan:violet):back;
            g.setColour(noteInk.withAlpha(valid?.64f:.78f));
            g.fillRoundedRectangle(b.toFloat(),4.f);
        }
        if(marked){
            // The marker is independent of the face colour, so black keys,
            // white keys and playable conditional notes remain distinguishable.
            const auto marker=Box(b.getX()+4,b.getY()+3,b.getWidth()-8,8);
            fill(g,marker,ink);
            const auto label=Box(b.getX()+3,b.getBottom()-(black?20:26),b.getWidth()-6,black?17:22);
            g.setColour(Colour(0xff15202d));g.fillRoundedRectangle(label.toFloat(),3.f);
            String name=legend.label;
            const auto font=Font(FontOptions(black?13.f:16.f,Font::bold));
            g.setFont(font);g.setColour(ink);
            // Long names are visible in the hover readout, not squeezed into tiny keys.
            if(name.length()>(black?5:9))name=String::fromUTF8(midiNoteName(n).c_str());
            g.drawFittedText(name,label.reduced(2,0),Justification::centred,1,.85f);
        }
    }
    badge(g,managerButton(),tr("Articulations","Articulations"),tab==7,17);
    if(hasControls){
        const Box detail(575,1046,745,30);
        fill(g,detail,back);
        const auto hover=keyboardLegend(keyboardHover);
        if(keyboardHover>=base && keyboardHover<base+keyCount && (hover.reserved||hover.roles)){
            text(g,detail.reduced(5,0),keyboardDetail(keyboardHover,hover),17,white,true,true);
        }else{
            auto legendItem=[&](int x,int width,Colour c,String label){
                fill(g,{x,1055,12,12},c);
                text(g,{x+18,1046,width-18,30},label,17,white,false,true);
            };
            legendItem(580,170,switchIdle(),tr("Keyswitch","Keyswitch"));
            legendItem(750,170,switchActive(),tr("Sélection","Selected"));
            legendItem(920,230,switchMomentary(),tr("Condition / maintien","Condition / held"));
            legendItem(1150,170,switchGap(),tr("Non assignée","Unassigned"));
        }
    }
    if(oct!=2){fill(g,{1723,1134,29,34},back);text(g,{1723,1134,29,34},String(oct),21,white);}
    if(p.inputMonitor.pedalDown())
        text(g,{1324,1046,260,30},tr("PÉDALE CC64","SUSTAIN CC64"),17,violet,true);
    for(int i=0;i<2;++i){
        const int x=i?142:66;
        const float v=i?p.wheel.load():.5f+.5f*p.pitch.load();
        if(v!=(i?0.f:.5f)){
            fill(g,{x,1096,22,62},Colour(0xff233549));
            fill(g,{x,1147-int(50*v),22,10},cyan);
        }
    }
}
