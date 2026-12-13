// Included in Editor. Coordinates use the 1866 x 1252 reference faceplate.
struct FxControls { int first, count; };
static constexpr std::array<FxControls, FxCount + 1> fxControls{{
    {Drive,3}, {Time,3}, {Size,3}, {EqGain0,8}, {CompThreshold,6},
    {ChorusRate,4}, {PhaserRate,4}, {FlangerRate,4}, {ShimmerPitch,3},
    {CrusherBits,3}, {LimiterThreshold,2}
}};
static constexpr int cardsPerPage = 3;
static constexpr int fxPages = (FxCount + cardsPerPage - 1) / cardsPerPage;
static Box cardBox(int row) { return {420,310 + 189 * row,1002,172}; }
static Box cardPower(int row) { return {435,cardBox(row).getY()+66,42,40}; }
static Box cardName(int row) { return {486,cardBox(row).getY()+45,222,96}; }
static Box cardMove(int row,int direction) { return {direction<0?1323:1368,cardBox(row).getY()+67,38,38}; }
static Box pageMove(int direction) { return {direction<0?1199:1377,898,42,40}; }
static Box outputButton() { return {1008,898,167,40}; }
static Box chainButton() { return {421,256,186,41}; }
static Box detailPower() { return {1356,311,52,43}; }
static Box spectrumBox() { return {481,420,858,175}; }

static String hzLabel(double f) {
    return f >= 1000 ? String(f / 1000, std::fmod(f,1000.)==0?0:2)+" kHz"
                     : String(roundToInt(f))+" Hz";
}
void layoutFx() {
    if (fxSelected < 0) {
        for (int row = 0; row < cardsPerPage; ++row) {
            const int slot = fxPage * cardsPerPage + row;
            if (slot >= FxCount) break;
            const auto group = fxControls[s.order[slot]];
            for (int col = 0; col < 3; ++col)
                knobs.push_back({group.first + col, 797 + 187 * col, 374 + 189 * row});
        }
        return;
    }
    const auto group = fxControls[fxSelected];
    const int columns = group.count <= 4 ? group.count : (group.count+1)/2;
    for (int i = 0; i < group.count; ++i) {
        const int col = i % columns;
        const int x = 444 + (2*col+1)*950/(2*columns);
        const int y = group.count <= 4 ? 783 : 698 + 153 * (i/columns);
        knobs.push_back({group.first+i,x,y});
    }
}
void fxChevron(Graphics& g,Box b,int direction,bool enabled) {
    badge(g,b,"");
    const float x = float(b.getCentreX()), y = float(b.getCentreY());
    Path path;
    path.startNewSubPath(x-direction*3,y-7);
    path.lineTo(x+direction*4,y);
    path.lineTo(x-direction*3,y+7);
    g.setColour(enabled?white:white.withAlpha(.28f));
    g.strokePath(path,PathStrokeType(1.7f));
}
void fxPower(Graphics& g,Box b,bool on) {
    badge(g,b,"",on);
    const float x = float(b.getCentreX()), y = float(b.getCentreY());
    Path path;
    path.addCentredArc(x,y+1,8.5f,8.5f,0,.49f,6.2831853f-.49f,true);
    path.startNewSubPath(x,y-11);
    path.lineTo(x,y);
    g.setColour(on?cyan:white.withAlpha(.72f));
    g.strokePath(path,PathStrokeType(1.6f));
}
void drawChain(Graphics& g) {
    const int active = int(std::count(std::begin(s.fx), std::end(s.fx), true));
    g.drawImage(pages[4],420,257,27,34,420,257,27,34);
    text(g,{455,254,640,43},tr("CHAÎNE D’EFFETS","EFFECTS SIGNAL CHAIN"),20,white,true,true);
    text(g,{1222,254,196,43},String(active)+" / "+String(int(FxCount))+tr(" ACTIFS"," ACTIVE"),17,white);
    for (int row = 0; row < cardsPerPage; ++row) {
        const int slot = fxPage*cardsPerPage+row;
        if (slot >= FxCount) break;
        const int id = s.order[slot];
        const auto b = cardBox(row);
        // Use the supplied card and its clear top strip as the skin under the live controls.
        g.drawImage(pages[4],b.getX()-1,b.getY()-1,b.getWidth()+2,b.getHeight()+2,
                    b.getX()-1,b.getY()-1,b.getWidth()+2,b.getHeight()+2);
        const auto inside = b.reduced(6);
        g.drawImage(pages[4],inside.getX(),inside.getY(),inside.getWidth(),inside.getHeight(),
                    inside.getX(),inside.getY()+3,inside.getWidth(),18);
        fxPower(g,cardPower(row),s.fx[id]);
        text(g,{490,b.getY()+51,205,36},"INSERT  "+String(slot+1).paddedLeft('0',2),17,white,false,true);
        text(g,{490,b.getY()+77,221,43},id==FxDelay?tr("Délai","Delay"):effects[id],27,white,true,true);
        fxChevron(g,cardMove(row,-1),-1,slot>0);
        fxChevron(g,cardMove(row,+1),+1,slot+1<FxCount);
    }
    text(g,{423,889,577,56},tr("Cliquez sur le nom d’un effet pour l’éditer.","Click an effect name to edit all its controls."),18,white,false,true);
    badge(g,outputButton(),tr("Sortie master","Master out"));
    fxChevron(g,pageMove(-1),-1,fxPage>0);
    text(g,{1244,897,127,42},String(fxPage*cardsPerPage+1)+String::charToString(0x2013)+String(jmin(int(FxCount),(fxPage+1)*cardsPerPage))+" / "+String(int(FxCount)),18,white);
    fxChevron(g,pageMove(+1),+1,fxPage+1<fxPages);
}
int bandX(int band) const {
    const auto b = spectrumBox();
    return b.getX()+roundToInt(b.getWidth()*spectrum.fraction(std::min(fx::bandHz[band],spectrum.rate*.45)));
}
static float eqGainAt(float y) {
    const auto b = spectrumBox();
    return jlimit(-12.f,12.f,12.f-24.f*(y-b.getY())/b.getHeight());
}
void drawSpectrum(Graphics& g,bool showEq) {
    const auto b = spectrumBox();
    fill(g,b,Colour(0xff101b2c));
    for (int i = 0; i <= 3; ++i) {
        const int y = b.getY()+i*b.getHeight()/3;
        g.setColour(Colour(0xff32435a));
        g.drawHorizontalLine(y,float(b.getX()),float(b.getRight()));
        text(g,{419,y-13,55,26},String(-24*i),15,cyan);
    }
    for (double hz : {30.,100.,1000.,10000.,20000.}) {
        if (hz > spectrum.upperHz()) continue;
        const int x = b.getX()+roundToInt(b.getWidth()*spectrum.fraction(hz));
        g.setColour(Colour(0xff2a3a50));
        g.drawVerticalLine(x,float(b.getY()),float(b.getBottom()));
        text(g,{x-43,b.getBottom()+8,86,24},hzLabel(hz),15,white);
    }
    Path signal;
    for (int i = 0; i < SpectrumView::bands; ++i) {
        const float x = b.getX() + (i+.5f)*b.getWidth()/SpectrumView::bands;
        const float y = b.getY() - spectrum.levels[i]*b.getHeight()/72.f;
        if (i == 0) signal.startNewSubPath(x,y); else signal.lineTo(x,y);
    }
    g.setColour(cyan);
    g.strokePath(signal,PathStrokeType(2.f));
    if (!showEq) return;

    std::array<fx::Bell,8> bells;
    for (size_t i = 0; i < bells.size(); ++i)
        bells[i] = fx::Bell::at(fx::bandHz[i],val(EqGain0+int(i)),spectrum.rate);
    Path curve;
    for (int i = 0; i <= 256; ++i) {
        const double t = i/256.;
        const auto z = std::polar(1.,-fx::twoPi*spectrum.frequency(t)/spectrum.rate);
        double response = 1;
        for (const auto& bell : bells) response *= bell.magnitude(z);
        const double db = jlimit(-12.,12.,20*std::log10(std::max(.0001,response)));
        const float x = float(b.getX()+t*b.getWidth());
        const float y = float(b.getY()+(12-db)*b.getHeight()/24);
        if (i == 0) curve.startNewSubPath(x,y); else curve.lineTo(x,y);
    }
    g.setColour(violet);
    g.strokePath(curve,PathStrokeType(2.4f));
    for (int i = 0; i < 8; ++i) {
        const float y = b.getY()+(12-val(EqGain0+i))*b.getHeight()/24;
        g.fillEllipse(float(bandX(i))-5,y-5,10,10);
    }
    for (int i = 0; i <= 2; ++i)
        text(g,{b.getRight()+7,b.getY()+i*b.getHeight()/2-12,65,24},
             i==0?"+12 dB":i==1?"0 dB":"-12 dB",14,violet);
}
void drawFx(Graphics& g) {
    // Replace the whole content area so original controls cannot show through detail pages.
    g.setGradientFill(ColourGradient(Colour(0xff19212d),402.f,244.f,Colour(0xff131924),1440.f,1008.f,false));
    g.fillRoundedRectangle(402.f,244.f,1038.f,764.f,10.f);
    if (fxSelected < 0) { drawChain(g); return; }
    const bool output = fxSelected == FxCount;
    const bool eq = fxSelected == FxEq;
    badge(g,chainButton(),tr("‹  Chaîne d’effets","‹  Signal chain"));
    text(g,{428,307,889,47},output?tr("Limiteur master","Master limiter"):effects[fxSelected],33,white,true,true);
    fxPower(g,detailPower(),output?val(LimiterOn)>=.5f:s.fx[fxSelected]);
    text(g,{433,361,537,42},tr("SPECTRE DE SORTIE  ·  dBFS","OUTPUT SPECTRUM  ·  dBFS"),18,cyan,true,true);
    if (eq) text(g,{1004,361,396,42},tr("COURBE DE L’EQ  ·  dB","EQ RESPONSE  ·  dB"),17,violet,true);
    drawSpectrum(g,eq);
    if (eq) text(g,{440,946,960,38},tr("Glissez un point pour régler le gain de sa bande.","Drag a point to change that band’s gain."),17,white,false,true);
}
void fxMouse(int x,int y,bool doubleClick) {
    if (fxSelected < 0) {
        for (int direction : {-1,1}) {
            if (pageMove(direction).contains(x,y)) {
                fxPage = jlimit(0,fxPages-1,fxPage+direction);
                return;
            }
        }
        if (outputButton().contains(x,y)) { fxSelected = FxCount; return; }
        for (int row = 0; row < cardsPerPage; ++row) {
            const int slot = fxPage*cardsPerPage+row;
            if (slot >= FxCount) break;
            const int id = s.order[slot];
            if (cardPower(row).contains(x,y)) { s.fx[id] = !s.fx[id]; return; }
            if (cardName(row).contains(x,y)) { fxSelected = id; return; }
            for (int d : {-1,1}) {
                const int next = slot+d;
                if (cardMove(row,d).contains(x,y) && isPositiveAndBelow(next,int(FxCount))) {
                    std::swap(s.order[slot],s.order[next]);
                    fxPage = next/cardsPerPage;
                    return;
                }
            }
        }
        return;
    }
    if (chainButton().contains(x,y)) { fxSelected = -1; return; }
    if (detailPower().contains(x,y)) {
        if (fxSelected == FxCount) {
            p.params[LimiterOn]->beginChangeGesture();
            set(LimiterOn,val(LimiterOn)>=.5f?0.f:1.f);
            p.params[LimiterOn]->endChangeGesture();
        } else s.fx[fxSelected] = !s.fx[fxSelected];
        return;
    }
    if (fxSelected != FxEq || !spectrumBox().expanded(6).contains(x,y)) return;
    int nearest = 0;
    for (int i = 1; i < 8; ++i)
        if (std::abs(x-bandX(i)) < std::abs(x-bandX(nearest))) nearest = i;
    drag = EqGain0+nearest;
    draggingEq = true;
    p.params[drag]->beginChangeGesture();
    set(drag,doubleClick ? specs[drag].def : eqGainAt(float(y)));
}
