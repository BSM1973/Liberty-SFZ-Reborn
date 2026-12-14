// Included in Editor. The footer and controls use the original faceplate coordinates.
static bool isMacro(int id){return id>=Character && id<=Texture;}
static Box macroBankButton(int index){return {1738+index*40,968,36,31};}
static Box macroCell(const Dial& d){return {d.x-82,d.y-72,164,197};}

void drawMacro(Graphics& g,const Dial& d){
    const int value=roundToInt(val(d.id));
    const bool changed=value!=roundToInt(specs[d.id].def);
    if(!changed && !p.french)return;
    // Sample a blank row within this cell so the panel shading survives the redraw.
    auto clearStrip=[&](Box b,int fromY){
        g.setOpacity(1.f);
        g.drawImage(pages[0],b.getX(),b.getY(),b.getWidth(),b.getHeight(),
                    b.getX(),fromY,b.getWidth(),1);
    };
    if(changed){
        const Colour ink=d.id==Character?cyan:d.id==Space?Colour(0xff82aaff):violet;
        const float x=float(d.x),y=float(d.y);
        clearStrip({d.x-52,d.y-52,104,104},d.y+52);
        const float sweep=2.3561945f;
        const float angle=-sweep+2.f*sweep*value*.01f;
        const PathStrokeType stroke(3.5f,PathStrokeType::curved,PathStrokeType::rounded);
        Path track,arc;
        track.addCentredArc(x,y,47.5f,47.5f,0,-sweep,sweep,true);
        g.setColour(Colour(0xff344459));g.strokePath(track,stroke);
        if(value>0){
            arc.addCentredArc(x,y,47.5f,47.5f,0,-sweep,angle,true);
            g.setColour(ink);g.strokePath(arc,stroke);
        }
        g.setColour(Colour(0xff1b2533));g.fillEllipse(x-36,y-36,72,72);
        g.setColour(Colour(0xff40536b));g.drawEllipse(x-36,y-36,72,72,1.8f);
        Path needle;
        const float dx=std::sin(angle),dy=-std::cos(angle);
        needle.startNewSubPath(x+dx*14,y+dy*14);
        needle.lineTo(x+dx*30,y+dy*30);
        g.setColour(ink);g.strokePath(needle,stroke);
        const Box readout(d.x-58,d.y+88,116,26);
        clearStrip(readout,d.y+116);
        text(g,readout,String(value)+"%",17,ink);
    }
    if(p.french){
        const Box label(d.x-77,d.y+59,154,27);
        clearStrip(label,d.y+55);
        text(g,label,parameterLabel(d.id),20,white,true);
    }
}

void drawMacroBank(Graphics& g){
    // Clear the original single A indicator and retain the reference status light.
    g.setOpacity(1.f);
    g.drawImage(pages[0],1734,965,82,36,1734,1001,82,1);
    if(p.french){
        g.drawImage(pages[0],1500,968,214,31,1500,1001,214,1);
        text(g,{1503,968,209,31},"MACROS GLOBALES",16,white,true,true);
    }
    for(int i=0;i<2;++i)
        badge(g,macroBankButton(i),i==0?"A":"B",p.macroBanks.active==i);
}
