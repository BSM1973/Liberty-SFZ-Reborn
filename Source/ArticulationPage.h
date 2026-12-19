// Included in Editor. Dedicated central page; the keyboard, library and
// preset bar stay visible. Page controls avoid a global scrollbar.
int managerLayer=0,managerReturnTab=0,managerFilter=0,managerSort=0,managerPage=0,managerFocus=-1;
int managerCachedLayer=-1,managerCachedFilter=-1,managerCachedSort=-1;
std::uint32_t managerCachedRevision=0;
bool managerCachedFrench=false;
std::vector<int> managerRows;
ArticulationLayerState managerState;
String managerNotice;
bool switchEditing=false,automationEditing=false;
int automationSlot=1,automationLayer=0;
ArticulationSlot automationTarget;
std::uint32_t automationRevision=0;
String automationNotice;
std::unique_ptr<FileChooser> expressionChooser;
bool expressionDialogOpen=false;
static Box expressionAutoBox(){return {425,913,238,45};}
static Box expressionImportBox(){return {674,913,238,45};}
static Box expressionSaveBox(){return {923,913,238,45};}
static Box expressionDawBox(){return {1172,913,241,45};}
bool expressionPageCurrent(int layer,std::uint32_t revision)const{
    return automationEditing&&tab==7&&automationLayer==layer&&automationRevision==revision&&
           p.articulationBankRevision[layer]==revision&&p.status!="LOADING";
}
void expressionFileDialog(bool import,int format=0){
    if(expressionDialogOpen||!automationEditing||p.status=="LOADING")return;
    const int layer=automationLayer;const auto revision=automationRevision;
    const auto snapshot=p.expressionMap(layer);
    if(!import&&format>=2&&(!ArticulationAutomation::allowedCC(snapshot.route.cc)||expressionEmpty(snapshot))){
        automationNotice=tr("Affectez des slots et activez un CC avant cet export.","Assign slots and enable a CC before this export.");repaint();return;
    }
    const String ext=format==0?".libertymap":format==1?".csv":format==2?".reabank":
        format==3?".mid":format==4?".plist":".expressionmap";
    const auto title=layerName(layer)+" - "+letter(layer);
    const auto proposed=File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("Liberty-Articulations-"+letter(layer)+ext);
    expressionChooser=std::make_unique<FileChooser>(import?tr("Importer une map Liberty","Import Liberty map"):tr("Exporter les articulations","Export articulations"),
        import?File{}:proposed,"*"+ext);
    expressionDialogOpen=true;
    const int mode=import?FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles:
        FileBrowserComponent::saveMode|FileBrowserComponent::canSelectFiles|FileBrowserComponent::warnAboutOverwriting;
    expressionChooser->launchAsync(mode,[safe=Component::SafePointer<Editor>(this),import,format,ext,title,layer,revision,snapshot](const FileChooser& c){
        if(!safe)return;
        safe->expressionDialogOpen=false;
        const auto file=c.getResult();if(file==File{})return;
        if(!file.hasFileExtension(ext)){
            ScopedLock guard(safe->p.ui);
            if(safe->expressionPageCurrent(layer,revision)){
                safe->automationNotice=safe->tr("Extension de fichier incorrecte.","Incorrect file extension.");safe->repaint();
            }
            return;
        }
        // Bounded I/O occurs before acquiring ui or the callback lock.
        ExpressionMap loaded;
        const bool ok=import?Plugin::readExpressionFile(file,loaded):
            Plugin::writeExpressionFile(file,snapshot,layer,format,title);
        ScopedLock guard(safe->p.ui);
        if(!safe->expressionPageCurrent(layer,revision))return;
        if(import){
            const bool applied=ok&&safe->p.importExpressionMap(layer,revision,loaded);
            safe->automationNotice=applied?safe->tr("Map importée dans cette couche.","Map imported into this layer."):
                safe->tr("Import refusé : format, banque, CC incompatible ou moteur occupé.","Import rejected: format, bank, CC conflict or engine busy.");
        }else safe->automationNotice=ok?safe->tr("Export enregistré.","Export saved."):safe->tr("Échec de l’export.","Export failed.");
        safe->repaint();
    });
}
void expressionExportMenu(){
    menu({"CSV — "+tr("table des commandes","command table"),"REAPER — Reaticulate (.reabank)",
          tr("MIDI — clip de référence (.mid)","MIDI — reference clip (.mid)"),
          "Logic Pro — Articulation Set (.plist)","Cubase / Nuendo — Expression Map (.expressionmap)"},
         [this](int i){expressionFileDialog(false,i+1);},expressionDawBox(),-1);
}
static Box automationButton(){return {1130,310,283,43};}
static Box automationSlotBox(int slot){
    const int i=slot-1;
    return {425+(i%4)*249,431+(i/4)*75,238,66};
}
void closeAutomation(){
    if(!automationEditing)return;
    automationEditing=false;automationNotice.clear();
}
void openAutomation(){
    automationLayer=managerLayer;automationRevision=p.articulationBankRevision[managerLayer];
    automationSlot=1;automationTarget={};automationNotice.clear();
    const auto& entries=p.rack.part[managerLayer].bank.articulations;
    if(managerFocus>=0&&size_t(managerFocus)<entries.size()){
        const auto& a=entries[managerFocus];automationTarget={a.domain,a.select};
    }
    automationEditing=true;
}
String automationName(ArticulationSlot target)const{
    if(!target.valid())return tr("Libre","Empty");
    const auto& custom=p.switchNames[automationLayer][target.note];
    if(custom.isNotEmpty())return custom;
    for(const auto& a:p.rack.part[automationLayer].bank.articulations)
        if(a.domain==target.domain&&a.select==target.note)return String::fromUTF8(articulationName(a,p.french).c_str());
    return String::fromUTF8(midiNoteName(target.note).c_str());
}
static Box automationAddBox(){return {1130,365,283,50};}
static Box automationRemoveBox(){return {1130,310,283,44};}
String automationTargetDescription(ArticulationSlot target)const{
    const String domain=target.domain<0?tr("Historique","Legacy"):tr("Groupe ","Group ")+String(target.domain+1);
    return domain+" • "+automationName(target)+" ("+String(target.note)+")";
}
String automationSlotName(int slot)const{
    const auto& route=p.automation.layers[automationLayer];
    String name=automationName(route.slots[slot-1]);
    for(const auto& extra:route.extras[slot-1])if(extra.valid())name+=" + "+automationName(extra);
    return name;
}
void automationRemoveMenu(){
    const auto& route=p.automation.layers[automationLayer];
    const auto primary=route.slots[automationSlot-1];
    if(!primary.valid()){automationNotice=tr("Slot vide.","Empty slot.");repaint();return;}
    StringArray items;std::vector<int> domains;
    auto append=[&](ArticulationSlot target){
        if(!target.valid())return;
        items.add(tr("Retirer : ","Remove: ")+automationTargetDescription(target));domains.push_back(target.domain);
    };
    append(primary);for(const auto& extra:route.extras[automationSlot-1])append(extra);
    const int layer=automationLayer,slot=automationSlot;const auto revision=automationRevision;
    menu(items,[this,domains,layer,slot,revision](int choice){
        if(!expressionPageCurrent(layer,revision)||automationSlot!=slot||choice<0||size_t(choice)>=domains.size())return;
        automationNotice=p.removeAutomationTarget(layer,slot,domains[choice])?tr("Groupe retiré.","Group removed."):tr("Moteur occupé.","Engine busy.");
        repaint();
    },automationRemoveBox(),-1);
}
void automationDraw(Graphics& g){
    fill(g,managerArea(),back);
    text(g,{425,254,750,44},tr("MULTI-ARTICULATIONS","MULTI-ARTICULATION AUTOMATION"),25,white,true,true);
    badge(g,{1220,254,193,44},tr("Retour","Back"));
    const auto& route=p.automation.layers[automationLayer];
    text(g,{425,310,695,44},letter(automationLayer)+" / "+layerName(automationLayer)+" / S"+String(automationSlot)+
         " • "+String(route.targetCount(automationSlot))+tr(" groupe(s)"," group(s)"),21,white,true,true);
    badge(g,automationRemoveBox(),tr("Voir / retirer groupes","View / remove groups"),false,18);
    text(g,{425,365,695,50},tr("Sélection : ","Selection: ")+
         (automationTarget.valid()?automationTargetDescription(automationTarget):tr("Aucune sélection","No selection")),19,cyan,true,true);
    badge(g,automationAddBox(),tr("Ajouter au slot","Add to slot"),automationTarget.valid(),18);
    for(int slot=1;slot<=ArticulationAutomation::count;++slot){
        const auto b=automationSlotBox(slot);
        const auto target=route.slots[slot-1];
        fill(g,b,slot==automationSlot?Colour(0xff244357):Colour(0xff202c3b));
        text(g,{b.getX()+8,b.getY()+3,b.getWidth()-16,25},"S"+String(slot)+
            (route.targetCount(slot)>1?" • "+String(route.targetCount(slot))+tr(" groupes"," groups"):String()),18,slot==automationSlot?cyan:white,true,true);
        text(g,{b.getX()+8,b.getY()+29,b.getWidth()-16,30},automationSlotName(slot),18,target.valid()?white:Colour(0xff8493a5),false,true);
    }
    badge(g,{425,745,318,47},tr("Remplacer le slot","Replace slot"),automationTarget.valid(),19);
    badge(g,{757,745,318,47},tr("Tester le slot","Try slot"),false,19);
    badge(g,{1089,745,324,47},tr("Effacer le slot","Clear slot"),false,19);
    text(g,{425,809,330,43},tr("Contrôleur MIDI (CC)","MIDI controller (CC)"),20,white,true,true);
    badge(g,{760,809,65,43},"<");
    badge(g,{835,809,218,43},route.cc<0?tr("Désactivé","Off"):"CC "+String(route.cc),route.cc>=0);
    badge(g,{1063,809,65,43},">");
    badge(g,{1140,809,273,43},tr("Désactiver CC","Disable CC"));
    text(g,{425,864,988,42},tr("DAW : Articulation ","DAW: Articulation ")+letter(automationLayer)+
         "  /  "+String(p.hostAutomationValue(automationLayer))+"  •  "+
         tr("0 = neutre, 1–16 = slot (DAW ou valeur CC)","0 = neutral, 1–16 = slot (DAW or CC value)"),19,white,false,true);
    badge(g,expressionAutoBox(),tr("Auto-affecter","Auto assign"),false,18);
    badge(g,expressionImportBox(),tr("Importer map","Import map"),false,18);
    badge(g,expressionSaveBox(),tr("Exporter map","Export map"),false,18);
    badge(g,expressionDawBox(),tr("Exports DAW","DAW exports"),false,18);
    text(g,{425,966,988,33},automationNotice.isNotEmpty()?automationNotice:
         tr("Les maps Liberty préservent les slots et le CC de cette couche.","Liberty maps preserve this layer's slots and CC."),17,cyan,false,true);
}
void automationMouse(Point<int> pt){
    if(Box(1220,254,193,44).contains(pt)){closeAutomation();repaint();return;}
    if(p.status=="LOADING"||automationRevision!=p.articulationBankRevision[automationLayer]){closeAutomation();repaint();return;}
    if(automationAddBox().contains(pt)){
        automationNotice=p.addAutomationTarget(automationLayer,automationSlot,automationTarget)?
            tr("Groupe ajouté au slot.","Group added to slot."):
            tr("Conflit de groupe, limite de 8 ou moteur occupé.","Group conflict, limit of 8 or engine busy.");
        repaint();return;
    }
    if(automationRemoveBox().contains(pt)){automationRemoveMenu();return;}
    if(expressionAutoBox().contains(pt)){
        const auto result=p.autoFillExpression(automationLayer,automationRevision);
        automationNotice=result?String(result->added)+tr(" ajoutés • "," added • ")+String(result->remaining)+tr(" hors capacité"," beyond capacity"):
            tr("Moteur occupé.","Engine busy.");repaint();return;
    }
    if(expressionImportBox().contains(pt)){expressionFileDialog(true);return;}
    if(expressionSaveBox().contains(pt)){expressionFileDialog(false);return;}
    if(expressionDawBox().contains(pt)){expressionExportMenu();return;}
    for(int slot=1;slot<=ArticulationAutomation::count;++slot)
        if(automationSlotBox(slot).contains(pt)){automationSlot=slot;automationNotice.clear();repaint();return;}
    if(Box(425,745,318,47).contains(pt)){
        automationNotice=p.editAutomation(automationLayer,automationSlot,automationTarget)?
            tr("Articulation affectée au slot.","Articulation assigned to slot."):
            tr("Affectation indisponible : sélection persistante requise ou moteur occupé.","Assignment unavailable: persistent selection required or engine busy.");
    }else if(Box(757,745,318,47).contains(pt)){
        automationNotice=p.previewAutomation(automationLayer,automationSlot)?tr("Sélection envoyée.","Selection sent."):tr("Slot vide ou moteur occupé.","Empty slot or engine busy.");
    }else if(Box(1089,745,324,47).contains(pt)){
        automationNotice=p.editAutomation(automationLayer,automationSlot,{},true)?tr("Slot effacé.","Slot cleared."):tr("Moteur occupé.","Engine busy.");
    }else if(Box(760,809,65,43).contains(pt)||Box(1063,809,65,43).contains(pt)||Box(1140,809,273,43).contains(pt)){
        const bool disable=Box(1140,809,273,43).contains(pt);
        const auto& route=p.automation.layers[automationLayer];
        const int direction=Box(760,809,65,43).contains(pt)?-1:1;
        int next=-1;
        if(!disable){
            int cc=route.cc<0?(direction>0?19:120):route.cc;
            auto available=[&](int value){
                if(!ArticulationAutomation::allowedCC(value))return false;
                for(int i=0;i<4;++i)if(i!=automationLayer&&p.automation.layers[i].cc==value)return false;
                return true;
            };
            do{cc+=direction;}while(cc>=20&&cc<=119&&!available(cc));
            if(available(cc))next=cc;
        }
        automationNotice=p.configureAutomationCC(automationLayer,next)?
            tr("Contrôleur actualisé.","Controller updated."):
            tr("CC déjà utilisé par une autre couche ou moteur occupé.","CC already used by another layer or engine busy.");
    }
    repaint();
}
int switchEditNote=-1,switchEditLayer=-1;
std::uint32_t switchEditRevision=0;
TextEditor switchNoteField,switchNameField;
String switchNotice;
static Box switchNoteBox(){return {425,476,210,56};}
static Box switchNameBox(){return {425,610,988,56};}
void layoutSwitchFields(){
    const auto transform=AffineTransform::scale(scale());
    switchNoteField.setBounds(switchNoteBox().toFloat().transformedBy(transform).toNearestInt());
    switchNameField.setBounds(switchNameBox().toFloat().transformedBy(transform).toNearestInt());
    for(auto* field:{&switchNoteField,&switchNameField})field->setFont(Font(FontOptions(24*scale())));
}
void closeSwitchEditor(){
    closeAutomation();
    if(!switchEditing)return;
    switchEditing=false;p.switchLearn.store(-1);
    switchNoteField.setVisible(false);switchNameField.setVisible(false);
    managerCachedLayer=-1;
}
void openSwitchEditor(int note){
    switchEditing=true;switchEditNote=note;switchEditLayer=managerLayer;
    switchEditRevision=p.articulationBankRevision[managerLayer];switchNotice.clear();
    p.switchLearn.store(-1);
    switchNoteField.setText(String(p.switchMapping.target[note]),false);
    switchNameField.setText(p.switchNames[managerLayer][note],false);
    switchNameField.setTextToShowWhenEmpty(tr("Nom SFZ original","Original SFZ name"),Colour(0xff9aafc9));
    layoutSwitchFields();switchNoteField.setVisible(true);switchNameField.setVisible(true);
}
void syncSwitchEditor(){
    if(automationEditing&&(tab!=7||p.status=="LOADING"||automationRevision!=p.articulationBankRevision[automationLayer]))closeAutomation();
    if(!switchEditing)return;
    if(tab!=7||p.status=="LOADING"||switchEditRevision!=p.articulationBankRevision[switchEditLayer]){
        closeSwitchEditor();return;
    }
    const bool visible=!statusOpen;
    switchNoteField.setVisible(visible);switchNameField.setVisible(visible);
    const int learned=p.switchLearn.load();
    if(learned>=0&&p.switchLearn.exchange(-1)>=0){
        switchNoteField.setText(String(learned),false);
        switchNotice=tr("Note reçue. Cliquez sur Appliquer.","Note received. Click Apply.");
    }
}
void switchEditorDraw(Graphics& g){
    fill(g,managerArea(),back);
    text(g,{425,254,750,44},tr("ÉDITEUR KEYSWITCH & MIDI LEARN","KEYSWITCH EDITOR & MIDI LEARN"),25,white,true,true);
    badge(g,{1220,254,193,44},tr("Retour","Back"));
    const int n=switchEditNote;
    const bool editable=KeyswitchMapping::editable(p.rack,n);
    text(g,{425,332,988,46},letter(switchEditLayer)+"  /  "+tr("Note SFZ : ","SFZ note: ")+String::fromUTF8(midiNoteName(n).c_str())+" ("+String(n)+")",24,cyan,true,true);
    text(g,{425,394,988,55},tr("La réassignation MIDI affecte toutes les couches utilisant cette note SFZ.","MIDI remapping affects all layers using this SFZ note."),21,white,false,true);
    text(g,{425,446,210,30},tr("NOTE MIDI (0–127)","MIDI NOTE (0–127)"),18,white,true,true);
    badge(g,{659,476,350,56},p.switchLearn.load()==-2?tr("Annuler l’écoute","Cancel listening"):"MIDI Learn",p.switchLearn.load()==-2);
    badge(g,{1030,476,383,56},tr("Note d’origine","Original note"));
    text(g,{425,575,988,30},tr("NOM PERSONNALISÉ (COUCHE)","CUSTOM NAME (LAYER)"),18,white,true,true);
    badge(g,{425,705,465,60},tr("Appliquer","Apply"),true,22);
    badge(g,{910,705,503,60},tr("Réinitialiser les champs","Reset fields"),false,22);
    if(!editable)text(g,{425,785,988,55},tr("Note partagée avec une condition ou une zone jouable : seul le nom est modifiable.","Shared with a condition or playable zone: name editing only."),20,violet,false,true);
    else text(g,{425,785,988,55},tr("Choisissez une note libre. Les zones jouables et commandes SFZ sont protégées.","Choose a free note. Playable ranges and SFZ controls are protected."),20,white,false,true);
    text(g,{425,857,988,55},switchNotice,22,cyan,true,true);
    text(g,{425,929,988,50},tr("Le mapping est mémorisé dans le preset et la session, sans modifier la banque SFZ.","Mapping is stored in the preset and session without modifying the SFZ bank."),18,white,false,true);
}
void switchEditorMouse(Point<int> pt){
    if(Box(1220,254,193,44).contains(pt)){closeSwitchEditor();repaint();return;}
    if(Box(659,476,350,56).contains(pt)){
        if(p.switchLearn.load()==-2){p.switchLearn.store(-1);switchNotice.clear();}
        else if(KeyswitchMapping::editable(p.rack,switchEditNote)&&p.armSwitchLearn())
            switchNotice=tr("Jouez une note sur votre clavier MIDI.","Play a note on your MIDI keyboard.");
        else switchNotice=tr("MIDI Learn indisponible : relâchez les notes ou choisissez une commande isolée.","MIDI Learn unavailable: release notes or select an isolated switch.");
    }else if(Box(1030,476,383,56).contains(pt)){
        p.switchLearn.store(-1);switchNoteField.setText(String(switchEditNote),false);
    }else if(Box(910,705,503,60).contains(pt)){
        p.switchLearn.store(-1);switchNoteField.setText(String(switchEditNote),false);switchNameField.clear();
    }else if(Box(425,705,465,60).contains(pt)){
        p.switchLearn.store(-1);
        const auto value=switchNoteField.getText().trim();
        const int n=value.getIntValue();
        if(value.isEmpty()||!value.containsOnly("0123456789")||!KeyswitchMapping::valid(n))
            switchNotice=tr("Note invalide (0–127).","Invalid note (0–127).");
        else if(n!=p.switchMapping.target[switchEditNote]&&!p.assignSwitch(switchEditNote,n))
            switchNotice=tr("Conflit ou moteur occupé : note jouable, réservée ou déjà attribuée.","Conflict or engine busy: playable, reserved or already assigned note.");
        else{
            p.renameSwitch(switchEditLayer,switchEditNote,switchNameField.getText());
            switchNotice=tr("Modification enregistrée dans le mapping courant.","Change saved in the current mapping.");
        }
    }
    repaint();
}
static constexpr int managerPageSize=8;
static Box managerButton(){return {350,1046,215,30};}
static Box managerArea(){return {403,245,1035,761};}
static Box managerRow(int row){return {425,442+row*54,988,49};}
int managerPages()const{return jmax(1,(int(managerRows.size())+managerPageSize-1)/managerPageSize);}
String managerName(const Articulation& a)const{
    if(a.select>=0&&p.switchNames[managerLayer][a.select].isNotEmpty())return p.switchNames[managerLayer][a.select];
    return String::fromUTF8(articulationName(a,p.french).c_str());
}
String managerConditions(const Articulation& a)const{
    String result;
    auto append=[&](String prefix,int key){
        if(key<0)return;
        if(result.isNotEmpty())result+="  /  ";
        result+=prefix+String::fromUTF8(midiNoteName(key).c_str())+" ("+String(key)+")";
    };
    append("KS ",a.select<0?-1:p.switchMapping.target[a.select]);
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
        auto firstNote=[&](const Articulation& a){return a.select>=0?p.switchMapping.target[a.select]:a.down>=0?a.down:a.up>=0?a.up:a.previous;};
        std::stable_sort(managerRows.begin(),managerRows.end(),[&](int a,int b){return firstNote(entries[a])<firstNote(entries[b]);});
    }
    if(std::find(managerRows.begin(),managerRows.end(),managerFocus)==managerRows.end())managerFocus=-1;
}
void toggleManager(){
    if(tab==7){closeSwitchEditor();tab=managerReturnTab;managerNotice.clear();}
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
    if(switchEditing){switchEditorDraw(g);return;}
    if(automationEditing){automationDraw(g);return;}
    refreshManager();
    p.articulationDisplay.read(managerLayer,managerState);
    const auto& bank=p.rack.part[managerLayer].bank;
    fill(g,managerArea(),back);
    text(g,{425,254,750,44},tr("GESTIONNAIRE D’ARTICULATIONS","ARTICULATION MANAGER"),25,white,true,true);
    badge(g,{1220,254,193,44},tr("Retour","Back"));
    for(int i=0;i<4;++i)badge(g,{425+i*70,310,64,43},letter(i),managerLayer==i);
    text(g,{720,310,400,43},layerName(managerLayer),23,white,true,true);
    badge(g,automationButton(),tr("Automatisation","Automation"),false,19);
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
        text(g,{425,944,790,25},detail,18,white,false,true);
        String extra;
        for(const auto& label:a.labels){if(extra.isNotEmpty())extra+="  /  ";extra+=String::fromUTF8(label.c_str());}
        if(a.lowKey<=a.highKey)extra+="  •  "+String::fromUTF8(midiNoteName(a.lowKey).c_str())+" – "+String::fromUTF8(midiNoteName(a.highKey).c_str());
        text(g,{425,969,790,24},extra,16,white,false,true);
        if(a.select>=0)badge(g,{1223,945,190,43},tr("Éditer","Edit"),false,19);
    }else text(g,{425,946,988,46},tr("Choisissez une commande persistante ; les conditions momentanées restent pilotées en MIDI.","Select a persistent switch; momentary conditions remain MIDI-controlled."),18,white,false,true);
}
void managerMouse(int x,int y){
    const Point<int> pt(x,y);
    if(switchEditing){switchEditorMouse(pt);return;}
    if(automationEditing){automationMouse(pt);return;}
    refreshManager();
    if(automationButton().contains(pt)&&p.status!="LOADING"){openAutomation();repaint();return;}
    if(Box(1223,945,190,43).contains(pt)&&managerFocus>=0){
        const auto& a=p.rack.part[managerLayer].bank.articulations[managerFocus];
        if(a.select>=0&&p.status!="LOADING"){openSwitchEditor(a.select);repaint();return;}
    }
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
