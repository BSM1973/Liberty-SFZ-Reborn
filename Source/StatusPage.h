// Included in Editor. All bounds use the original faceplate coordinate system.
bool statusOpen=false;
static Box statusButton(){return {1388,47,184,43};}
static Box statusPanel(){return {1136,100,436,355};}
static Box statusClose(){return {1524,108,38,34};}

void closeStatus(){
    if(!statusOpen)return;
    statusOpen=false;
    setWantsKeyboardFocus(false);
    if(hasKeyboardFocus(false))giveAwayKeyboardFocus();
    repaint();
}
struct SearchClick final : MouseListener {
    Editor& editor;
    explicit SearchClick(Editor& e):editor(e){}
    void mouseDown(const MouseEvent&) override {editor.closeStatus();editor.closeRegionFinder();}
};
SearchClick statusSearchClick{*this};

bool statusMouseDown(int x,int y){
    if(statusButton().contains(x,y)){
        if(statusOpen)closeStatus();
        else{
            statusOpen=true;
            setWantsKeyboardFocus(true);
            if(isShowing() && getPeer()!=nullptr)grabKeyboardFocus();
            repaint();
        }
        return true;
    }
    if(!statusOpen)return false;
    if(statusClose().contains(x,y)){closeStatus();return true;}
    if(statusPanel().contains(x,y))return true;
    closeStatus();
    return false;
}
bool keyPressed(const KeyPress& key) override {
    if(statusOpen && key.getKeyCode()==KeyPress::escapeKey){
        closeStatus();return true;
    }
    return AudioProcessorEditor::keyPressed(key);
}
void focusLost(FocusChangeType cause) override {
    AudioProcessorEditor::focusLost(cause);
    closeStatus();
}

void drawStatus(Graphics& g){
    const auto state=p.ioStatus.read();
    const Colour quiet(0xff9cacc1),edge(0xff36485f),unlit(0xff4a5b70);
    const auto button=statusButton().toFloat();
    g.setColour(Colour(0xff182433));g.fillRoundedRectangle(button,7);
    g.setColour(statusOpen?cyan:edge);g.drawRoundedRectangle(button,7,1.5f);
    auto lamp=[&](int x,const char* name,int width,bool lit,Colour ink){
        if(lit){
            g.setColour(ink.withAlpha(.14f));g.fillEllipse(float(x-8),60.f,16.f,16.f);
        }
        g.setColour(lit?ink:unlit);g.fillEllipse(float(x-4),64.f,8.f,8.f);
        text(g,{x+10,52,width,32},name,17,lit?white:quiet,true,true);
    };
    lamp(1405,"MIDI",48,state.midiActive,violet);
    lamp(1477,"AUDIO",62,state.audioActive,cyan);
    g.setColour(statusOpen?cyan:quiet);g.drawEllipse(1540,60,16,16,1.5f);
    g.fillEllipse(1547,63.5f,2,2);g.drawLine(1548,67,1548,72,1.5f);
    if(!statusOpen)return;

    const auto panel=statusPanel().toFloat();
    g.setColour(Colour(0x75070b12));g.fillRoundedRectangle(panel.translated(0,5),10);
    g.setGradientFill(ColourGradient(Colour(0xff202c3c),1136,100,
                                     Colour(0xff141e2b),1572,455,false));
    g.fillRoundedRectangle(panel,10);
    g.setColour(edge);g.drawRoundedRectangle(panel,10,1.5f);
    text(g,{1157,109,348,34},"MIDI / AUDIO",21,white,true,true);
    const auto cross=statusClose().getCentre().toFloat();
    g.setColour(quiet);
    g.drawLine(cross.x-5,cross.y-5,cross.x+5,cross.y+5,1.8f);
    g.drawLine(cross.x-5,cross.y+5,cross.x+5,cross.y-5,1.8f);
    g.setColour(edge);g.drawHorizontalLine(150,1157,1551);
    auto row=[&](int y,String label,String value,Colour colour){
        text(g,{1157,y,164,26},label,17,quiet,false,true);
        g.setFont(Font(FontOptions(18.f,Font::bold)));
        g.setColour(colour);
        g.drawFittedText(value,{1323,y,227,26},Justification::centredRight,1,.9f);
    };
    const auto unknown=String::charToString(0x2014);
    row(157,tr("Moteur audio","Audio engine"),
        state.prepared?tr("Prêt","Ready"):tr("Au repos","Idle"),state.prepared?cyan:quiet);
    row(186,tr("Échantillonnage","Sample rate"),
        state.prepared && state.sampleRate>0?String(state.sampleRate,state.sampleRate==std::round(state.sampleRate)?0:1)+" Hz":unknown,white);
    row(215,tr("Dernier bloc","Last block"),
        state.blockFrames>0?String(state.blockFrames)+tr(" échantillons"," samples"):unknown,white);
    row(244,tr("Entrée MIDI","MIDI input"),
        state.midiActive?tr("Message reçu","Message received"):tr("En attente","Waiting"),state.midiActive?violet:quiet);
    row(273,tr("Sortie audio","Audio output"),!state.prepared?unknown:
        (state.audioActive?tr("Signal","Signal"):tr("Sous −60 dBFS","Below −60 dBFS")),state.audioActive?cyan:quiet);
    auto peak=[](float gain){
        return gain>0.f?String(Decibels::gainToDecibels(gain,-100.f),1):String::fromUTF8("−∞");
    };
    row(302,tr("Crêtes G / D","Peaks L / R"),
        state.prepared?peak(masterPeaks[0])+" / "+peak(masterPeaks[1])+" dBFS":unknown,white);
    g.setColour(edge);g.drawHorizontalLine(338,1157,1551);
#if REBORN_FACTORY_ONLY
    text(g,{1157,346,396,24},tr("Choisissez un son dans la bibliothèque.","Choose a sound from the library."),17,white,false,true);
#else
    text(g,{1157,346,396,24},tr("Déposez un fichier SFZ pour le charger.","Drop an SFZ file to load it."),17,white,false,true);
#endif
    text(g,{1157,371,396,25},tr("Glissez un potentiomètre. Double-clic pour réinitialiser.",
                                 "Drag a dial to adjust it. Double-click to reset."),17,white,false,true);
    text(g,{1157,415,395,26},String("Liberty Music Software  /  v")+REBORN_VERSION,16,quiet,false,true);
}
