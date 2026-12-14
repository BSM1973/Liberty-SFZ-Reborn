// Included in Editor. A pinned region belongs to the currently loaded primary bank.
int pinnedRegion=-1;
std::uint64_t pinnedBankRevision=0;

bool regionFollow() const {
    return pinnedRegion<0 || pinnedBankRevision!=p.waveformRevision;
}

int displayedRegion() const {
    const int count=int(p.engine.bank.zones.size());
    if(count==0)return -1;
    return jlimit(0,count-1,regionFollow()?p.zone.load():pinnedRegion);
}

void setRegionFollow(bool follow){
    if(regionFollow()==follow)return;
    const int current=displayedRegion();
    pinnedBankRevision=p.waveformRevision;
    pinnedRegion=follow?-1:current;
    if(current!=displayedRegion())stopPreview();
    repaint();
}

void setManualRegion(int index){
    if(!isPositiveAndBelow(index,int(p.engine.bank.zones.size())))return;
    if(index!=displayedRegion())stopPreview();
    pinnedBankRevision=p.waveformRevision;
    pinnedRegion=index;
    repaint();
}

void stepRegion(int offset){
    const int current=displayedRegion();
    if(current<0)return;
    const int last=int(p.engine.bank.zones.size())-1;
    const int next=current+jlimit(-current,last-current,offset);
    if(next!=current)setManualRegion(next);
}
