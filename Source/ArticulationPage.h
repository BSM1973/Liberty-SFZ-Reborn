// Included in Editor. Dedicated central page; the keyboard, library and
// preset bar stay visible. Page controls avoid a global scrollbar.
int managerLayer=0,managerReturnTab=0,managerFilter=0,managerSort=0,managerPage=0,managerFocus=-1;
int managerCachedLayer=-1,managerCachedFilter=-1,managerCachedSort=-1;
std::uint32_t managerCachedRevision=0;
bool managerCachedFrench=false;
std::vector<int> managerRows;
ArticulationLayerState managerState;
String managerNotice;
static constexpr int managerPageSize=8;
static Box managerButton(){return {350,1046,215,30};}
static Box managerArea(){return {403,245,1035,761};}
static Box managerRow(int row){return {425,442+row*54,988,49};}
int managerPages()const{return jmax(1,(int(managerRows.size())+managerPageSize-1)/managerPageSize);}
String managerName(const Articulation& a)const{return String::fromUTF8(articulationName(a,p.french).c_str());}
String managerConditions(const Articulation& a)const{
    String result;
    auto append=[&](String prefix,int key){
        if(key<0)return;
        if(result.isNotEmpty())result+="  /  ";
        result+=prefix+String::fromUTF8(midiNoteName(key).c_str())+" ("+String(key)+")";
    };
    append("KS ",a.select);
    append(tr("Maint. ","Hold "),a.down);
    append(tr("Rel. ","Up "),a.up);
    append(tr("Préc. ","Prev. "),a.previous);
    return result;
}
void refreshManager(){
    const auto revision=p.articulationBankRevision[managerLayer];
    const bool bankChanged=managerCachedLayer!=managerLayer||managerCachedRevision!=revision;
    if(!bankChanged&&managerCachedFilter==managerFilter&&managerCachedSort==managerSort&&managerCachedFrench==p.french)return;
    if(bankChanged){managerFocus=-1;managerNotice.clear();managerState={};}
    managerPage=0;
    managerCachedLayer=managerLayer;managerCachedRevision=revision;
    managerCachedFilter=managerFilter;managerCachedSort=managerSort;managerCachedFrench=p.french;
    const auto& entries=p.rack.part[managerLayer].bank.articulations;
    managerRows.clear();
    for(int i=0;i<int(entries.size());++i){
        if(managerFilter==1&&entries[i].select<0)continue;
        if(managerFilter==2&&entries[i].down<0&&entries[i].up<0&&entries[i].previous<0)continue;
        managerRows.push_back(i);
    }
    if(managerSort==1){
        // Precompute localized names once; comparisons are not on the audio thread.
        std::vector<String> names;names.reserve(entries.size());
        for(const auto& a:entries)names.push_back(managerName(a));
        std::stable_sort(managerRows.begin(),managerRows.end(),[&](int a,int b){return names[a].compareIgnoreCase(names[b])<0;});
    }else if(managerSort==2){
        auto firstNote=[](const Articulation& a){return a.select>=0?a.select:a.down>=0?a.down:a.up>=0?a.up:a.previous;};
        std::stable_sort(managerRows.begin(),managerRows.end(),[&](int a,int b){return firstNote(entries[a])<firstNote(entries[b]);});
    }
    if(std::find(managerRows.begin(),managerRows.end(),managerFocus)==managerRows.end())managerFocus=-1;
}
void toggleManager(){
    if(tab==7){tab=managerReturnTab;managerNotice.clear();}
    else{
        managerReturnTab=tab;managerLayer=tab==5?target:0;
        managerCachedLayer=-1;tab=7;zoom=false;refreshManager();
    }
    repaint();
}
String managerStatus(const Articulation& a)const{
    if(a.select>=0&&!managerState.selected(a))return tr("Disponible","Available");
    if(!managerState.ready(a))return tr("Condition","Condition");
    return a.select>=0?tr("Sélectionnée","Selected"):tr("Prête","Ready");
}
void managerDraw(Graphics& g){
    refreshManager();
    p.articulationDisplay.read(managerLayer,managerState);
    const auto& bank=p.rack.part[managerLayer].bank;
    fill(g,managerArea(),back);
    text(g,{425,254,750,44},tr("GESTIONNAIRE D’ARTICULATIONS","ARTICULATION MANAGER"),25,white,true,true);
    badge(g,{1220,254,193,44},tr("Retour","Back"));
    for(int i=0;i<4;++i)badge(g,{425+i*70,310,64,43},letter(i),managerLayer==i);
    text(g,{720,310,693,43},layerName(managerLayer),23,white,true,true);
    badge(g,{425,365,160,40},tr("Toutes","All"),managerFilter==0);
    badge(g,{591,365,160,40},"Keyswitches",managerFilter==1);
    badge(g,{757,365,180,40},tr("Conditions","Conditions"),managerFilter==2);
    const String sortText=managerSort==0?tr("Ordre SFZ","SFZ order"):managerSort==1?tr("Nom A–Z","Name A–Z"):tr("Note MIDI","MIDI note");
    badge(g,{1088,365,325,40},tr("Tri : ","Sort: ")+sortText,managerSort!=0);
    text(g,{435,410,292,28},tr("ARTICULATION","ARTICULATION"),16,white,true,true);
    text(g,{736,410,300,28},tr("COMMANDES MIDI","MIDI CONDITIONS"),16,white,true,true);
    text(g,{1040,410,165,28},tr("ÉTAT","STATE"),16,white,true,true);
    text(g,{1212,410,190,28},tr("ACTION","ACTION"),16,white,true,true);
    if(managerRows.empty())text(g,{425,515,988,100},bank.articulations.empty()?tr("Aucune articulation déclarée dans cette couche.","No articulations declared in this layer."):tr("Aucun résultat pour ce filtre.","No results for this filter."),24,white);
    for(int row=0;row<managerPageSize;++row){
        const int position=managerPage*managerPageSize+row;
        if(position>=int(managerRows.size()))break;
        const int index=managerRows[position];const auto& a=bank.articulations[index];
        const auto bounds=managerRow(row);
        const bool selected=managerState.selected(a),ready=managerState.ready(a);
        fill(g,bounds,index==managerFocus?Colour(0xff244357):Colour(0xff202c3b));
        const auto tone=selected&&ready?cyan:ready?violet:Colour(0xff8ba0b6);
        fill(g,{bounds.getX(),bounds.getY(),4,bounds.getHeight()},tone);
        text(g,{435,bounds.getY(),291,49},managerName(a),21,white,true,true);
        text(g,{736,bounds.getY(),300,49},managerConditions(a),17,white,false,true);
        text(g,{1040,bounds.getY(),165,49},managerStatus(a),17,tone,true,true);
        if(a.select>=0)badge(g,{1210,bounds.getY()+5,190,39},tr("Choisir","Select"),selected,19);
        else text(g,{1210,bounds.getY(),190,49},"MIDI",18,white);
    }
    badge(g,{425,884,64,42},"<",false);
    badge(g,{495,884,64,42},">",false);
    text(g,{574,884,470,42},String(managerPage+1)+" / "+String(managerPages())+"   •   "+String(int(managerRows.size()))+" / "+String(int(bank.articulations.size())),19,white,false,true);
    text(g,{1050,884,360,42},tr("Sélection par couche","Layer-specific selection"),17,cyan,false,true);
    fill(g,{425,937,988,2},Colour(0xff354357));
    if(managerNotice.isNotEmpty())text(g,{425,946,988,46},managerNotice,19,violet,true,true);
    else if(managerFocus>=0&&size_t(managerFocus)<bank.articulations.size()){
        const auto& a=bank.articulations[managerFocus];
        String detail=managerName(a)+"  /  "+managerConditions(a)+"  /  "+String(a.regions)+tr(" régions"," regions");
        if(a.defaultLatch)detail+="  /  "+tr("Par défaut","Default");
        if(a.hasConflictingLabels())detail+="  /  "+tr("Labels multiples","Multiple labels");
        text(g,{425,944,988,25},detail,18,white,false,true);
        String extra;
        for(const auto& label:a.labels){if(extra.isNotEmpty())extra+="  /  ";extra+=String::fromUTF8(label.c_str());}
        if(a.lowKey<=a.highKey)extra+="  •  "+String::fromUTF8(midiNoteName(a.lowKey).c_str())+" – "+String::fromUTF8(midiNoteName(a.highKey).c_str());
        text(g,{425,969,988,24},extra,16,white,false,true);
    }else text(g,{425,946,988,46},tr("Choisissez une commande persistante ; les conditions momentanées restent pilotées en MIDI.","Select a persistent switch; momentary conditions remain MIDI-controlled."),18,white,false,true);
}
void managerMouse(int x,int y){
    refreshManager();
    const Point<int> pt(x,y);
    if(Box(1220,254,193,44).contains(pt)){toggleManager();return;}
    for(int i=0;i<4;++i)if(Box(425+i*70,310,64,43).contains(pt)){
        managerLayer=i;refreshManager();repaint();return;
    }
    if(Box(425,365,160,40).contains(pt))managerFilter=0;
    else if(Box(591,365,160,40).contains(pt))managerFilter=1;
    else if(Box(757,365,180,40).contains(pt))managerFilter=2;
    else if(Box(1088,365,325,40).contains(pt))managerSort=(managerSort+1)%3;
    else if(Box(425,884,64,42).contains(pt))managerPage=jmax(0,managerPage-1);
    else if(Box(495,884,64,42).contains(pt))managerPage=jmin(managerPages()-1,managerPage+1);
    else for(int row=0;row<managerPageSize;++row){
        if(!managerRow(row).contains(pt))continue;
        const int position=managerPage*managerPageSize+row;
        if(position>=int(managerRows.size()))break;
        managerFocus=managerRows[position];managerNotice.clear();
        const auto& a=p.rack.part[managerLayer].bank.articulations[managerFocus];
        if(x>=1210&&a.select>=0&&!p.requestArticulation(managerLayer,managerFocus))
            managerNotice=tr("Sélection indisponible : chargement ou file pleine.","Selection unavailable: loading or queue full.");
        break;
    }
    refreshManager();repaint();
}
