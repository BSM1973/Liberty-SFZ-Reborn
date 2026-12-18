#pragma once

// Run after the ordinary installed demo is removed so this is an actual
// external-only playback/host-recall test rather than a masked duplicate.
void checkExternalLibraries(const File& source,const File& temp) {
    requireManagementRunner();
    const auto canonical=std::filesystem::canonical(std::filesystem::u8path(temp.getFullPathName().toStdString()));
    const File root(String::fromUTF8(canonical.u8string().c_str()));
    const auto external=root.getChildFile("SSD Libraries");
    const auto internal=root.getChildFile("Isolated Internal");
    const auto bank="pack:glass-studio/GlassKeys.sfz";
    const auto fixture=source.getChildFile("glass-studio");
    require(external.createDirectory().wasOk() && internal.createDirectory().wasOk()
            && fixture.copyDirectoryTo(external.getChildFile("glass-studio"))
            && fixture.copyDirectoryTo(internal.getChildFile("glass-studio")),"Could not copy signed test library");
    {
        ExpansionContent::Snapshot both(internal,external);
        require(both.contains(bank) && both.ids().size()==2 &&
                both.duplicateLibraries().contains("glass-studio") &&
                both.sampleFor(bank,"Soft.wav").isAChildOf(internal),
                "Duplicate pack was not resolved deterministically");
    }
    const auto previous=ExpansionContent::externalDirectory();
    const ScopeGuard restore{[&]{LibraryLocation::save(previous); ExpansionContent::refresh();}};
    require(!ExpansionContent::rootDirectory().getChildFile("glass-studio").exists(),
            "External test requires the normal installed demo to be removed");
    require(!ExpansionContent::setExternalDirectory(ExpansionContent::rootDirectory()),
            "Internal catalogue incorrectly accepted as external");
    require(ExpansionContent::setExternalDirectory(external) &&
            ExpansionContent::externalDirectory()==external,"Could not persist external folder");
    auto scan=ExpansionContent::refresh();
    require(!scan->scanFailed() && !scan->externalOffline() && scan->contains(bank)
            && scan->sampleFor(bank,"Soft.wav").isAChildOf(external),
            "External-only catalogue did not resolve its signed sample");
    const auto selected=managementPack("glass-studio");
    require(selected.directory==external.getChildFile("glass-studio"),"External management resolved the wrong folder");
    MemoryBlock saved;
    {
        Plugin player;
        player.prepareToPlay(48000,256);
        player.setNonRealtime(true);
        player.load(bank);
        waitForWorker(player);
        require(player.paths[0]==bank && player.status=="READY" && play(player,60)>.0001f,
                "External bank did not play");
        player.getStateInformation(saved);
    }
    const auto offline=root.getChildFile("Disconnected SSD");
    require(external.moveFileTo(offline),"Could not simulate external disconnection");
    scan=ExpansionContent::refresh();
    require(!scan->scanFailed() && scan->externalOffline() && !scan->contains(bank)
            && ExpansionContent::externalDirectory()==external,
            "Disconnect lost the configured folder or blocked the internal catalogue");
    {
        Plugin player;
        player.prepareToPlay(48000,256);
        player.setStateInformation(saved.getData(),int(saved.getSize()));
        waitForWorker(player);
        MemoryBlock preserved;
        player.getStateInformation(preserved);
        const auto state=AudioProcessor::getXmlFromBinary(preserved.getData(),int(preserved.getSize()));
        require(state && state->getStringAttribute("bank")==bank,
                "Disconnected volume lost saved host identity");
    }
    require(offline.moveFileTo(external),"Could not simulate reconnection");
    scan=ExpansionContent::refresh();
    require(!scan->externalOffline() && scan->contains(bank),"Reconnected pack was not recognised");
    {
        Plugin reopened;
        reopened.prepareToPlay(48000,256);
        reopened.setNonRealtime(true);
        reopened.setStateInformation(saved.getData(),int(saved.getSize()));
        waitForWorker(reopened);
        require(reopened.paths[0]==bank && play(reopened,60)>.0001f,
                "Host recall did not recover external playback");
    }
    require(ExpansionContent::setExternalDirectory({}),"Could not disable external folder");
    ExpansionContent::refresh();
    require(!ExpansionContent::contains(bank) && selected.directory.exists(),
            "Disabling external location deleted a library");
    require(LibraryManagement::remove(selected,false).failed() && selected.directory.exists(),
            "Stale external selection allowed deletion after unconfiguration");
}
