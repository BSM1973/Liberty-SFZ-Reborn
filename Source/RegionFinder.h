// The result list owns the names it filters so a bank may be replaced while it is open.
struct RegionFinder final : Component, ListBoxModel {
    Editor& editor;
    std::uint64_t revision=0;
    int initialRegion=0;
    StringArray names;
    std::vector<int> matches;
    String noMatches;
    ListBox list;
    struct Query final : TextEditor {
        ListBox& results;
        explicit Query(ListBox& rows):results(rows){}
        bool keyPressed(const KeyPress& key) override {
            const int code=key.getKeyCode();
            if(code==KeyPress::upKey || code==KeyPress::downKey){
                auto* model=results.getListBoxModel();
                const int count=model!=nullptr?model->getNumRows():0;
                if(count>0)results.selectRow(jlimit(0,count-1,results.getSelectedRow()+(code==KeyPress::upKey?-1:1)));
                return true;
            }
            return TextEditor::keyPressed(key);
        }
    } query{list};

    explicit RegionFinder(Editor& e):editor(e){
        addAndMakeVisible(query);addAndMakeVisible(list);
        query.setColour(TextEditor::backgroundColourId,Colour(0xff111a26));
        query.setColour(TextEditor::textColourId,e.white);
        query.setColour(TextEditor::outlineColourId,Colour(0xff35485e));
        query.setColour(TextEditor::focusedOutlineColourId,e.cyan);
        list.setModel(this);
        list.setColour(ListBox::backgroundColourId,Colours::transparentBlack);
        query.onTextChange=[this]{refresh();};
        query.onReturnKey=[this]{choose(list.getSelectedRow());};
        query.onEscapeKey=[this]{editor.closeRegionFinder();};
    }
    void populate(){
        revision=editor.p.waveformRevision;
        initialRegion=editor.displayedRegion();
        const int count=int(editor.p.engine.bank.zones.size());
        names.clear();names.ensureStorageAllocated(count);
        for(int i=0;i<count;++i)names.add(editor.regionSourceLabel(i));
        query.setText("",false);
        query.setTextToShowWhenEmpty(editor.tr("Nom ou numéro de région","Region name or number"),Colour(0xffa4b7ce));
        noMatches=editor.tr("Aucune région trouvée","No matching regions");
        refresh();
    }
    void refresh(){
        const auto text=query.getText().trim();
        matches.clear();
        int selected=0;
        if(text.isNotEmpty() && text.containsOnly("0123456789")){
            const auto number=text.getLargeIntValue();
            if(number>=1 && number<=names.size())matches.push_back(int(number-1));
        }else{
            for(int i=0;i<names.size();++i){
                if(text.isNotEmpty() && !names[i].containsIgnoreCase(text))continue;
                if(i==initialRegion)selected=int(matches.size());
                matches.push_back(i);
            }
        }
        list.updateContent();
        if(!matches.empty()){
            list.selectRow(selected);
            list.scrollToEnsureRowIsOnscreen(selected);
        }else list.deselectAllRows();
        repaint();
    }
    int getNumRows() override {return int(matches.size());}
    void choose(int row){
        if(!isVisible() || !isPositiveAndBelow(row,getNumRows()))return;
        ScopedLock guard(editor.p.ui);
        if(revision==editor.p.waveformRevision)editor.setManualRegion(matches[size_t(row)]);
        editor.closeRegionFinder();
    }
    void listBoxItemClicked(int row,const MouseEvent&) override {choose(row);}
    void returnKeyPressed(int row) override {choose(row);}
    bool keyPressed(const KeyPress& key) override {
        if(key.getKeyCode()!=KeyPress::escapeKey)return false;
        editor.closeRegionFinder();return true;
    }
    void focusOfChildComponentChanged(FocusChangeType) override {
        if(isVisible() && !hasKeyboardFocus(true))editor.closeRegionFinder();
    }
    void resized() override {
        const float k=editor.scale();
        auto area=getLocalBounds().reduced(jmax(5,roundToInt(9*k)));
        query.setFont(Font(FontOptions(jmax(13.f,19*k))));
        query.setBounds(area.removeFromTop(jmax(26,roundToInt(36*k))));
        area.removeFromTop(jmax(3,roundToInt(6*k)));
        list.setRowHeight(jmax(22,roundToInt(32*k)));
        list.setBounds(area);
    }
    void paint(Graphics& g) override {
        const auto box=getLocalBounds().toFloat().reduced(1);
        g.setColour(Colour(0xff172332));g.fillRoundedRectangle(box,6);
        g.setColour(Colour(0xff415d72));g.drawRoundedRectangle(box,6,1.3f);
    }
    void paintOverChildren(Graphics& g) override {
        if(!matches.empty())return;
        g.setColour(editor.white);
        g.setFont(Font(FontOptions(jmax(13.f,17*editor.scale()))));
        g.drawText(noMatches,list.getBounds().withHeight(list.getRowHeight()),Justification::centred);
    }
    void paintListBoxItem(int row,Graphics& g,int width,int height,bool selected) override {
        if(!isPositiveAndBelow(row,getNumRows()))return;
        const int index=matches[size_t(row)];
        if(selected)g.fillAll(Colour(0xff254453));
        const int gutter=jmax(35,roundToInt(61*editor.scale()));
        g.setFont(Font(FontOptions(jmax(12.f,17*editor.scale()))));
        g.setColour(editor.cyan);
        g.drawText(String(index+1),2,0,gutter-7,height,Justification::centredRight);
        g.setColour(editor.white);
        g.drawText(names[index],gutter+3,0,jmax(0,width-gutter-10),height,Justification::centredLeft);
    }
};
std::unique_ptr<RegionFinder> regionFinder;

void layoutRegionFinder(){
    if(!regionFinder || !regionFinder->isVisible())return;
    const auto anchor=regionFinderAnchor().toFloat().transformedBy(AffineTransform::scale(scale())).toNearestInt();
    const int w=jmin(getWidth(),jmax(225,roundToInt(400*scale())));
    const int x=jlimit(0,getWidth()-w,anchor.getX());
    const int y=anchor.getBottom()+2;
    regionFinder->setBounds(x,y,w,jmax(1,jmin(getHeight()-y,jmax(145,roundToInt(235*scale())))));
}
void openRegionFinder(){
    if(!regionFinder){
        regionFinder=std::make_unique<RegionFinder>(*this);
        addChildComponent(*regionFinder);
    }
    regionFinder->setVisible(true);
    layoutRegionFinder();
    regionFinder->populate();
    regionFinder->toFront(false);
    if(isShowing() && getPeer()!=nullptr)regionFinder->query.grabKeyboardFocus();
}
void closeRegionFinder(){
    if(!regionFinder || !regionFinder->isVisible())return;
    regionFinder->setVisible(false);
    regionFinder->names.clear();
    regionFinder->matches.clear();
}
void syncRegionFinder(){
    if(regionFinder && regionFinder->isVisible() && regionFinder->revision!=p.waveformRevision)
        closeRegionFinder();
}
