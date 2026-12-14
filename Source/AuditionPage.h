// Included in Editor. The UI lock protects bank replacement and the layer split.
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

void startAudition(){
    if(preview>=0)return;
    const auto choice=auditionChoice();
    if(!choice.playable())return;
    playingAudition=choice;
    auditionBankRevision=p.waveformRevision;
    previewReset=p.inputMonitor.previewSnapshot().revision;
    preview=choice.note;
    p.keys.noteOn(previewChannel,preview,float(choice.velocity)/127.f);
}
