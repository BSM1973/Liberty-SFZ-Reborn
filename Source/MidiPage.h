 int midiField=0;
 Pattern previousPattern;
 bool canUndo=false;
 StringArray midiOptions(int kind)const{
    switch(kind){
        case 0:return {"1/4","1/8","1/16","1/32","1/8 T","1/16 T"};
        case 1:return {tr("Montant","Up"),tr("Descendant","Down"),tr("Aller-retour","Up / down"),tr("Aléatoire","Random")};
        case 2:return {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
        case 3:return {tr("Chromatique","Chromatic"),tr("Majeure","Major"),tr("Mineure","Minor"),tr("Penta majeure","Major penta"),tr("Penta mineure","Minor penta"),tr("Dorien","Dorian"),tr("Lydien","Lydian")};
        default:return {tr("Aucun","Off"),tr("Majeur","Major"),tr("Mineur","Minor"),"Maj7","Min7","Dom7","Sus4","Power"};
    }
 }
 void midiPage(Graphics& g){
    auto& m=p.pattern;
    fill(g,{403,245,1035,761},back);
    text(g,{428,255,315,47},tr("CRÉATION MIDI","MIDI TOOLS"),24,white,true,true);
    StringArray modesMidi{"Direct",tr("Arpégiateur","Arpeggiator"),tr("Séquenceur","Sequencer")};
    for(int i=0;i<3;i++)badge(g,{733+174*i,256,164,45},modesMidi[i],m.mode==i);
    badge(g,{1264,256,148,45},tr("Tout couper","Panic"));
    int bpm=p.hostTempo.load();
    StringArray labels{tr("Horloge","Clock"),"BPM",tr("Division","Division"),tr("Pas","Length"),"Gate",tr("Humanisation","Humanise"),
       tr("Ordre arp.","Arp order"),"Octaves",tr("Tonique","Root"),tr("Gamme","Scale"),tr("Accord","Chord")};
    StringArray values{m.sync?(bpm?String("DAW"):tr("Auto","Auto")):tr("Interne","Internal"),
       m.sync&&bpm?String(bpm*.1,1):String(m.bpm),midiOptions(0)[m.division],String(m.length),String(m.gate)+"%",String(m.human)+"%",
       midiOptions(1)[m.order],String(m.octaves),midiOptions(2)[m.root],midiOptions(3)[m.scale],midiOptions(4)[m.chord]};
    for(int i=0;i<11;i++){
        int x=427+(i%6)*165,y=312+(i/6)*83;
        text(g,{x,y,155,28},labels[i],17,white);
        badge(g,{x,y+29,155,43},values[i],i==0&&m.sync);
    }
    badge(g,{1252,424,155,43},tr("Initialiser","Reset"));
    fill(g,{424,484,990,2},Colour(0xff344960));
    text(g,{428,496,498,36},tr("MOTIF   /   32 PAS","PATTERN   /   32 STEPS"),19,white,true,true);
    badge(g,{1000,495,199,42},tr("Variation","Variation"),true);
    badge(g,{1212,495,195,42},tr("Annuler","Undo"),canUndo);
    for(int i=0;i<32;i++){
        int x=426+62*(i%16),y=553+168*(i/16);
        auto step=m.steps[i];
        bool active=i<m.length&&step.active;
        bool play=m.mode&&p.playingStep.load()==i;
        Box b(x,y,54,143);
        fill(g,b,play?Colour(0xff305064):Colour(0xff101823));
        if(i%4==0)fill(g,{x,y,54,2},violet);
        text(g,{x,y+4,54,29},String(i+1),18,active?cyan:Colour(0xff7c8897),true);
        int height=roundToInt(step.velocity*.51f);
        fill(g,{x+9,y+100-height,36,height},active?(play?white:cyan.withAlpha(.64f)):Colour(0xff2a3545));
        text(g,{x,y+72,54,27},String(step.velocity),16,white,true);
        text(g,{x,y+106,54,31},(step.pitch>0?String("+"):String())+String(step.pitch),18,active?violet:white,true);
        if(i>=m.length)fill(g,b,back.withAlpha(.64f));
        if(play){g.setColour(cyan);g.drawRect(b,2);}
    }
    text(g,{425,875,990,32},m.mode==0?tr("En direct, le motif est inactif. Choisissez Arpégiateur ou Séquenceur pour le jouer.","Direct plays scales and chords. Select a rhythmic mode to play the pattern."):
        m.mode==1?tr("Arpégiateur : les notes tenues jouent une par une, dans l’ordre choisi.","Arpeggiator: held notes play one at a time in the selected order."):
        tr("Séquenceur : chaque pas actif rejoue ensemble les notes tenues, transposées du nombre indiqué.","Sequencer: each active step plays the held notes together at its pitch offset."),18,white);
    text(g,{425,908,990,32},tr("Numéro : jouer ou couper le pas. Barre : vélocité. Valeur du bas : transposition en demi-tons.","Click the number to toggle a step. Drag the bar for velocity or the lower value for semitones."),18,white);
    badge(g,{427,951,205,40},tr("Ouvrir un preset","Load preset"));
    badge(g,{643,951,210,40},tr("Enregistrer","Save preset"));
    text(g,{867,951,540,40},tr("Maj pour affiner · Double-clic pour rétablir","Shift for fine adjustment · Double-click to reset"),17,cyan);
 }
 void midiDrag(float y,bool fine){
    auto& m=p.pattern;
    float speed=fine?.15f:1.f;
    if(midiField==3||midiField>=100)speed*=.3f;
    int v=roundToInt(startValue+(origin-y)*speed);
    if(midiField==1)m.bpm=jlimit(30,300,v);
    if(midiField==3)m.length=jlimit(1,32,v);
    if(midiField==4)m.gate=jlimit(5,100,v);
    if(midiField==5)m.human=jlimit(0,100,v);
    if(midiField==7)m.octaves=jlimit(1,4,roundToInt(startValue+(origin-y)/24.f));
    if(midiField>=100)m.steps[midiField-100].pitch=jlimit(-24,24,v);
    else if(midiField>=20)m.steps[midiField-20].velocity=jlimit(1,127,v);
    p.publish();
 }
 void midiMouse(int x,int y,const MouseEvent& e){
    auto& m=p.pattern;
    auto at=[&](int a,int b,int w,int h){return Box(a,b,w,h).contains(x,y);};
    auto begin=[&](int id,int value){midiField=id;drag=-7;origin=float(y);startValue=float(value);};
    for(int i=0;i<3;i++)if(at(733+174*i,256,164,45))m.mode=i;
    if(at(1264,256,148,45)){stopPreview();p.panic=true;}
    if(at(427,951,205,40)||at(643,951,210,40)){canUndo=false;presetFile(x>640);return;}
    if(at(1252,424,155,43)||at(1000,495,199,42)){
        previousPattern=m;canUndo=true;
        if(y<480)m=Pattern{};
        else{m.vary(unsigned(Random::getSystemRandom().nextInt()));if(!m.mode)m.mode=2;}
    }
    if(canUndo&&at(1212,495,195,42)){m=previousPattern;canUndo=false;}
    bool reset=e.getNumberOfClicks()>1;
    for(int i=0;i<11;i++)if(at(427+(i%6)*165,341+(i/6)*83,155,43)){
        if(i==0)m.sync=!m.sync;
        if(i==1){m.sync=false;if(reset)m.bpm=120;begin(i,m.bpm);}
        if(i==3){if(reset)m.length=16;begin(i,m.length);}
        if(i==4){if(reset)m.gate=70;begin(i,m.gate);}
        if(i==5){if(reset)m.human=0;begin(i,m.human);}
        if(i==7){if(reset)m.octaves=1;begin(i,m.octaves);}
        if(i==2||i==6||i>=8){
            int kind=i==2?0:i==6?1:i-6;
            menu(midiOptions(kind),[this,i](int value){
                auto& a=p.pattern;
                if(i==2)a.division=value;
                if(i==6)a.order=value;
                if(i==8)a.root=value;
                if(i==9)a.scale=value;
                if(i==10)a.chord=value;
            },{427+(i%6)*165,341+(i/6)*83,155,43},i==2?m.division:i==6?m.order:i==8?m.root:i==9?m.scale:m.chord);
        }
    }
    for(int i=0;i<32;i++){
        int top=553+168*(i/16);
        if(!at(426+62*(i%16),top,54,143))continue;
        auto& step=m.steps[i];
        if(y-top<33)step.active=!step.active;
        else if(y-top<104){if(reset)step.velocity=100;begin(20+i,step.velocity);}
        else{if(reset)step.pitch=0;begin(100+i,step.pitch);}
    }
    p.publish();
 }
