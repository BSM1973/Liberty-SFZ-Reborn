#pragma once

namespace reborn {
bool EditorTest::portablePreset(const File& examples) {
    const File root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const File original=root.getChildFile("Original/Concert");
    const File copy=root.getChildFile(String::fromUTF8("Copie/Tournée"));
    const auto banks=String::fromUTF8("Banques été");
    const auto patchName=String::fromUTF8("Presets/Scène 01.reborn");
    const File preset=original.getChildFile(patchName), movedPreset=copy.getChildFile(patchName);
    const File sourceBank=original.getChildFile(banks), movedBank=copy.getChildFile(banks);
    const File external=root.getChildFile("Original/Shared/Commun.sfz");
    UI_EXPECT(preset.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(examples.copyDirectoryTo(sourceBank) && external.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(examples.getChildFile("Bright.wav").copyFileTo(external.getSiblingFile("Bright.wav")));
    UI_EXPECT(external.replaceWithText("<region> key=60 sample=Bright.wav"));
    const auto mapping=[](int note){
        return "<region> lokey="+String(note)+" hikey="+String(note)+" seq_position=1 sample=$soft\n"
               "<region> lokey="+String(note)+" hikey="+String(note)+" seq_position=2 sample=$bright\n";
    };
    UI_EXPECT(sourceBank.getChildFile("Mapping/Alternance.inc").replaceWithText(mapping(60)));
    Plugin::Paths originalPaths{sourceBank.getChildFile("Alternance.sfz").getFullPathName(),
                                names[1],String{},external.getFullPathName()};
    auto movedPaths=originalPaths;
    movedPaths[0]=movedBank.getChildFile("Alternance.sfz").getFullPathName();

    auto fileXml=[](const File& f){
        MemoryBlock b;
        if(!f.loadFileAsData(b))return std::unique_ptr<XmlElement>{};
        return AudioProcessor::getXmlFromBinary(b.getData(),int(b.getSize()));
    };
    auto writeXml=[](const File& f,const XmlElement& xml){
        MemoryBlock data;
        AudioProcessor::copyXmlToBinary(xml,data);
        return f.replaceWithData(data.getData(),data.getSize());
    };
    auto play=[](Plugin& p,int note){
        AudioBuffer<float> block(2,256);
        MidiBuffer midi;
        midi.addEvent(MidiMessage::noteOn(1,note,.85f),0);
        float peak=0.f;
        for(int i=0;i<8;++i){
            p.processBlock(block,midi);
            peak=jmax(peak,block.getMagnitude(0,256));
        }
        return peak;
    };
    auto source=std::make_unique<Plugin>();
    source->prepareToPlay(44100,256);
    source->loadSet(originalPaths,{});
    UI_EXPECT(waitLoad(*source));
    source->mix.layer[0].solo=true;
    source->mix.layer[1].pan=27;
    source->publish();
    // Bank A in the original set responds only to MIDI 60.
    UI_EXPECT(play(*source,67)==0.f && play(*source,60)>.001f);
    UI_EXPECT(!source->savePreset(sourceBank) && sourceBank.isDirectory());
    UI_EXPECT(preset.replaceWithText("previous file") && source->savePreset(preset));
    MemoryBlock session,legacy;
    source->getStateInformation(session);
    source->writeState(legacy,true); // Format written by versions through 0.7.15.
    source.reset();

    const auto xml=fileXml(preset);
    UI_EXPECT(xml && xml->getStringAttribute("bank")==originalPaths[0]);
    const auto a=xml->getChildByName("layer");
    UI_EXPECT(a && a->getStringAttribute("path")==originalPaths[0]);
    UI_EXPECT(a->getStringAttribute("relativePath")=="../"+banks+"/Alternance.sfz");
    UI_EXPECT(xml->getStringAttribute("relativePath")==a->getStringAttribute("relativePath"));
    auto sessionXml=AudioProcessor::getXmlFromBinary(session.getData(),int(session.getSize()));
    UI_EXPECT(sessionXml && !sessionXml->hasAttribute("relativePath"));
    for(auto* layer:sessionXml->getChildIterator())
        if(layer->hasTagName("layer"))UI_EXPECT(!layer->hasAttribute("relativePath"));

    UI_EXPECT(copy.getParentDirectory().createDirectory().wasOk() && original.copyDirectoryTo(copy));
    // Same filename and layout, different samples' mapping. MIDI distinguishes the two copies.
    UI_EXPECT(movedBank.getChildFile("Mapping/Alternance.inc").replaceWithText(mapping(67)));
    auto instance=std::make_unique<Plugin>();
    auto& p=*instance;
    p.prepareToPlay(44100,256);p.setNonRealtime(true);
    p.toggleFavourite(4);p.setLanguage(false);
    UI_EXPECT(p.loadPreset(movedPreset) && waitLoad(p) && p.paths==movedPaths);
    UI_EXPECT(p.mix.layer[0].solo && p.mix.layer[1].pan==27 && p.favs==StringArray{names[4]} && !p.french);
    UI_EXPECT(play(p,60)==0.f && play(p,67)>.001f);

    const File variant=movedPreset.getSiblingFile("Variation.reborn");
    // Absolute-only disk presets and DAW sessions keep the original A bank.
    UI_EXPECT(variant.replaceWithData(legacy.getData(),legacy.getSize()));
    UI_EXPECT(p.loadPreset(variant) && waitLoad(p) && p.paths==originalPaths);
    p.setStateInformation(session.getData(),int(session.getSize()));
    UI_EXPECT(waitLoad(p) && p.paths==originalPaths && p.french && p.favs.isEmpty());

    XmlElement rootOnly(*xml);
    rootOnly.deleteAllChildElementsWithTagName("layer");
    UI_EXPECT(writeXml(variant,rootOnly) && p.loadPreset(variant) && waitLoad(p));
    UI_EXPECT(p.paths[0]==movedPaths[0] && p.paths[1].isEmpty() && p.paths[3].isEmpty());
    rootOnly.removeAttribute("relativePath");
    UI_EXPECT(writeXml(variant,rootOnly) && p.loadPreset(variant) && waitLoad(p));
    UI_EXPECT(p.paths[0]==originalPaths[0]);

    XmlElement portableOnly(*xml);
    portableOnly.removeAttribute("bank");
    portableOnly.getChildByName("layer")->removeAttribute("path");
    UI_EXPECT(writeXml(variant,portableOnly) && p.loadPreset(variant) && waitLoad(p) && p.paths==movedPaths);

    // Transport between the two desktop OSes: the old volume syntax need not be native.
    XmlElement foreign(*xml);
#if JUCE_WINDOWS
    const String foreignPath="/Volumes/Concert/Alternance.sfz";
#else
    const String foreignPath="Q:\\Concert\\Alternance.sfz";
#endif
    foreign.setAttribute("bank",foreignPath);
    foreign.getChildByName("layer")->setAttribute("path",foreignPath);
    UI_EXPECT(writeXml(variant,foreign) && p.loadPreset(variant) && waitLoad(p) && p.paths==movedPaths);

    XmlElement malformed(*xml);
    // An absolute path in the relative field must not redirect A to another bank.
    malformed.getChildByName("layer")->setAttribute("relativePath",movedPaths[0]);
    UI_EXPECT(writeXml(variant,malformed) && p.loadPreset(variant) && waitLoad(p));
    UI_EXPECT(p.paths==originalPaths);

    // A present SFZ with a missing sample must report the broken local kit,
    // even while the old absolute bank and all of its audio are still available.
    const File soft=movedBank.getChildFile("Soft.wav"), offline=soft.getSiblingFile("Offline.wav");
    UI_EXPECT(soft.moveFileTo(offline));
    UI_EXPECT(p.loadPreset(movedPreset) && !waitLoad(p) && p.paths==originalPaths);
    UI_EXPECT(p.status.contains("Soft.wav") && offline.moveFileTo(soft));

    // The originals of all project-local assets now disappear. The shared D bank stays put.
    UI_EXPECT(original.moveFileTo(root.getChildFile("Archived")));
    UI_EXPECT(p.loadPreset(movedPreset) && waitLoad(p) && p.paths==movedPaths);
    UI_EXPECT(play(p,67)>.001f);
    MemoryBlock beforeFailure,afterFailure;
    p.getStateInformation(beforeFailure);
    XmlElement broken(*xml);
    auto* first=broken.getChildByName("layer");
    first->setAttribute("path",names[2]);
    first->removeAttribute("relativePath");
    auto* fourth=first;
    for(int i=0;i<3 && fourth!=nullptr;++i)fourth=fourth->getNextElementWithTagName("layer");
    UI_EXPECT(fourth!=nullptr);
    fourth->setAttribute("path",root.getChildFile("Missing.sfz").getFullPathName());
    fourth->setAttribute("relativePath","../Banks/Missing.sfz");
    UI_EXPECT(writeXml(variant,broken) && p.loadPreset(variant) && !waitLoad(p));
    p.getStateInformation(afterFailure);
    UI_EXPECT(beforeFailure==afterFailure && p.paths==movedPaths && p.engine.notes[67].down);
    UI_EXPECT(p.status.contains("Missing.sfz") && p.status.contains("Couche D"));
    // The sample may still sound from memory after its SFZ disappears.
    // Reopening the disk preset must detect the missing bank even on the same path.
    const File resident(movedPaths[0]);
    UI_EXPECT(resident.moveFileTo(resident.getSiblingFile("Removed.sfz")));
    UI_EXPECT(!p.loadPreset(movedPreset) && p.status.contains("Couche A")
              && p.status.contains("Alternance.sfz"));
    p.getStateInformation(afterFailure);
    UI_EXPECT(beforeFailure==afterFailure && p.engine.notes[67].down);

    // Finish a delayed, valid disk read after the musician selected another bank.
    rootOnly.setAttribute("bank",names[3]);
    UI_EXPECT(writeXml(variant,rootOnly));
    const auto stale=p.beginPresetOpen(variant);
    MemoryBlock buffered;
    UI_EXPECT(variant.loadFileAsData(buffered));
    p.load(names[2]);
    UI_EXPECT(waitLoad(p) && p.paths[0]==names[2]);
    const String currentStatus=p.status;
    UI_EXPECT(!p.readState(buffered.getData(),int(buffered.getSize()),true,&stale));
    UI_EXPECT(p.paths[0]==names[2] && p.requested==p.paths && p.status==currentStatus);
    return true;
}
}
