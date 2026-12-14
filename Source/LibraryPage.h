// Included in Editor. Positions are in the original faceplate's coordinate space.
int libraryLayer() const { return tab==5 ? target : 0; }
int activeLibraryId() const { return p.library.indexOf(p.paths[libraryLayer()]); }
static Box libraryCategory() { return {44,387,315,44}; }

String categoryName(int index) const {
    if(index==0)return tr("Toutes les catégories","All categories");
    if(!p.french)return cats[index-1];
    static constexpr const char* labels[]={"Piano feutré","Texture granulaire","Nappe atmosphérique",
                                           "Texture hybride","Basse analogique","SFZ"};
    return String::fromUTF8(labels[index-1]);
}

void updateLibraryFolders() {
    // Use the nearest folder. For identical names and folders, include parents
    // until the displayed suffix identifies the bank.
    libraryFolders.clear();
    std::vector<File> parents;
    for(int i=0;i<p.library.size();++i){
        File folder=i<names.size()?File{}:File(p.library[i]).getParentDirectory();
        parents.push_back(folder);
        const auto leaf=folder.getFileName();
        libraryFolders.add(leaf.isEmpty()?folder.getFullPathName():leaf);
    }
    for(;;){
        std::map<std::pair<String,String>,int> counts;
        for(int i=names.size();i<p.library.size();++i)
            ++counts[{p.label(i).toLowerCase(),libraryFolders[i].toLowerCase()}];
        bool expanded=false;
        for(int i=names.size();i<p.library.size();++i){
            if(counts[{p.label(i).toLowerCase(),libraryFolders[i].toLowerCase()}]<2)continue;
            const auto up=parents[i].getParentDirectory();
            if(up==parents[i])continue;
            auto prefix=up.getFileName();
            if(prefix.isEmpty())prefix=up.getFullPathName();
            if(!prefix.endsWithChar('/') && !prefix.endsWithChar('\\'))prefix+="/";
            libraryFolders.set(i,prefix+libraryFolders[i]);
            parents[i]=up;
            expanded=true;
        }
        if(!expanded)break;
    }
}

String librarySubtitle(int id) const {
    return id<names.size() ? categoryName(id+1) : libraryFolders[id];
}

void filterList() {
    const auto query=search.getText().trim();
    const bool catalogueChanged=lastCategory<0 || lastLibraryRevision!=p.libraryRevision;
    if(catalogueChanged)updateLibraryFolders();
    if(catalogueChanged || lastQuery!=query || lastCategory!=category ||
       lastFavourites!=favourites || (favourites && lastStars!=p.favs)){
        if(lastQuery!=query || lastCategory!=category || lastFavourites!=favourites)scroll=0;
        lastLibraryRevision=p.libraryRevision;lastQuery=query;lastCategory=category;
        lastFavourites=favourites;lastStars=p.favs;
        rows.clear();
        for(int i=0;i<p.library.size();++i){
            if(favourites && !p.favs.contains(p.library[i]))continue;
            if(category && category!=jmin(i,names.size())+1)continue;
            if(query.isEmpty() || p.library[i].containsIgnoreCase(query))rows.push_back(i);
        }
    }
    const int active=activeLibraryId();
    if(catalogueChanged || lastActiveId!=active || lastLibraryLayer!=libraryLayer()){
        lastActiveId=active;lastLibraryLayer=libraryLayer();
        const auto it=std::find(rows.begin(),rows.end(),active);
        if(it!=rows.end()){
            const int position=int(it-rows.begin());
            scroll=jlimit(jmax(0,position-4),position,scroll);
        }
    }
    scroll=jlimit(0,jmax(0,int(rows.size())-5),scroll);
}

String libraryCounter() const {
    const auto it=std::find(rows.begin(),rows.end(),activeLibraryId());
    const String current=it==rows.end()?String::charToString(0x2014):String(int(it-rows.begin())+1).paddedLeft('0',2);
    return current+"  /  "+String(int(rows.size())).paddedLeft('0',2);
}

void star(int id) {
    if(id<0 || id>=p.library.size())return;
    const auto path=p.library[id];
    if(p.favs.contains(path))p.favs.removeString(path);else p.favs.add(path);
    filterList();repaint();
}

void importReferences(const StringArray& files,int layer) {
    const auto first=p.addReferences(files);
    if(first.isEmpty())return;
    category=0;favourites=false;search.setText({},false);
    filterList();
    const int index=p.library.indexOf(first);
    scroll=jlimit(0,jmax(0,int(rows.size())-5),index);
    stop(preview);p.load(first,layer);repaint();
}

void stepLibrary(int direction) {
    if(rows.empty())return;
    const int count=int(rows.size());
    const auto& cursor=p.recallPending?p.paths:p.requested;
    const int current=p.library.indexOf(cursor[libraryLayer()]);
    const auto it=std::find(rows.begin(),rows.end(),current);
    const int index=it==rows.end()?(direction<0?count-1:0):(int(it-rows.begin())+count+direction)%count;
    assignSound(p.library[rows[index]]);
    scroll=jlimit(jmax(0,index-4),index,scroll);
}

bool libraryMouse(int x,int y) {
    if(Box(315,258,45,44).contains(x,y)){
        favourites=!favourites;filterList();
    }else if(libraryCategory().contains(x,y)){
        StringArray options;
        for(int i=0;i<=cats.size();++i)options.add(categoryName(i));
        menu(options,[this](int i){category=i;filterList();repaint();},libraryCategory(),category);
    }else if(Box(43,480,317,415).contains(x,y)){
        const int row=scroll+(y-480)/83;
        if(row<int(rows.size())){
            const int id=rows[row];
            if(x>311)star(id);else assignSound(p.library[id]);
        }
    }else if(Box(43,941,317,54).contains(x,y))choose();
    else if(Box(1770,256,43,42).contains(x,y))star(activeLibraryId());
    else if(Box(1480,415,43,43).contains(x,y))stepLibrary(-1);
    else if(Box(1771,415,44,43).contains(x,y))stepLibrary(1);
    else return false;
    repaint();return true;
}

void library(Graphics& g) {
    filterList();
    const int active=activeLibraryId();
    if(favourites)badge(g,{316,259,42,42},String::charToString(0x2605),true);
    if(category || p.french)modSelect(g,libraryCategory(),categoryName(category));
    fill(g,{320,446,38,30},back);
    text(g,{320,446,38,30},String(int(rows.size())).paddedLeft('0',2),17,white);
    for(int k=0;k<5;++k){
        const int top=480+k*83;
        const int id=k+scroll<int(rows.size())?rows[k+scroll]:-1;
        Box b(43,top,317,83);
        if(id!=k || active!=0){
            fill(g,b,back);
            if(id<0)continue;
            if(id==active){
                badge(g,b.reduced(1),"",true);
                fill(g,{44,top+6,3,71},cyan);
            }else fill(g,{48,top+80,305,1},Colour(0xff304154));
            g.setOpacity(1.f);
            g.drawImage(pages[0],52,top+15,53,53,52,495+(id%5)*83,53,53);
            text(g,{118,top+12,193,34},p.label(id),22,white,true,true);
            text(g,{118,top+44,193,24},librarySubtitle(id),16,white,false,true);
            text(g,{315,top+20,34,40},String::charToString(0x2606),24,white);
        }
        if(id==k && active==0 && p.french){
            g.setOpacity(1.f);
            g.drawImage(pages[0],115,top+42,198,26,115,top+70,198,1);
            text(g,{118,top+44,193,24},librarySubtitle(id),16,white,false,true);
        }
        if(id>=0 && p.favs.contains(p.library[id]))
            text(g,{315,top+20,34,40},String::charToString(0x2605),24,cyan);
    }
    if(rows.empty())text(g,{52,490,300,46},tr("Aucun instrument","No instruments"),20,white);
    if(active<0){
        fill(g,{1481,306,330,92},back);
        text(g,{1485,316,320,58},tr("Choisir un son","Choose sound"),26,white,true,true);
        badge(g,{1770,257,42,40},String::charToString(0x2606));
    }else if(active!=0 || p.library.size()!=names.size()){
        fill(g,{1480,306,334,92},back);
        g.setOpacity(1.f);
        g.drawImage(pages[0],1484,314,73,73,52,495+(active%5)*83,53,53);
        text(g,{1572,318,232,42},p.label(active),29,white,true,true);
        text(g,{1572,358,230,30},librarySubtitle(active),17,white,false,true);
    }
    if(active==0 && p.library.size()==names.size() && p.french){
        g.setOpacity(1.f);
        g.drawImage(pages[0],1570,357,234,32,1570,390,234,1);
        text(g,{1572,358,230,30},librarySubtitle(active),17,white,false,true);
    }
    if(active!=0 || p.library.size()!=names.size() || int(rows.size())!=names.size()){
        fill(g,{1546,415,195,43},back);
        text(g,{1546,415,195,43},libraryCounter(),19,white);
    }
    if(active>=0 && p.favs.contains(p.library[active]))
        badge(g,{1770,257,42,40},String::charToString(0x2605),true);
}
