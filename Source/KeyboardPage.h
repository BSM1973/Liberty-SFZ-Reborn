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

void keyboard(Graphics& g){
    const int base=(oct+1)*12;
    for(int i=0;i<keyCount;++i){
        const int n=base+i;
        const auto b=keyBox(i);
        const bool valid=n<128,black=MidiMessage::isMidiNoteBlack(i);
        const auto state=valid?p.inputMonitor.state(n):InputMonitor::State::off;
        const bool articulation=valid&&p.engine.bank.switches[n];
        const bool labelC=oct!=2 && i%12==0;
        if(valid && state==InputMonitor::State::off && !articulation && !labelC)continue;
        Graphics::ScopedSaveState save(g);
        if(!black){
            // Preserve the raised black keys and their shadows above the white key.
            for(int side : {-1,1}){
                const int near=i+side;
                if(near>=0 && near<keyCount && MidiMessage::isMidiNoteBlack(near))
                    g.excludeClipRegion(keyBox(near).expanded(2,3));
            }
        }
        if(labelC){
            const auto label=b.withTrimmedTop(74).withHeight(23).reduced(9,0);
            fill(g,label,Colour(0xffd5deeb));
            if(valid)text(g,label,"C"+String(n/12-1),17,back);
        }
        if(!valid || state!=InputMonitor::State::off){
            Colour ink=valid?(state==InputMonitor::State::held?cyan:violet):back;
            g.setColour(ink.withAlpha(valid?.64f:.78f));
            g.fillRoundedRectangle(b.toFloat(),4.f);
        }
        if(articulation)fill(g,{b.getX()+4,b.getY()+3,b.getWidth()-8,9},p.currentSwitch.load()==n?cyan:violet);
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
