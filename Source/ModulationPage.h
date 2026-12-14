// Included in Editor. All bounds use the 1866 x 1252 faceplate coordinates.
static Box modShape() { return {1301,253,119,44}; }
static Box modAdd() { return {1314,712,106,40}; }
static Box modPower(int row) { return {424,775+60*row,41,40}; }
static Box modSource(int row) { return {477,773+60*row,252,44}; }
static Box modTarget(int row) { return {776,773+60*row,251,44}; }
static Box modAmount(int row) { return {1038,774+60*row,252,42}; }
static Box modRemove(int row) { return {1376,775+60*row,41,40}; }

// Keep the full thumb inside the track at both end stops.
static constexpr float modThumbWidth=28.f;
static float modAmountScale(Box track) { return (track.getWidth()-modThumbWidth)*.005f; }
static int modAmountAt(float x,int row) {
    const auto track=modAmount(row);
    return jlimit(-100,100,roundToInt((x-track.getCentreX())/modAmountScale(track)));
}

void modSelect(Graphics& g,Box b,const String& label,bool enabled=true) {
    badge(g,b,"");
    const auto ink=enabled?white:white.withAlpha(.55f);
    text(g,b.reduced(12,0).withTrimmedRight(20),label,19,ink,false,true);
    const float x=float(b.getRight()-21), y=float(b.getCentreY());
    Path arrow;
    arrow.startNewSubPath(x-5,y-2);
    arrow.lineTo(x,y+3);
    arrow.lineTo(x+5,y-2);
    g.setColour(ink);
    g.strokePath(arrow,PathStrokeType(1.6f));
}

void drawModAmount(Graphics& g,int row) {
    const auto& route=s.route[row];
    const auto track=modAmount(row);
    const float mid=float(track.getCentreX()), y=float(track.getCentreY());
    const float x=mid+route.amount*modAmountScale(track);
    const auto ink=(route.amount<0?violet:cyan).withAlpha(route.active?1.f:.50f);
    g.setColour(Colour(0xff344357));
    g.fillRoundedRectangle(float(track.getX()),y-7,float(track.getWidth()),14,7);
    g.setColour(ink);
    g.fillRect(jmin(mid,x),y-6,std::abs(x-mid),12.f);
    g.setColour(white.withAlpha(.72f));
    g.drawLine(mid,y-8,mid,y+8,1.3f);
    g.setColour(route.active?Colours::white:Colour(0xff9aa9bb));
    g.fillRoundedRectangle(x-modThumbWidth*.5f,y-11,modThumbWidth,22.f,10.f);
    text(g,{1296,track.getY(),73,track.getHeight()},String(route.amount)+"%",18,ink);
}

void drawModulation(Graphics& g) {
    modSelect(g,modShape(),waves[s.shape]);
    const double rate=val(Rate);
    const LfoCurve curve(s.shape,val(Phase),rate,val(Depth),val(Lag));
    graph(g,{422,312,997,229},violet,[&](double t){return .5+.5*curve.at(t*1.2*rate);});

    // Keep the side-to-side shading from the clear strip below the reference rows.
    g.drawImage(pages[2],418,765,1005,237,418,996,1005,1);
    const auto add=modAdd();
    const bool full=s.routes==int(std::size(s.route));
    badge(g,add,"");
    text(g,add,full?"4 / 4":tr("+ Lien","+ Route"),18,full?white.withAlpha(.45f):white);
    for(int row=0;row<s.routes;++row) {
        const auto& route=s.route[row];
        fxPower(g,modPower(row),route.active);
        modSelect(g,modSource(row),sources[route.src],route.active);
        modSelect(g,modTarget(row),targets[route.dst],route.active);
        const auto remove=modRemove(row);
        const float y=float(remove.getCentreY()), x=float(remove.getCentreX());
        Path arrow;
        arrow.startNewSubPath(750.f,y-7);
        arrow.lineTo(757.f,y);
        arrow.lineTo(750.f,y+7);
        g.setColour(white.withAlpha(route.active?.85f:.45f));
        g.strokePath(arrow,PathStrokeType(1.6f));
        drawModAmount(g,row);
        badge(g,remove,"");
        g.setColour(white.withAlpha(.8f));
        g.drawLine(x-6,y-6,x+6,y+6,1.6f);
        g.drawLine(x-6,y+6,x+6,y-6,1.6f);
        g.setColour(Colour(0xff2e3e52));
        g.drawHorizontalLine(remove.getBottom()+9,419.f,1421.f);
    }
}

void modulationMouse(int x,int y,bool doubleClick) {
    if(modShape().contains(x,y)){
        menu(waves,[this](int n){s.shape=n;},modShape(),s.shape);
        return;
    }
    if(modAdd().contains(x,y)){
        if(s.routes<int(std::size(s.route)))s.route[s.routes++]={0,0,0,true};
        return;
    }
    for(int row=0;row<s.routes;++row) {
        auto& route=s.route[row];
        if(modPower(row).contains(x,y))route.active=!route.active;
        else if(modSource(row).contains(x,y))
            menu(sources,[this,row](int n){if(row<s.routes)s.route[row].src=n;},modSource(row),route.src);
        else if(modTarget(row).contains(x,y))
            menu(targets,[this,row](int n){if(row<s.routes)s.route[row].dst=n;},modTarget(row),route.dst);
        else if(modAmount(row).contains(x,y)){
            route.amount=doubleClick?0:modAmountAt(float(x),row);
            if(!doubleClick)drag=-10-row;
        }else if(modRemove(row).contains(x,y)){
            for(int next=row+1;next<s.routes;++next)s.route[next-1]=s.route[next];
            s.route[--s.routes]=Route{};
        }else continue;
        return;
    }
}

bool modulationWheel(int x,int y,float delta) {
    if(delta==0)return false;
    const int step=delta>0?1:-1;
    auto change=[step](int& value,int size){value=jlimit(0,size-1,value+step);};
    if(modShape().contains(x,y)){change(s.shape,waves.size());return true;}
    for(int row=0;row<s.routes;++row) {
        auto& route=s.route[row];
        if(modSource(row).contains(x,y))change(route.src,sources.size());
        else if(modTarget(row).contains(x,y))change(route.dst,targets.size());
        else if(modAmount(row).contains(x,y))route.amount=jlimit(-100,100,route.amount+step);
        else continue;
        return true;
    }
    return false;
}
