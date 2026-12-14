// Included in Editor. The missing bank replaces the tagline until it is resolved.
static Box relinkTarget(){return {634,17,735,103};}
static Box relinkButton(){return {992,30,179,48};}
static Box relinkFolderButton(){return {1179,30,171,48};}
String relinkTitle(const Plugin::RelinkRequest& request)const{
    if(request.sample.isNotEmpty()){
        const auto title=request.issue==Plugin::FolderIssue::invalidBank
            ? tr("Audio illisible · Couche ","Unreadable audio · Layer ")
            : tr("Audio manquant · Couche ","Missing audio · Layer ");
        return title+letter(request.layer);
    }
    const auto title=request.issue==Plugin::FolderIssue::invalidBank
        ? tr("Vérifier le SFZ · Couche ","Check SFZ · Layer ")
        : tr("SFZ introuvable · Couche ","Missing SFZ · Layer ");
    return title+letter(request.layer);
}

String relinkHint(Plugin::FolderIssue issue)const{
    switch(issue){
        case Plugin::FolderIssue::notFound:
            return tr("SFZ absent. Choisissez un fichier ou un autre dossier.","SFZ not found. Choose a file or another folder.");
        case Plugin::FolderIssue::ambiguous:
            return tr("Plusieurs SFZ de même nom. Choisissez le fichier.","Several SFZs share this name. Choose the file.");
        case Plugin::FolderIssue::unreadable:
            return tr("Dossier illisible. Choisissez un autre dossier.","Cannot read the folder. Choose another folder.");
        case Plugin::FolderIssue::invalidBank:
            return tr("Vérifiez les échantillons ou choisissez un autre SFZ.","Check the samples or choose another SFZ.");
        case Plugin::FolderIssue::none:
            return tr("Déposez un SFZ ou son dossier. Enregistrez à la fin.","Drop an SFZ or its folder. Save after recovery.");
    }
    return {};
}

String relinkHint(const Plugin::RelinkRequest& request)const{
    if(request.sample.isEmpty())return relinkHint(request.issue);
    if(request.bankLocated){
        switch(request.issue){
            case Plugin::FolderIssue::notFound:    return tr("Fichier absent du dossier.","File missing from folder.");
            case Plugin::FolderIssue::unreadable:  return tr("Dossier inaccessible.","Folder unavailable.");
            case Plugin::FolderIssue::invalidBank: return tr("Choisissez une copie lisible.","Choose a playable copy.");
            default:                               return tr("Déposez son dossier ici.","Drop its audio folder here.");
        }
    }
    switch(request.issue){
        case Plugin::FolderIssue::notFound:
            return tr("Fichier absent. Déposez le dossier qui le contient.","File not found. Drop the folder containing it.");
        case Plugin::FolderIssue::unreadable:
            return tr("Dossier inaccessible. Choisissez son nouvel emplacement.","Folder unavailable. Choose its new location.");
        case Plugin::FolderIssue::invalidBank:
            return tr("Audio illisible. Choisissez le dossier d’une copie lisible.","Cannot read the audio. Choose a folder with a playable copy.");
        default:
            return tr("Déposez ici le dossier contenant ce fichier audio.","Drop the folder containing this audio file here.");
    }
}

static String relinkFileName(const Plugin::RelinkRequest& request){
    return Plugin::bankLeaf(request.sample.isEmpty()?request.path:request.sample);
}
String relinkLocatedBank(const Plugin::RelinkRequest& request)const{
    if(!request.bankLocated || request.sample.isEmpty())return {};
    return tr("SFZ retrouvé · ","Located SFZ · ")+Plugin::bankLeaf(request.path);
}

std::unique_ptr<FileChooser> relinkChooser;
std::uint64_t paintedRelinkToken=0,dragRelinkToken=0;
bool dragCanRelink=false,dragOverRelink=false;

void drawRelink(Graphics& g){
    const auto request=p.getRelinkRequest();
    paintedRelinkToken=request?request->token:0;
    if(!request)return;

    const auto box=relinkTarget().toFloat();
    const auto k=scale();
    g.setColour(Colour(0xff172332));g.fillRoundedRectangle(box,9);
    g.setColour(dragOverRelink && dragRelinkToken==request->token?cyan:Colour(0xff476074));
    g.drawRoundedRectangle(box,9,1.5f);
    g.setColour(cyan);g.setFont(Font(FontOptions(jmax(22.f,11.f/k),Font::bold)));
    g.drawFittedText(relinkTitle(*request),Box(652,20,330,30),Justification::centredLeft,1,.8f);
    const bool audio=request->sample.isNotEmpty();
    auto label=relinkFileName(*request);
    const int separator=request->sample.lastIndexOfChar('/');
    if(separator>0)label+="   ("+request->sample.substring(0,separator)+")";
    text(g,{652,49,330,34},label,jmax(25.f,12.f/k),white,true,true);
    const auto buttonFont=jmax(19.f,11.f/k);
    badge(g,relinkButton(),audio?tr("Autre SFZ…","Other SFZ…"):tr("Choisir un SFZ…","Locate SFZ…"),true,buttonFont,.78f);
    badge(g,relinkFolderButton(),audio?tr("Dossier audio…","Audio folder…"):tr("Dossier…","Folder…"),true,buttonFont,.78f);
    const auto hintFont=jmax(18.f,10.f/k);
    const auto located=relinkLocatedBank(*request);
    if(located.isEmpty()){
        text(g,{652,84,698,30},relinkHint(*request),hintFont,white,false,true);
    }else{
        text(g,{652,84,400,30},located,hintFont,cyan,false,true);
        g.setColour(white);g.setFont(Font(FontOptions(hintFont)));
        g.drawFittedText(relinkHint(*request),Box(1062,84,288,30),Justification::centredRight,1,.85f);
    }
}

void completeRelink(std::uint64_t token,const File& file){
    if(file!=File{})p.relinkBank(token,file);
    repaint();
}

void completeFolderRelink(std::uint64_t token,const File& folder){
    const auto request=p.getRelinkRequest();
    if(folder!=File{} && request && token==request->token){
        if(request->sample.isEmpty())p.relinkFolder(token,folder);
        else p.relinkSampleFolder(token,folder);
    }
    repaint();
}

bool relinkMouseDown(int x,int y){
    const bool folder=relinkFolderButton().contains(x,y);
    if(!paintedRelinkToken || !(folder || relinkButton().contains(x,y)))return false;
    const auto request=p.getRelinkRequest();
    if(request && request->token==paintedRelinkToken){
        auto title=tr("Retrouver ","Locate ")+request->path;
        if(folder){
            title=request->sample.isEmpty()?tr("Choisir le dossier des banques SFZ","Choose the SFZ banks folder")
                :tr("Choisir le dossier de ","Choose the folder for ")+request->sample;
            if(request->bankLocated && request->sample.isNotEmpty())
                title+=" ("+request->path+")";
        }
        relinkChooser=std::make_unique<FileChooser>(title,File{},folder?"":"*.sfz");
        const int mode=folder?FileBrowserComponent::canSelectDirectories:FileBrowserComponent::canSelectFiles;
        relinkChooser->launchAsync(FileBrowserComponent::openMode|mode,
            [safe=Component::SafePointer<Editor>(this),token=request->token,folder](const FileChooser& fc){
                if(!safe)return;
                if(folder)safe->completeFolderRelink(token,fc.getResult());
                else safe->completeRelink(token,fc.getResult());
            });
    }
    return true;
}

bool overRelinkTarget(int x,int y)const{
    const Point<int> point(int(x/scale()),int(y/scale()));
    return relinkTarget().contains(point) && !(statusOpen && statusPanel().contains(point));
}

void fileDragEnter(const StringArray& files,int x,int y)override{
    dragCanRelink=files.size()==1 && (Plugin::isSfzReference(files[0]) || isFolderDrop(files));
    dragRelinkToken=0;dragOverRelink=false;
    fileDragMove(files,x,y);
}
void fileDragMove(const StringArray&,int x,int y)override{
    const bool over=dragCanRelink && overRelinkTarget(x,y);
    if(over && !dragRelinkToken)dragRelinkToken=paintedRelinkToken;
    if(std::exchange(dragOverRelink,over)!=over)repaint();
}
void fileDragExit(const StringArray&)override{
    dragCanRelink=false;dragRelinkToken=0;
    if(std::exchange(dragOverRelink,false))repaint();
}
bool dropOnRelink(const StringArray& files,int x,int y,bool folder){
    const auto previous=std::exchange(dragRelinkToken,std::uint64_t{0});
    dragCanRelink=false;
    if(std::exchange(dragOverRelink,false))repaint();
    if(files.size()!=1 || !(folder || Plugin::isSfzReference(files[0])) || !overRelinkTarget(x,y))return false;
    const auto token=previous?previous:paintedRelinkToken;
    if(!token)return false;
    // Keep the drop bound to the missing bank the user originally dragged onto.
    if(folder)completeFolderRelink(token,File(files[0]));
    else completeRelink(token,File(files[0]));
    return true;
}
