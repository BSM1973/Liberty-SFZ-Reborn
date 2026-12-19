// Included in Editor. Positions are in the original faceplate's coordinate space.
int libraryLayer() const { return tab==7 ? managerLayer : tab==5 ? target : 0; }
int activeLibraryId() const { return p.library.indexOf(p.paths[libraryLayer()]); }
static Box libraryCategory() { return {44,387,315,44}; }

int categoryCount() const {
#if REBORN_FACTORY_ONLY
    return cats.size()+packNames.size();
#else
    return cats.size();
#endif
}

int soundCategory(int id) const {
#if REBORN_FACTORY_ONLY
    const auto& ref=p.library[id];
    if(ref.startsWith("pack:")){
        const int group=packNames.getAllKeys().indexOf(ref.upToFirstOccurrenceOf("/",false,false));
        if(group>=0)return cats.size()+1+group;
    }
#endif
    return jmin(id,names.size())+1;
}

String categoryName(int index,bool french) const {
    if(index==0)return french?String::fromUTF8("Toutes les catégories"):String("All categories");
#if REBORN_FACTORY_ONLY
    if(index>cats.size())return packNames.getAllValues()[index-cats.size()-1];
    if(index==cats.size())return french?String::fromUTF8("Banques SFZ intégrées"):String("Factory SFZ banks");
#endif
    if(!french)return cats[index-1];
    static constexpr const char* labels[]={"Piano feutré","Texture granulaire","Nappe atmosphérique",
                                           "Texture hybride","Basse analogique","SFZ"};
    return String::fromUTF8(labels[index-1]);
}

String categoryName(int index) const { return categoryName(index,p.french); }

static String foldLibraryText(const String& text) {
    MemoryOutputStream result(text.getNumBytesAsUTF8()+1);
    for(auto cursor=text.getCharPointer();!cursor.isEmpty();){
        auto ch=cursor.getAndAdvance();
        if(ch>=0x0300 && ch<=0x036f)continue; // Combining marks in decomposed filenames.
        // Fold accented Latin-1 capitals explicitly, including in the C locale.
        if(ch>=0x00c0 && ch<=0x00de && ch!=0x00d7)ch+=0x20;
        switch(ch){
            case U'à': case U'á': case U'â': case U'ã': case U'ä': case U'å': ch='a';break;
            case U'ç': ch='c';break;
            case U'è': case U'é': case U'ê': case U'ë': ch='e';break;
            case U'ì': case U'í': case U'î': case U'ï': ch='i';break;
            case U'ñ': ch='n';break;
            case U'ò': case U'ó': case U'ô': case U'õ': case U'ö': ch='o';break;
            case U'ù': case U'ú': case U'û': case U'ü': ch='u';break;
            case U'ý': case U'ÿ': case U'Ÿ': ch='y';break;
            case U'æ': result.write("ae",2);continue;
            case U'œ': case U'Œ': result.write("oe",2);continue;
            case '\\': ch='/';break;
            default:
                ch=CharacterFunctions::isWhitespace(ch) || ch==0xa0 || ch==0x202f
                    ? ' ' : CharacterFunctions::toLowerCase(ch);
        }
        result.appendUTF8Char(ch);
    }
    return result.toUTF8();
}

void updateLibraryFolders() {
    libraryFolders.clear();
#if REBORN_FACTORY_ONLY
    packNames.clear();
    for(const auto& id:p.library){
        if(ExpansionContent::isBankId(id)){
            const auto group=id.upToFirstOccurrenceOf("/",false,false);
            const auto name=ExpansionContent::libraryName(id);
            packNames.set(group,name);
            const auto entry=id.substring(group.length()+1);
            const int slash=entry.lastIndexOfChar('/');
            libraryFolders.add(slash<0 ? name : name+" / "+entry.substring(0,slash));
        }else{
            const auto relative=id.fromFirstOccurrenceOf(":",false,false);
            const int slash=relative.lastIndexOfChar('/');
            libraryFolders.add(slash<0 ? String{} : relative.substring(0,slash));
        }
    }
#else
    // Use the nearest folder. For identical names and folders, include parents
    // until the displayed suffix identifies the bank.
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
#endif
}

String librarySubtitle(int id) const {
    if(id<names.size())return categoryName(id+1);
#if REBORN_FACTORY_ONLY
    if(libraryFolders[id].isEmpty())return tr("Banque intégrée","Factory bank");
#endif
    return libraryFolders[id];
}

void rebuildLibraryIndex() {
    updateLibraryFolders();
    librarySearchIndex.clear();
    librarySearchIndex.ensureStorageAllocated(p.library.size());
    for(int id=0;id<p.library.size();++id){
        const int cat=soundCategory(id);
        librarySearchIndex.add(foldLibraryText(p.library[id]+" "+categoryName(cat,true)+" "+categoryName(cat,false)));
    }
}

#if REBORN_FACTORY_ONLY
String selectedPackKey() const {
    const int group=category-cats.size()-1;
    return isPositiveAndBelow(group,packNames.size())?packNames.getAllKeys()[group]:String{};
}
#endif

// Deduplicate the built-in Glass Studio examples without altering any saved reference.
void collapseDemoCopies(std::vector<int>& visible,const String& active) const {
#if REBORN_FACTORY_ONLY && defined(REBORN_STOCK_FACTORY)
    if(!ExpansionContent::installed()->hasStockGlassStudio())return;
    for(const auto* entry:{"GlassKeys.sfz","Alternance.sfz"}){
        const auto built=p.library.indexOf(String("factory:")+entry);
        const auto pack=p.library.indexOf(String("pack:glass-studio/")+entry);
        if(built<0 || pack<0)continue;
        const auto a=std::find(visible.begin(),visible.end(),built);
        const auto b=std::find(visible.begin(),visible.end(),pack);
        if(a!=visible.end() && b!=visible.end())visible.erase(active==p.library[pack]?a:b);
    }
#else
    ignoreUnused(visible,active);
#endif
}

void filterList() {
    const auto query=search.getText().trim();
    const bool catalogueChanged=lastCategory<0 || lastLibraryRevision!=p.libraryRevision;
    if(catalogueChanged){
       #if REBORN_FACTORY_ONLY
        const auto pack=selectedPackKey();
       #endif
        rebuildLibraryIndex();
       #if REBORN_FACTORY_ONLY
        if(pack.isNotEmpty()){
            const int index=packNames.getAllKeys().indexOf(pack);
            category=index<0?0:cats.size()+index+1;
        }
       #endif
    }
    if(catalogueChanged || lastActiveId!=activeLibraryId() || lastLibraryLayer!=libraryLayer() || lastQuery!=query || lastCategory!=category ||
       lastFavourites!=favourites || (favourites && lastStars!=p.favs)){
        if(lastQuery!=query || lastCategory!=category || lastFavourites!=favourites)scroll=0;
        lastLibraryRevision=p.libraryRevision;lastQuery=query;lastCategory=category;
        lastFavourites=favourites;lastStars=p.favs;
        const auto folded=foldLibraryText(query);
        // Keep a pasted full SFZ path together, even when its folders contain spaces.
        const bool fullPath=Plugin::isSfzReference(query);
        const int exactPath=fullPath?p.library.indexOf(query):-1;
        auto terms=fullPath?StringArray{folded}:StringArray::fromTokens(folded,false);
        terms.removeEmptyStrings();
        rows.clear();
        for(int i=0;i<p.library.size();++i){
            // Pasting an existing reference selects that spelling even when two paths fold alike.
            if(exactPath>=0 && i!=exactPath)continue;
            if(favourites && !p.favs.contains(p.library[i]))continue;
            if(category && category!=soundCategory(i))continue;
            const auto& fields=librarySearchIndex[i];
            if(std::all_of(terms.begin(),terms.end(),[&fields](const String& term){return fields.contains(term);}))
                rows.push_back(i);
        }
        const auto active=activeLibraryId();
        collapseDemoCopies(rows,isPositiveAndBelow(active,p.library.size())?p.library[active]:String{});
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
    p.toggleFavourite(id);
    filterList();repaint();
}

#if !REBORN_FACTORY_ONLY
void importReferences(const StringArray& files,int layer) {
    const auto first=p.addReferences(files);
    if(first.isEmpty())return;
    category=0;favourites=false;search.setText({},false);
    filterList();
    const int index=p.library.indexOf(first);
    scroll=jlimit(0,jmax(0,int(rows.size())-5),index);
    stopPreview();p.load(first,layer);repaint();
}
#endif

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

#if REBORN_FACTORY_ONLY
static Box externalLibraryButton()  { return {211,258,101,44}; }
static Box refreshLibrariesButton() { return {44,900,159,40}; }
static Box reorderLibrariesButton() { return {209,900,150,40}; }
static Box presetLibraryButton()    { return {44,946,159,46}; }
static Box removeLibraryButton()    { return {209,946,150,46}; }

void showLibraryMessage(const String& message){
    AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,
        tr("Bibliothèque","Library"),message,"OK",this,ModalCallbackFunction::create([](int){}));
}

void shiftLibrary(const String& key,int direction){
    if(!p.reorderLibrary(key.substring(5),direction)){
        showLibraryMessage(tr("La liste a changé ou son ordre n’a pas pu être enregistré. Actualise les librairies.",
                              "The list has changed or its order could not be saved. Refresh the libraries."));
    }
    ScopedLock lock(p.ui);
    filterList();repaint();
}

void manageSelectedLibrary(const LibraryManagement::Library& bank,bool deleting){
    const String key="pack:"+bank.id;
    if(deleting){
        StringArray active;
        for(int i=0;i<4;++i)
            if(p.paths[size_t(i)].startsWith(key+"/") || p.requested[size_t(i)].startsWith(key+"/"))
                active.add(letter(i));
        String message=tr("Placer ce dossier et tous ses sons dans la corbeille ?",
                          "Move this folder and all of its sounds to the trash?")
            +"\n\n"+bank.directory.getFullPathName()+"\n\n"
            +tr("Les projets qui utilisent cette librairie auront besoin de sa réinstallation.",
                "Projects using this library will need it to be reinstalled.");
        if(!active.isEmpty()){
            message+="\n\n"+tr("Couches concernées dans cette instance : ","Affected layers in this instance: ")+active.joinIntoString(", ")+".";
            if(active.contains("A"))
                message+=" "+tr("La couche A reviendra à Aurora Felt.","Layer A will return to Aurora Felt.");
            if(active.size()>(active.contains("A")?1:0))
                message+=" "+tr("Les couches supplémentaires concernées seront vidées.","Affected additional layers will be cleared.");
        }
        AlertWindow::showOkCancelBox(MessageBoxIconType::WarningIcon,
            tr("Supprimer la librairie « ","Remove library “")+bank.name+tr(" » ?","”?"),message,
            tr("Mettre à la corbeille","Move to trash"),tr("Annuler","Cancel"),this,
            ModalCallbackFunction::create([safe=Component::SafePointer<Editor>(this),bank](int choice){
                if(safe && choice==1)safe->p.beginRemovingLibrary(bank);
            }));
        return;
    }
    const int index=packNames.getAllKeys().indexOf(key);
    if(index<0)return;
    const auto& labels=packNames.getAllValues();
    PopupMenu order;
    order.addSectionHeader(bank.name);
    order.addItem(1,index>0?tr("Monter avant « ","Move above “")+labels[index-1]+tr(" »","”"):tr("Monter","Move up"),index>0);
    order.addItem(2,index+1<labels.size()?tr("Descendre après « ","Move below “")+labels[index+1]+tr(" »","”"):tr("Descendre","Move down"),
                  index+1<labels.size());
    order.showMenuAsync(menuOptions(order,reorderLibrariesButton()),
        [safe=Component::SafePointer<Editor>(this),key](int result){
            if(safe && (result==1 || result==2))safe->shiftLibrary(key,result==1?-1:1);
        });
}

void chooseManagedLibrary(bool deleting){
    if(p.removingLibrary)return;
    const auto banks=LibraryManagement::libraries();
    if(banks.empty()){
        showLibraryMessage(tr("Aucune librairie installée à gérer.","There are no installed libraries to manage."));return;
    }
    if(!deleting && banks.size()<2){
        showLibraryMessage(tr("Installe une deuxième librairie pour modifier leur ordre.",
                              "Install a second library to change their order."));return;
    }
    const auto selected=selectedPackKey();
    PopupMenu choose;
    choose.addSectionHeader(deleting?tr("Librairie à supprimer","Library to remove"):tr("Librairie à déplacer","Library to move"));
    for(const auto& key:packNames.getAllKeys()){
        auto it=std::find_if(banks.begin(),banks.end(),[&key](const auto& bank){return key=="pack:"+bank.id;});
        if(it==banks.end())continue;
        if(selected==key || banks.size()==1){manageSelectedLibrary(*it,deleting);return;}
        const auto& labels=packNames.getAllValues();
        auto label=it->name;
        if(std::count(labels.begin(),labels.end(),label)>1)label+=" ("+it->id+")";
        choose.addItem(int(it-banks.begin())+1,label);
    }
    const auto box=deleting?removeLibraryButton():reorderLibrariesButton();
    choose.showMenuAsync(menuOptions(choose,box),
        [safe=Component::SafePointer<Editor>(this),banks,deleting](int result){
            if(safe && result>0 && result<=int(banks.size())){
                ScopedLock lock(safe->p.ui);
                safe->manageSelectedLibrary(banks[size_t(result-1)],deleting);
            }
        });
}

void chooseExternalLibraryFolder(){
    if(p.removingLibrary)return;
    PopupMenu location;
    const auto internal=ExpansionContent::rootDirectory();
    const auto external=ExpansionContent::externalDirectory();
    location.addSectionHeader(tr("Stockage des librairies","Library storage"));
    location.addItem(1,tr("Choisir un dossier externe…","Choose external folder…"));
    location.addItem(2,tr("Ouvrir le dossier interne","Open internal folder"),internal.isDirectory());
    location.addItem(3,tr("Ouvrir le dossier externe","Open external folder"),external.isDirectory());
    location.addItem(4,tr("Désactiver le dossier externe","Disable external folder"),external!=File{});
    location.showMenuAsync(menuOptions(location,externalLibraryButton()),
        [safe=Component::SafePointer<Editor>(this),internal,external](int result){
            if(!safe || safe->p.removingLibrary)return;
            if(result==1){
                safe->chooser=std::make_unique<FileChooser>(safe->tr("Choisir le dossier des librairies","Choose library folder"),
                    external.isDirectory()?external:File::getSpecialLocation(File::userHomeDirectory));
                safe->chooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectDirectories,
                    [safe](const FileChooser& c){
                        if(!safe || safe->p.removingLibrary)return;
                        const auto folder=c.getResult();
                        if(folder==File{})return;
                        if(!ExpansionContent::setExternalDirectory(folder)){
                            safe->showLibraryMessage(safe->tr("Choisis un dossier accessible, distinct du dossier interne. Le chemin n'a pas été enregistré.",
                                "Choose an accessible folder separate from the internal folder. The path was not saved."));return;
                        }
                        safe->scanInstalledLibraries();
                    });
            }else if(result==2){
                if(!internal.startAsProcess())safe->showLibraryMessage(internal.getFullPathName());
            }else if(result==3){
                if(!external.startAsProcess())safe->showLibraryMessage(external.getFullPathName());
            }else if(result==4){
                if(!ExpansionContent::setExternalDirectory({})){
                    safe->showLibraryMessage(safe->tr("Impossible d’enregistrer le réglage.","Could not save the setting."));return;
                }
                safe->scanInstalledLibraries();
            }
        });
}

void scanInstalledLibraries() {
    // Collect only catalogues here. Sample validation and opening stay on the bank worker.
    const auto scan=p.refreshLibraries();
    if(!scan->scanFailed()){
        category=0;favourites=false;search.setText({},false);
        filterList();
        if(packNames.size()==1){
            category=cats.size()+1;
            filterList();
        }
    }
    StringArray lines;
    if(scan->scanFailed())lines.add(tr("Le dossier des librairies est inaccessible.",
                                       "The library folder could not be read."));
    if(scan->configuredExternalFolder()!=File{})
        lines.add(tr("Dossier externe : ","External folder: ")+scan->configuredExternalFolder().getFullPathName());
    if(scan->externalOffline())
        lines.add(tr("Disque externe indisponible. Reconnecte-le puis clique sur Actualiser. Les banques internes restent disponibles.",
                     "External drive unavailable. Reconnect it and click Refresh. Internal libraries remain available."));
    if(!scan->duplicateLibraries().isEmpty())
        lines.add(tr("Copies en double : priorité au dossier interne pour ","Duplicate copies: internal folder preferred for ")
                  +scan->duplicateLibraries().joinIntoString(", "));
    if(!scan->acceptedLibraries().isEmpty())
        lines.add(tr("Disponibles dans la bibliothèque : ","Available in the library: ")+scan->acceptedLibraries().joinIntoString(", "));
    if(!scan->untrustedLibraries().isEmpty()){
        lines.add(tr("Signature non reconnue : ","Unrecognised signature: ")+scan->untrustedLibraries().joinIntoString(", "));
        lines.add(tr("Pour jouer ces sons, utilise le lecteur associé à la signature de leur éditeur.",
                     "To play these sounds, use the player linked to their publisher’s signature."));
    }
    if(!scan->invalidLibraries().isEmpty())
        lines.add(tr("Installation incomplète ou illisible. Réinstalle : ","Incomplete or unreadable installation. Reinstall: ")
                  +scan->invalidLibraries().joinIntoString(", "));
    if(lines.isEmpty())lines.add(tr("Aucune librairie installée. Ouvre l’installateur fourni avec ta banque de sons.",
                                   "No libraries installed. Open the installer supplied with your sounds."));
    AlertWindow::showMessageBoxAsync(MessageBoxIconType::InfoIcon,
        tr("Librairies installées","Installed libraries"),lines.joinIntoString("\n\n"),"OK",this,
        ModalCallbackFunction::create([](int){}));
}
#endif

bool libraryMouse(int x,int y) {
    if(Box(315,258,45,44).contains(x,y)){
        favourites=!favourites;filterList();
    }else if(libraryCategory().contains(x,y)){
        StringArray options;
        for(int i=0;i<=categoryCount();++i)options.add(categoryName(i));
        menu(options,[this](int i){category=i;filterList();repaint();},libraryCategory(),category);
    }else if(Box(43,480,317,415).contains(x,y)){
        const int row=scroll+(y-480)/83;
        if(row<int(rows.size())){
            const int id=rows[row];
            if(x>311)star(id);else assignSound(p.library[id]);
        }
#if REBORN_FACTORY_ONLY
    }else if(externalLibraryButton().contains(x,y)){
        chooseExternalLibraryFolder();
    }else if(refreshLibrariesButton().contains(x,y)){
        scanInstalledLibraries();
    }else if(reorderLibrariesButton().contains(x,y)){
        chooseManagedLibrary(false);
    }else if(removeLibraryButton().contains(x,y)){
        chooseManagedLibrary(true);
    }else if(presetLibraryButton().contains(x,y)){
        presetFile(false);
#else
    }else if(Box(43,941,317,54).contains(x,y)){
        choose();
#endif
    }else if(Box(1770,256,43,42).contains(x,y))star(activeLibraryId());
    else if(Box(1480,415,43,43).contains(x,y))stepLibrary(-1);
    else if(Box(1771,415,44,43).contains(x,y))stepLibrary(1);
    else return false;
    repaint();return true;
}

void library(Graphics& g) {
    filterList();
#if REBORN_FACTORY_ONLY
    fill(g,{42,897,319,99},back);
    badge(g,externalLibraryButton(),tr("Disque…","Drive…"),ExpansionContent::installed()->configuredExternalFolder()!=File{},16.f);
    badge(g,refreshLibrariesButton(),tr("Actualiser","Refresh"));
    badge(g,presetLibraryButton(),tr("Ouvrir un preset…","Open preset…"),true,17,.88f);
    badge(g,reorderLibrariesButton(),tr("Déplacer…","Reorder…"));
    badge(g,removeLibraryButton(),p.removingLibrary?tr("Suppression…","Removing…"):tr("Supprimer…","Remove…"));
#endif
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

