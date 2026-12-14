// Included in Editor. The missing bank replaces the tagline until it is resolved.
static Box relinkTarget(){return {634,17,735,103};}
static Box relinkButton(){return {1100,31,248,53};}
String relinkTitle(const Plugin::RelinkRequest& request)const{
    return tr("SFZ introuvable · Couche ","Missing SFZ · Layer ")+letter(request.layer);
}

std::unique_ptr<FileChooser> relinkChooser;
std::uint64_t paintedRelinkToken=0,dragRelinkToken=0;

void drawRelink(Graphics& g){
    const auto request=p.getRelinkRequest();
    paintedRelinkToken=request?request->token:0;
    if(!request)return;

    const auto box=relinkTarget().toFloat();
    const auto k=scale();
    g.setColour(Colour(0xff172332));g.fillRoundedRectangle(box,9);
    g.setColour(dragRelinkToken==request->token?cyan:Colour(0xff476074));
    g.drawRoundedRectangle(box,9,1.5f);
    text(g,{652,20,433,30},relinkTitle(*request),jmax(22.f,11.f/k),cyan,true,true);
    text(g,{652,50,433,35},Plugin::bankLeaf(request->path),jmax(26.f,12.f/k),white,true,true);
    text(g,{652,85,433,29},tr("Reliez les SFZ avant d’enregistrer.",
                               "Save once all SFZs are linked."),jmax(18.f,10.f/k),white,false,true);
    badge(g,relinkButton(),tr("Choisir un SFZ…","Locate SFZ…"),true,jmax(19.f,12.f/k));
    text(g,{1093,86,262,28},tr("ou déposez-le ici","or drop it here"),jmax(18.f,10.f/k),white);
}

void completeRelink(std::uint64_t token,const File& file){
    if(file!=File{})p.relinkBank(token,file);
    repaint();
}

bool relinkMouseDown(int x,int y){
    if(!paintedRelinkToken || !relinkButton().contains(x,y))return false;
    const auto request=p.getRelinkRequest();
    if(request && request->token==paintedRelinkToken){
        const auto title=tr("Retrouver ","Locate ")+request->path;
        relinkChooser=std::make_unique<FileChooser>(title,File{},"*.sfz");
        relinkChooser->launchAsync(FileBrowserComponent::openMode|FileBrowserComponent::canSelectFiles,
            [safe=Component::SafePointer<Editor>(this),token=request->token](const FileChooser& fc){
                if(safe)safe->completeRelink(token,fc.getResult());
            });
    }
    return true;
}

bool overRelinkTarget(const StringArray& files,int x,int y)const{
    const Point<int> point(int(x/scale()),int(y/scale()));
    return files.size()==1 && Plugin::isSfzReference(files[0]) && relinkTarget().contains(point)
        && !(statusOpen && statusPanel().contains(point));
}

void fileDragMove(const StringArray& files,int x,int y)override{
    const auto previous=dragRelinkToken;
    if(!overRelinkTarget(files,x,y))dragRelinkToken=0;
    else if(!dragRelinkToken)dragRelinkToken=paintedRelinkToken;
    if(previous!=dragRelinkToken)repaint();
}
void fileDragEnter(const StringArray& files,int x,int y)override{fileDragMove(files,x,y);}
void fileDragExit(const StringArray&)override{
    if(dragRelinkToken){dragRelinkToken=0;repaint();}
}
bool dropOnRelink(const StringArray& files,int x,int y){
    const auto previous=std::exchange(dragRelinkToken,std::uint64_t{0});
    if(!overRelinkTarget(files,x,y))return false;
    const auto token=previous?previous:paintedRelinkToken;
    if(!token)return false;
    // Keep the drop bound to the missing bank the user originally dragged onto.
    completeRelink(token,File(files[0]));
    return true;
}
