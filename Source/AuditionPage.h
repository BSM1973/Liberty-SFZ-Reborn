// Included in Editor. The UI lock protects bank replacement and the layer split.
bool sourceMode=false;
Plugin::SourceToken sourceToken=0;
AuditionChoice playingAudition;
std::uint64_t auditionBankRevision=0;

AuditionChoice auditionChoice(int regionIndex) const{
    auto response=p.settings;
    response.p[Sensitivity]=val(Sensitivity);
    return chooseAudition(p.rack,p.mix,response,regionIndex);
}

AuditionChoice auditionChoice() const{return auditionChoice(displayedRegion());}

String auditionHint(const AuditionChoice& current) const{
    const auto& choice=preview>=0?playingAudition:current;
    switch(choice.problem){
        case AuditionChoice::Problem::noRegion: return tr("Aucune région","No region");
        case AuditionChoice::Problem::noKey: return tr("Aucune touche jouable","No playable key");
        case AuditionChoice::Problem::noVelocity: return tr("Vélocité hors plage","Velocity out of range");
        case AuditionChoice::Problem::none: break;
    }
    String hint=MidiMessage::getMidiNoteName(choice.note,true,true,4)
        +tr(" · Vél. "," · Vel. ")+String(choice.velocity);
    if(choice.trigger!=Trigger::attack)hint+=tr(" · au relâchement"," · on release");
    return hint;
}

bool sourceRangeAvailable(int index)const{
    const auto& bank=p.engine.bank;
    if(!isPositiveAndBelow(index,int(bank.zones.size())))return false;
    const auto& region=bank.zones[size_t(index)];
    const auto& sample=bank.samples[size_t(region.sample)];
    return region.sourceRange(sample.size()).trimmed(val(Start),val(End)).length()>0;
}

void setSourceMode(bool useSource){
    if(sourceMode==useSource)return;
    stopPreview();
    sourceMode=useSource;
    repaint();
}

Plugin::Playhead auditionPlayhead()const{
    if(!sourceMode || !p.sourceAuditionRunning(sourceToken))return p.readPlayhead();
    Plugin::Playhead frame;
    const auto cursor=p.readSourceCursor();
    if(cursor.token==sourceToken){
        frame.region=cursor.region;
        frame.position=cursor.position;
    }
    return frame;
}

void startAudition(){
    if(preview>=0 || sourceToken!=0)return;
    if(sourceMode){
        const int index=displayedRegion();
        if(sourceRangeAvailable(index))sourceToken=p.startSourceAudition(index);
        return;
    }
    const auto choice=auditionChoice();
    if(!choice.playable())return;
    playingAudition=choice;
    auditionBankRevision=p.waveformRevision;
    previewReset=p.inputMonitor.previewSnapshot().revision;
    preview=choice.note;
    p.keys.noteOn(previewChannel,preview,float(choice.velocity)/127.f);
}
