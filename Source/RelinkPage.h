// Included in Editor. The missing bank replaces the tagline until it is resolved.
static Box relinkTarget(){return {634,17,735,103};}
static Box relinkButton(){return {992,30,202,48};}
static Box relinkFolderButton(){return {1207,30,143,48};}
String relinkTitle(const Plugin::RelinkRequest& request)const{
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
    text(g,{652,49,330,34},Plugin::bankLeaf(request->path),jmax(25.f,12.f/k),white,true,true);
    const auto buttonFont=jmax(19.f,11.f/k);
    badge(g,relinkButton(),tr("Choisir un SFZ…","Locate SFZ…"),true,buttonFont);
    badge(g,relinkFolderButton(),tr("Dossier…","Folder…"),true,buttonFont);
    text(g,{652,84,698,30},relinkHint(request->issue),jmax(18.f,10.f/k),white,false,true);
}

void completeRelink(std::uint64_t token,const File& file){
    if(file!=File{})p.relinkBank(token,file);
    repaint();
}

void completeFolderRelink(std::uint64_t token,const File& folder){
    if(folder!=File{})p.relinkFolder(token,folder);
    repaint();
}

bool relinkMouseDown(int x,int y){
    const bool folder=relinkFolderButton().contains(x,y);
    if(!paintedRelinkToken || !(folder || relinkButton().contains(x,y)))return false;
    const auto request=p.getRelinkRequest();
    if(request && request->token==paintedRelinkToken){
        const auto title=folder ? tr("Choisir le dossier des banques SFZ","Choose the SFZ banks folder")
                                : tr("Retrouver ","Locate ")+request->path;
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
