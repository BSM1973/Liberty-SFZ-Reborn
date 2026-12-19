#pragma once

// Invoked after the OS installer runs. Only the private test directory is writable.
void verifyIsolatedLibrary(const File& installed,const File& temp,const String& glass){
    const auto folder=temp.getChildFile("Libraries");
    require(folder.createDirectory().wasOk(),"Cannot create isolated library directory");
    const auto canonical=std::filesystem::canonical(std::filesystem::u8path(folder.getFullPathName().toStdString()));
    const File root(String::fromUTF8(canonical.u8string().c_str()));
    const auto copy=root.getChildFile("glass-studio");
    require(installed.copyDirectoryTo(copy),"Cannot copy the installed library for validation");
    const auto mapping=copy.getChildFile("Content/GlassKeys.sfz");
    const auto sample=copy.getChildFile("Content/Soft.wav");
    const auto extra=copy.getChildFile("Content/Personal.wav");
    require(sample.copyFileTo(extra),"Cannot stage private sample fixture");
    {
        ExpansionContent::Snapshot scan(root);
        require(scan.acceptedLibraries().contains("Glass Studio") && scan.invalidLibraries().isEmpty() && scan.untrustedLibraries().isEmpty(),
                "Installed library diagnostics disagree with its accepted signature");
        require(scan.contains(glass) && !scan.sourceFor(glass).empty(),"Copy of the installed library was not recognised");
        const auto verified=scan.sampleFor(glass,"Soft.wav");
        require(scan.isInstalledAsset(verified) && !scan.isInstalledAsset(extra),"Incorrect trusted sample membership");
        bool denied=false;
        try{denied=!scan.sampleFor(glass,"Personal.wav").existsAsFile();}
        catch(const std::exception&){denied=true;}
        require(denied,"Unlisted sample was accepted from inside a pack");
    }

    require(mapping.appendText("\n// changed\n") && sample.appendData("x",1),"Cannot stage changed content");
    {
        ExpansionContent::Snapshot scan(root);
        bool mappingDenied=false, sampleDenied=false;
        try{mappingDenied=scan.sourceFor(glass).empty();} catch(const std::exception&){mappingDenied=true;}
        try{sampleDenied=!scan.sampleFor(glass,"Soft.wav").existsAsFile();} catch(const std::exception&){sampleDenied=true;}
        require(mappingDenied && sampleDenied,"Changed SFZ or sample passed the pack integrity check");
    }

    const auto manifest=copy.getChildFile("manifest.json");
    const auto text=manifest.loadFileAsString();
    require(text.contains("Glass Studio")
            && manifest.replaceWithText(text.replace("Glass Studio","Unpublished Library"))
            && copy.getChildFile("manifest.sig").replaceWithData("invalid",7),"Cannot stage unsigned catalogue change");
    ExpansionContent::Snapshot rejected(root);
    require(!rejected.contains(glass) && rejected.untrustedLibraries().contains("glass-studio")
            && rejected.invalidLibraries().isEmpty(),"A rejected manifest was incorrectly reported or accepted");
    require(manifest.deleteFile(),"Cannot stage incomplete installation");
    const ExpansionContent::Snapshot incomplete(root);
    require(!incomplete.contains(glass) && incomplete.invalidLibraries().contains("glass-studio")
            && incomplete.untrustedLibraries().isEmpty(),"An incomplete installation was not identified");
}

// First half of the two-process test. A DAW may autosave a session while the
// buyer is still looking for the library installer.
void beforeExpansionInstall(const File& stateFile){
    const String glass="pack:glass-studio/GlassKeys.sfz";
    auto player=std::make_unique<Plugin>();
    player->prepareToPlay(48000,256);
    require(!player->library.contains(glass),"Pre-install test requires a clean machine");
    const auto previous=player->paths;
    auto host=snapshot(*player);
    host->setAttribute("bank",glass);
    auto* layer=host->getChildByName("layer");
    layer->setAttribute("path",glass);
    layer->setAttribute("pan",27);
    const auto original=encode(*host);
    player->setStateInformation(original.getData(),int(original.getSize()));
    waitForWorker(*player);
    require(player->paths==previous && player->status.contains("glass-studio")
            && !player->getRelinkRequest(),"Missing expansion displaced the playing sound");
    MemoryBlock autosave;
    player->getStateInformation(autosave);
    const auto saved=AudioProcessor::getXmlFromBinary(autosave.getData(),int(autosave.getSize()));
    require(saved && saved->getStringAttribute("bank")==glass
            && saved->getChildByName("layer")->getStringAttribute("path")==glass
            && saved->getChildByName("layer")->getIntAttribute("pan")==27,
            "DAW autosave lost the unavailable expansion or its layer settings");
    require(stateFile.replaceWithData(autosave.getData(),autosave.getSize()),"Cannot persist pre-install host session");
    player->load(names[1]);
    waitForWorker(*player);
    require(player->paths[0]==names[1] && snapshot(*player)->getStringAttribute("bank")==names[1],
            "Explicit sound change did not supersede the missing expansion");
}

void installedExpansion(const File& temp,const File& preinstallState){
    const String glass="pack:glass-studio/GlassKeys.sfz";
    const String alternance="pack:glass-studio/Alternance.sfz";
    const auto installed=ExpansionContent::rootDirectory().getChildFile("glass-studio");
    require(installed.getChildFile("manifest.json").existsAsFile(),"Glass Studio has not been installed");

    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(48000,256);
    p.setNonRealtime(true);
    const auto index=p.library.indexOf(glass);
    require(index>=0 && p.library.contains(alternance) && p.label(index)=="GlassKeys"
            && ExpansionContent::libraryName(glass)=="Glass Studio","Installed sounds missing or incorrectly labelled");
    if(preinstallState!=File{}){
        MemoryBlock saved;
        require(preinstallState.loadFileAsData(saved) && !saved.isEmpty(),"Missing pre-install host session");
        p.setStateInformation(saved.getData(),int(saved.getSize()));
        waitForWorker(p);
        require(p.paths[0]==glass && p.mix.layer[0].pan==27.f && play(p,60)>.0001f,
                "Installing the library did not recover the DAW's autosaved sound");
        p.load(names[0]);
        waitForWorker(p);
    }
    {
        std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
        editor->setSize(1866,1252);
        // The editor now also contains two hidden TextEditors for keyswitches.
        // Identify the library search by its stable component ID, not child order.
        auto* search=dynamic_cast<TextEditor*>(editor->findChildWithID("library-search"));
        auto* switchNote=editor->findChildWithID("keyswitch-note");
        auto* switchName=editor->findChildWithID("keyswitch-name");
        require(search && search->isVisible(),"Missing visible library search field");
        require(switchNote && switchName && !switchNote->isVisible() && !switchName->isVisible(),
                "Keyswitch editor fields leaked into the library browser");
        search->setText("Glass Studio GlassKeys");
        const auto image=editor->createComponentSnapshot(editor->getLocalBounds());
        require(image.isValid(),"Cannot render the installed library browser");
        const auto point=Point<float>(187,522)*(editor->getWidth()/1866.f);
        const auto now=Time::getCurrentTime();
        const MouseEvent select(Desktop::getInstance().getMainMouseSource(),point,ModifierKeys::leftButtonModifier,
                                1,0,0,0,0,editor.get(),editor.get(),now,point,now,1,false);
        editor->mouseDown(select);
        editor->mouseUp(select);
    }
    waitForWorker(p);
    require(p.paths[0]==glass && p.status=="READY",
            "Library search did not select installed GlassKeys: "+p.paths[0]+" / "+p.status);
    require(play(p,21)<1.e-7f,"Installed GlassKeys played outside its MIDI range");
    require(play(p,60)>.0001f,"Installed GlassKeys did not play MIDI note 60");
    const auto external=temp.getChildFile("Personal.sfz");
    require(installed.getChildFile("Content/GlassKeys.sfz").copyFileTo(external),"Cannot stage external bank");
    require(p.addReferences({external.getFullPathName()}).isEmpty(),"External SFZ accepted as an installed bank");
    p.load(external.getFullPathName());
    waitForWorker(p);
    require(p.paths[0]==glass && !p.getRelinkRequest(),"Rejected import displaced active expansion");

    const Plugin::Paths selection{glass,alternance};
    p.loadSet(selection,{});
    waitForWorker(p);
    require(p.paths==selection,"Installed library could not serve two layers");
    p.mix.layer[0].pan=27.f;
    p.publish();
    p.toggleFavourite(index);
    const auto preset=temp.getChildFile("My Glass Studio.reborn");
    require(p.savePreset(preset),"Cannot save expansion preset");
    const auto session=snapshot(p);
    require(session->getStringAttribute("bank")==glass
            && !session->toString().contains(installed.getFullPathName()),"Session contains a physical library path");

    auto second=std::make_unique<Plugin>();
    second->prepareToPlay(48000,256);
    second->setNonRealtime(true);
    require(second->loadPreset(preset),"Cannot reopen expansion preset");
    waitForWorker(*second);
    require(second->paths==selection && second->mix.layer[0].pan==27.f,"Expansion preset lost layer assignments");
    const auto state=encode(*session);
    second->setStateInformation(state.getData(),int(state.getSize()));
    waitForWorker(*second);
    require(second->paths==selection && second->favs.contains(glass) && play(*second,60)>.0001f,
            "Session failed to restore playing expansion layers and favourite");

    const String missing="pack:missing-test-library/Piano.sfz";
    session->setAttribute("bank",missing);
    session->getChildByName("layer")->setAttribute("path",missing);
    const auto unavailable=encode(*session);
    second->setStateInformation(unavailable.getData(),int(unavailable.getSize()));
    waitForWorker(*second);
    require(second->paths==selection && !second->getRelinkRequest()
            && second->status.contains("missing-test-library"),"Missing library did not preserve the active sound or identify its installer");

    verifyIsolatedLibrary(installed,temp,glass);
}

