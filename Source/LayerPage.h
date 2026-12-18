// Included in Editor. Coordinates use the original 1866 x 1252 artwork.
 int target=0,editRow=0,editCol=0;
 String tr(const char* fr,const char* en)const{return String::fromUTF8(p.french?fr:en);}
 String letter(int i)const{return String::charToString(65+i);}
 String noteName(int n)const{return MidiMessage::getMidiNoteName(n,true,true,3);}
 String layerName(int i)const{
    const auto& path=p.paths[i];
    if(path.isEmpty())return tr("Choisir un son","Choose sound");
    return p.label(p.library.indexOf(path));
 }
 void assignSound(String path){
    stopPreview();
    p.load(path,tab==5?target:0);
 }
 void openPresetFile(const File& file){
    if(p.loadPreset(file)){
        ScopedLock guard(p.ui);
        stopPreview();
    }
 }
 void presetFile(bool save){
    if(p.status=="LOADING")return;
    const auto initial=p.currentPresetFile==File{}?File::getSpecialLocation(File::userDocumentsDirectory)
        :(save?p.currentPresetFile:p.currentPresetFile.getParentDirectory());
    chooser=std::make_unique<FileChooser>(save?tr("Enregistrer sous","Save preset as"):tr("Ouvrir un preset","Open preset"),initial,"*.reborn");
    int flags=save?(FileBrowserComponent::saveMode|FileBrowserComponent::warnAboutOverwriting)
                  :(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles);
    chooser->launchAsync(flags,[safe=Component::SafePointer<Editor>(this),save](const FileChooser& fc){
        if(!safe||fc.getResult()==File{})return;
        auto& proc=safe->p;
        auto file=fc.getResult();
        if(save){
            if(!file.hasFileExtension("reborn")){
                file=file.withFileExtension("reborn");
                if(file.exists()){
                    ScopedLock guard(proc.ui);
                    proc.status=safe->tr("Fichier existant, choisir un autre nom","File already exists");
                    return;
                }
            }
            proc.savePreset(file);
        }else safe->openPresetFile(file);
    });
 }
 void saveCurrentPreset(){
    if(p.status=="LOADING")return;
    if(p.currentPresetFile==File{}){presetFile(true);return;}
    const auto file=p.currentPresetFile;
    MessageManager::callAsync([safe=Component::SafePointer<Editor>(this),file]{
        if(!safe)return;
        {
            ScopedLock guard(safe->p.ui);
            if(safe->p.currentPresetFile!=file || safe->p.status=="LOADING")return;
        }
        safe->p.savePreset(file);
    });
 }
 static constexpr int cols[5]={752,841,934,1045,1151};
 static constexpr int widths[5]={80,80,103,97,111};
 float field(const Layer& ch,int k){
    return k==0?float(ch.lo):k==1?float(ch.hi):k==2?ch.db:k==3?ch.pan:ch.cents;
 }
 void edit(float value){
    auto& ch=p.mix.layer[editRow];
    int n=roundToInt(value);
    switch(editCol){
        case 0: ch.lo=jlimit(0,ch.hi,n);break;
        case 1: ch.hi=jlimit(ch.lo,127,n);break;
        case 2: ch.db=jlimit(-60.f,12.f,std::round(value*10)*.1f);break;
        case 3: ch.pan=float(jlimit(-100,100,n));break;
        case 4: ch.cents=float(jlimit(-2400,2400,n));break;
    }
    p.publish();
 }
 void pad(float x,float y){
    p.xy[0]->setValueNotifyingHost(jlimit(0.f,1.f,(x-461)/430));
    p.xy[1]->setValueNotifyingHost(jlimit(0.f,1.f,(y-687)/256));
 }
 void layersPage(Graphics& g){
    fill(g,{403,245,1035,761},back);
    text(g,{428,255,515,46},tr("COUCHES  /  MIXEUR","LAYERS  /  MIXER"),25,white,true,true);
    badge(g,{1010,255,176,44},tr("Ouvrir","Load preset"));
    badge(g,{1199,255,214,44},tr("Enregistrer","Save preset"));
    text(g,{490,314,250,30},tr("INSTRUMENT","INSTRUMENT"),16,white,false,true);
    StringArray titles{tr("BAS","LOW"),tr("HAUT","HIGH"),"dB","PAN",tr("CENTS","CENTS")};
    for(int k=0;k<5;k++)text(g,{cols[k],314,widths[k],30},titles[k],16,white);
    for(int i=0;i<4;i++){
        auto& ch=p.mix.layer[i];int y=349+64*i;
        badge(g,{425,y,48,48},letter(i),i==target);
        badge(g,{483,y,259,48},layerName(i),i==target);
        StringArray values{noteName(ch.lo),noteName(ch.hi),String(ch.db,1),String(int(ch.pan)),String(int(ch.cents))};
        for(int k=0;k<5;k++)badge(g,{cols[k],y,widths[k],48},values[k],drag==-6&&editRow==i&&editCol==k);
        badge(g,{1272,y,42,48},"M",ch.mute);badge(g,{1321,y,42,48},"S",ch.solo);
        if(i>0)badge(g,{1371,y,42,48},String::charToString(215));
    }
    fill(g,{426,611,990,2},Colour(0xff304157));
    badge(g,{427,627,231,41},p.mix.morph?tr("Morphing XY activé","XY morph on"):tr("Activer le morphing","Enable XY morph"),p.mix.morph);
    badge(g,{671,627,124,41},tr("Centrer","Center"));
    auto mix=p.mix;mix.x=p.xy[0]->getValue();mix.y=p.xy[1]->getValue();
    Box area(461,687,430,256);
    fill(g,area,Colour(0xff101929));
    for(int k=0;k<9;k++){
        fill(g,{461+k*430/8,687,1,256},Colour(0xff2a3d55));
        fill(g,{461,687+k*32,430,1},Colour(0xff2a3d55));
    }
    int x=461+roundToInt(mix.x*430),y=687+roundToInt(mix.y*256);
    fill(g,{x,687,1,256},cyan);fill(g,{461,y,430,1},violet);
    for(int i=0;i<4;i++){
        Colour c=i%2?violet:cyan;
        text(g,{i%2?850:463,i<2?690:910,38,31},letter(i),22,c,true);
        int row=692+i*51;
        text(g,{938,row,45,33},letter(i),21,c,true);
        text(g,{990,row,285,33},layerName(i),19,white,false,true);
        float weight=p.paths[i].isEmpty()?0.f:mix.weight(i);
        fill(g,{948,row+35,444,4},Colour(0xff354357));
        fill(g,{948,row+35,roundToInt(weight*444),4},c);
        text(g,{1301,row,94,33},String(roundToInt(weight*100))+" %",18,c);
    }
    g.setColour(cyan.withAlpha(.2f));g.fillEllipse(x-20.f,y-20.f,40,40);
    g.setColour(cyan);g.fillEllipse(x-9.f,y-9.f,18,18);
    text(g,{937,627,461,41},tr("POIDS XY AVANT MIXAGE","XY WEIGHTS BEFORE MIX"),17,white,true,true);
    badge(g,{947,911,211,41},tr("Plages complètes","Full ranges"));
    badge(g,{1172,911,228,41},tr("Réinitialiser","Reset mixer"));
    text(g,{422,963,1000,34},tr("Choisissez A à D puis un son. Glissez les valeurs verticalement. Maj pour affiner.","Choose A to D, then a sound. Drag values vertically. Hold Shift for fine adjustment."),18,white);
 }
 void layersMouse(int x,int y,const MouseEvent& e){
    auto at=[&](int a,int b,int w,int h){return Box(a,b,w,h).contains(x,y);};
    if(at(1010,255,176,44)||at(1199,255,214,44)){presetFile(x>=1199);return;}
    for(int i=0;i<4;i++){
        int top=349+i*64;
        if(!at(425,top,990,48))continue;
        auto& ch=p.mix.layer[i];
        if(x<480)target=i;
        else if(x<750){
            target=i;
            std::vector<int> visible;
            for(int j=0;j<p.library.size();++j)visible.push_back(j);
            collapseDemoCopies(visible,p.paths[i]);
            StringArray paths,list;
            for(const auto j:visible){
                paths.add(p.library[j]);
                list.add(j<names.size()?p.label(j):p.label(j)+"  /  "+librarySubtitle(j));
            }
            menu(list,[this,i,paths](int j){
                if(p.library.contains(paths[j])){stopPreview();p.load(paths[j],i);}
            },{483,top,259,48},paths.indexOf(p.paths[i]));
        }else if(at(1272,top,42,48))ch.mute=!ch.mute;
        else if(at(1321,top,42,48))ch.solo=!ch.solo;
        else if(i&&at(1371,top,42,48)){ch=Layer{};p.load({},i);}
        else for(int k=0;k<5;k++)if(at(cols[k],top,widths[k],48)){
            editRow=i;editCol=k;
            if(e.getNumberOfClicks()>1)edit(field(Layer{},k));
            else{origin=float(y);startValue=field(ch,k);drag=-6;}
        }
        p.publish();return;
    }
    if(at(427,627,231,41))p.mix.morph=!p.mix.morph;
    if(at(947,911,211,41))for(auto& ch:p.mix.layer){ch.lo=0;ch.hi=127;}
    if(at(671,627,124,41)||at(1172,911,228,41)){
        if(x>1000)p.mix=Mix{};
        for(auto* a:p.xy){a->beginChangeGesture();a->setValueNotifyingHost(.5f);a->endChangeGesture();}
    }
    if(at(450,678,454,275)){
        drag=-5;p.mix.morph=true;
        for(auto* a:p.xy)a->beginChangeGesture();
        pad(float(x),float(y));
    }
    p.publish();
 }
