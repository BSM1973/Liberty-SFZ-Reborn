// Coordinates follow the two cards on the Play faceplate.
static Box playEnvelopePlot() { return {418,797,472,71}; }
static Box playFilterPlot() { return {951,797,472,71}; }
static Box playFilterMenu() { return {1326,752,98,35}; }

void fillPlayCurve(Graphics& g,const Path& curve,Rectangle<float> plot,Colour ink) {
    Path area(curve);
    area.lineTo(plot.getRight(),plot.getBottom());
    area.lineTo(plot.getX(),plot.getBottom());
    area.closeSubPath();
    g.setGradientFill(ColourGradient(ink.withAlpha(.25f),0.f,plot.getY(),
                                     ink.withAlpha(.025f),0.f,plot.getBottom(),false));
    g.fillPath(area);
    g.setColour(ink);
    g.strokePath(curve,PathStrokeType(2.f));
}

void drawPlayEnvelope(Graphics& g,int regionIndex,const Region& region) {
    float parameters[Count]{};
    for(int id : {Attack,Decay,Sustain,Release})parameters[id]=val(id);
    const auto env=PlayEnvelope::from(parameters,region,region);
    // A fixed half-second at the sustain level makes duration comparisons meaningful.
    const double keyUp=env.attack+env.decay+.5;
    const double duration=keyUp+env.release;
    const auto bounds=playEnvelopePlot();
    const auto plot=bounds.reduced(7,5).toFloat();
    auto x=[&](double t){return plot.getX()+float(t/duration)*plot.getWidth();};
    auto y=[&](double gain){return plot.getBottom()-float(gain)*plot.getHeight();};
    fill(g,bounds,Colour(0xff111c2a));
    g.setColour(Colour(0xff273749));
    for(int i=1;i<6;++i)g.drawVerticalLine(roundToInt(x(duration*i/6)),plot.getY(),plot.getBottom());
    for(int i=0;i<3;++i)g.drawHorizontalLine(roundToInt(y(i*.5)),plot.getX(),plot.getRight());
    const double sustain=env.heldLevel(keyUp);
    Path curve;
    curve.startNewSubPath(x(0),y(0));
    if(env.attack>0 || env.decay>0)curve.lineTo(x(env.attack),y(1));
    curve.lineTo(x(env.attack+env.decay),y(sustain));
    curve.lineTo(x(keyUp),y(sustain));
    curve.lineTo(x(duration),y(env.releaseLevel(sustain,env.release)));
    fillPlayCurve(g,curve,plot,cyan);
    g.setColour(cyan.withAlpha(.87f));
    const auto mark=[&](double t,double level){g.fillEllipse(x(t)-2.5f,y(level)-2.5f,5.f,5.f);};
    if(env.attack>0 || env.decay>0)mark(env.attack,1);
    mark(env.attack+env.decay,sustain);
    mark(keyUp,sustain);

    g.setOpacity(1.f);
    g.drawImage(pages[0],600,752,294,35,600,790,294,1);
    String time(duration,2);
    if(p.french)time=time.replaceCharacter('.',',');
    const auto label="ADSR  /  R"+String(regionIndex+1).paddedLeft('0',2)+"  /  "+time+" s";
    text(g,{607,752,282,35},label,16,white);
}

void drawPlayFilter(Graphics& g) {
    const double hostRate=p.playSampleRate.load(std::memory_order_relaxed);
    const double rate=hostRate>0 ? hostRate : 44100.;
    const PlayFilter model(s.filter,rate,val(Cutoff),val(Resonance),val(Character));
    const double high=jmin(20000.,rate*.5),low=jmin(20.,high*.1);
    const double span=std::log(high/low);
    const auto bounds=playFilterPlot();
    const auto plot=bounds.reduced(7,5).toFloat();
    constexpr double floorDb=-72,ceilDb=42;
    const auto y=[&](double db){return plot.getBottom()-float((jlimit(floorDb,ceilDb,db)-floorDb)/(ceilDb-floorDb))*plot.getHeight();};
    fill(g,bounds,Colour(0xff171b2c));
    g.setColour(Colour(0xff303349));
    for(double hz : {50.,100.,200.,500.,1000.,2000.,5000.,10000.}){
        if(hz<high && hz>low)g.drawVerticalLine(roundToInt(plot.getX()+plot.getWidth()*std::log(hz/low)/span),plot.getY(),plot.getBottom());
    }
    for(int db : {-48,-24,24})g.drawHorizontalLine(roundToInt(y(db)),plot.getX(),plot.getRight());
    g.setColour(Colour(0xff575a71));
    g.drawHorizontalLine(roundToInt(y(0)),plot.getX(),plot.getRight());
    Path curve;
    for(int i=0;i<=bounds.getWidth();++i){
        const double t=double(i)/bounds.getWidth();
        const double hz=low*std::exp(t*span);
        const float x=plot.getX()+float(t)*plot.getWidth();
        const float h=y(20*std::log10(std::max(1.e-6,model.magnitude(hz))));
        if(i==0)curve.startNewSubPath(x,h);else curve.lineTo(x,h);
    }
    fillPlayCurve(g,curve,plot,violet);
    g.drawImage(pages[0],1064,752,253,35,1064,790,253,1);
    const String axis=String("BASE  /  ")+hzLabel(float(low))+String::fromUTF8(" – ")+hzLabel(float(high))+"  /  dB";
    text(g,{1064,752,253,35},axis,15,white);
    modSelect(g,playFilterMenu(),filters[s.filter]);
}
