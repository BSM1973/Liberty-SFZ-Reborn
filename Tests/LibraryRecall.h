#pragma once

namespace reborn {
static bool libraryRecall() {
    StereoExample example;
    UI_EXPECT(example.write());
    const String bank=example.bank.getFullPathName();
    const File offlineBank=example.dir.getChildFile("Offline Library.sfz");
    UI_EXPECT(example.bank.copyFileTo(offlineBank));
    const String offline=offlineBank.getFullPathName();
    const File previousBank=example.dir.getChildFile("Previous.sfz");
    UI_EXPECT(previousBank.replaceWithText("<region> sample=Pulse.wav key=60 offset=48000 end=150000"));
    const String previous=previousBank.getFullPathName();
    const Plugin::Paths restoredPaths{bank,names[1]};
    StringArray restoredCatalog=names;
    restoredCatalog.add(offline);
    restoredCatalog.add(bank);
    const StringArray restoredStars{offline,names[3]};

    MemoryBlock session,preset;
    {
        auto source=std::make_unique<Plugin>();
        source->addReferences(StringArray{offline,bank,offline});
        source->loadSet(restoredPaths,{});
        UI_EXPECT(waitLoad(*source) && source->library==restoredCatalog);
        source->favs=restoredStars;
        source->french=false;
        source->settings.reverse=true;
        source->params[Cutoff]->setValueNotifyingHost(.23f);
        source->getStateInformation(session);
        source->writeState(preset,true);
    }
    UI_EXPECT(offlineBank.deleteFile());

    auto instance=std::make_unique<Plugin>();
    auto& p=*instance;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    p.load(previous);
    UI_EXPECT(waitLoad(p));
    p.favs.add(previous);
    const auto originalPaths=p.paths;
    const auto originalCatalog=p.library,originalStars=p.favs;
    const auto originalCutoff=p.params[Cutoff]->getValue();
    auto stillOriginal=[&] {
        return p.paths==originalPaths && p.requested==originalPaths &&
               p.library==originalCatalog && p.favs==originalStars && p.french &&
               !p.settings.reverse && p.params[Cutoff]->getValue()==originalCutoff;
    };

    auto xml=AudioProcessor::getXmlFromBinary(session.getData(),int(session.getSize()));
    UI_EXPECT(xml!=nullptr);
    // Encounter saved files and favourites before rejecting an incomplete set of layers.
    XmlElement malformed(*xml);
    malformed.deleteAllChildElementsWithTagName("layer");
    malformed.createNewChildElement("layer")->setAttribute("path",bank);
    MemoryBlock data;
    AudioProcessor::copyXmlToBinary(malformed,data);
    p.setStateInformation(data.getData(),int(data.getSize()));
    UI_EXPECT(stillOriginal());

    AudioBuffer<float> out(2,256);
    MidiBuffer midi;
    midi.addEvent(MidiMessage::noteOn(1,60,.8f),0);
    p.processBlock(out,midi);
    UI_EXPECT(p.engine.notes[60].down && out.getMagnitude(1,0,256)>.00001f);
    // Layer A can decode; if layer B fails, A, its running note and the host parameters survive.
    auto* a=xml->getChildByName("layer");
    auto* b=a!=nullptr?a->getNextElementWithTagName("layer"):nullptr;
    UI_EXPECT(b!=nullptr);
    b->setAttribute("path",offline);
    AudioProcessor::copyXmlToBinary(*xml,data);
    p.setStateInformation(data.getData(),int(data.getSize()));
    UI_EXPECT(!waitLoad(p) && stillOriginal());
    UI_EXPECT(p.status.contains("Couche B") && p.status.contains(offlineBank.getFileName()));
    p.processBlock(out,midi);
    UI_EXPECT(p.engine.notes[60].down && out.getMagnitude(1,0,256)>.00001f);

    // Both requests enter before the worker can commit either of them.
    MemoryBlock originalState,pendingState;
    p.getStateInformation(originalState);
    {
        ScopedLock guard(p.ui);
        p.setStateInformation(session.getData(),int(session.getSize()));
        p.getStateInformation(pendingState);
        UI_EXPECT(pendingState==originalState);
        p.load(names[2]);
    }
    UI_EXPECT(waitLoad(p));
    UI_EXPECT(p.paths[0]==names[2] && p.paths[1].isEmpty() && p.requested==p.paths);
    UI_EXPECT(p.library==originalCatalog && p.favs==originalStars && p.french);
    UI_EXPECT(!p.settings.reverse && p.params[Cutoff]->getValue()==originalCutoff);

    // Presets recall the active instruments while retaining this instance's catalogue and stars.
    p.readState(preset.getData(),int(preset.getSize()),true);
    UI_EXPECT(waitLoad(p));
    StringArray merged=originalCatalog;
    merged.add(bank);
    UI_EXPECT(p.paths==restoredPaths && p.library==merged && p.favs==originalStars && p.french);
    UI_EXPECT(p.settings.reverse && p.params[Cutoff]->getValue()!=originalCutoff);

    // Same active layers, different session library. Inactive offline files retain their order.
    const float savedCutoff=p.params[Cutoff]->getValue();
    p.params[Cutoff]->setValueNotifyingHost(.89f);
    const float editedCutoff=p.params[Cutoff]->getValue();
    {
        ScopedLock guard(p.ui);
        p.setStateInformation(session.getData(),int(session.getSize()));
        UI_EXPECT(p.params[Cutoff]->getValue()==editedCutoff && p.french);
        UI_EXPECT(p.library==merged && p.favs==originalStars);
    }
    UI_EXPECT(waitLoad(p) && p.params[Cutoff]->getValue()==savedCutoff);
    UI_EXPECT(p.paths==restoredPaths && p.requested==p.paths && p.library==restoredCatalog);
    UI_EXPECT(p.favs==restoredStars && !p.french && p.selected==restoredCatalog.indexOf(bank));
    MemoryBlock savedAgain;
    p.getStateInformation(savedAgain);
    p.load(names[0]);
    UI_EXPECT(waitLoad(p));
    p.setStateInformation(savedAgain.getData(),int(savedAgain.getSize()));
    UI_EXPECT(waitLoad(p) && p.library==restoredCatalog && p.favs==restoredStars && p.paths==restoredPaths);
    return true;
}
}
