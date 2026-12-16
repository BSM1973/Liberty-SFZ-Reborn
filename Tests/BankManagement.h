#pragma once

// These commands exercise the OS-installed demo on disposable GitHub runners.
void requireManagementRunner() {
    require(SystemStats::getEnvironmentVariable("RUNNER_ENVIRONMENT", "") == "github-hosted"
            && SystemStats::getEnvironmentVariable("GITHUB_ACTIONS", "") == "true",
            "Library management integration requires a disposable hosted runner");
}

LibraryManagement::Library managementPack(const String& id) {
    for (const auto& pack : LibraryManagement::libraries())
        if (pack.id == id) return pack;
    throw std::runtime_error(("Missing manageable library: " + id).toStdString());
}

void checkLeftLibraryButtons(Plugin& player) {
    player.setLanguage(true);
    const auto beforeCancel = player.paths;
    auto& look = LookAndFeel::getDefaultLookAndFeel();
    const auto native = look.isUsingNativeAlertWindows();
    look.setUsingNativeAlertWindows(false);
    const ScopeGuard restore{[&look, native] { look.setUsingNativeAlertWindows(native); }};
    const auto editor = std::unique_ptr<AudioProcessorEditor>(player.createEditor());
    editor->setSize(1024, 687); // Fits a 13-inch screen. The artwork is scaled to this width.
    require(editor->createComponentSnapshot(editor->getLocalBounds()).isValid(), "Compact library panel did not render");
    auto click = [&](int x, int y) {
        const auto point = Point<float>(float(x), float(y)) * (editor->getWidth() / 1866.f);
        const auto now = Time::getCurrentTime();
        const MouseEvent event(Desktop::getInstance().getMainMouseSource(), point, ModifierKeys::leftButtonModifier,
                               1, 0, 0, 0, 0, editor.get(), editor.get(), now, point, now, 1, false);
        editor->mouseDown(event);
        editor->mouseUp(event);
        const auto deadline = Time::getMillisecondCounterHiRes() + 3000;
        while (Time::getMillisecondCounterHiRes() < deadline) {
            MessageManager::getInstance()->runDispatchLoopUntil(10);
            if (auto* alert = dynamic_cast<AlertWindow*>(Component::getCurrentlyModalComponent()))
                return alert;
        }
        throw std::runtime_error("No JUCE alert after clicking the compact library toolbar");
    };

    // There is only one installed library on this runner. Reorder explains the
    // missing second library; Remove instead opens the named confirmation.
    auto* reorder = click(280, 920);
    require(reorder->getNumButtons() == 1 && reorder->getName() == String::fromUTF8("Bibliothèque"),
            "Reorder button did not open its information dialog");
    reorder->triggerButtonClick("OK");
    MessageManager::getInstance()->runDispatchLoopUntil(100);
    auto* removal = click(280, 968);
    require(removal->getNumButtons() == 2 && removal->getName().contains("Glass Studio"),
            "Remove button did not name the intended library");
    removal->triggerButtonClick("Annuler");
    MessageManager::getInstance()->runDispatchLoopUntil(100);
    require(!player.removingLibrary && player.library.contains("pack:glass-studio/GlassKeys.sfz")
            && player.paths == beforeCancel && play(player, 60) > .0001f,
            "Cancelling library removal changed the catalogue or a playing layer");
}

void removeInstalledDemo(const File& fixture) {
    requireManagementRunner();
    const auto pack = managementPack("glass-studio");
    const auto root = ExpansionContent::rootDirectory();
    require(pack.directory == root.getChildFile("glass-studio"), "Unexpected installed pack path");
    const String glass = "pack:glass-studio/GlassKeys.sfz";
    const String builtIn = "factory:Articulations.sfz";

    Plugin player;
    player.prepareToPlay(48000, 256);
    player.setNonRealtime(true);
    player.loadSet({builtIn, glass}, {});
    waitForWorker(player);
    require(player.paths[0] == builtIn && player.paths[1] == glass, "Initial layer fixture failed");
    const auto preset = fixture.getChildFile("Keep my sound.reborn");
    require(player.savePreset(preset), "Could not write user preset");
    const auto presetHash = SHA256(preset).toHexString();
    checkLeftLibraryButtons(player);

    // A personal file even inside the selected bank must not be sent to Trash.
    const auto personal = pack.directory.getChildFile("My recording.wav");
    require(!personal.exists() && personal.replaceWithText("private take"), "Cannot stage unlisted file");
    require(LibraryManagement::remove(pack, false).failed()
            && personal.loadFileAsString() == "private take" && pack.directory.getChildFile("manifest.json").existsAsFile(),
            "A folder containing personal data was removed");
    require(personal.deleteFile(), "Cannot clean test file");

    // An entry selected in the UI is revalidated if its signed catalogue was replaced.
    const auto manifest = pack.directory.getChildFile("manifest.json");
    MemoryBlock original;
    require(manifest.loadFileAsData(original) && manifest.replaceWithText("{}"), "Cannot stage stale selection");
    require(LibraryManagement::remove(pack, false).failed() && manifest.existsAsFile(),
            "Stale window authorised a changed catalogue");
    require(manifest.replaceWithData(original.getData(), original.getSize()), "Cannot restore catalogue");

    const auto neighbour = root.getChildFile("keep-unrelated").getChildFile("private.sfz");
    require(!neighbour.getParentDirectory().exists() && neighbour.getParentDirectory().createDirectory().wasOk()
            && neighbour.replaceWithText("do not remove"), "Cannot stage neighbouring library");

    require(player.beginRemovingLibrary(pack), "Could not queue library removal");
    const auto deadline = Time::getMillisecondCounterHiRes() + 30000;
    bool finished = false;
    while (!finished && Time::getMillisecondCounterHiRes() < deadline) {
        MessageManager::getInstance()->runDispatchLoopUntil(10);
        const ScopedLock lock(player.ui);
        finished = !player.removingLibrary && player.status != "LOADING";
    }
    require(finished && !pack.directory.exists() && !player.library.contains(glass),
            "Native library removal failed: " + player.status);
    require(player.paths[0] == builtIn && player.paths[1].isEmpty() && play(player, 60) > .0001f,
            "Removal changed an unrelated layer or left an active deleted bank");
    require(SHA256(preset).toHexString() == presetHash && neighbour.loadFileAsString() == "do not remove",
            "Removal affected a preset or another directory");
    require(LibraryManagement::remove(pack, false).failed(), "Stale removal succeeded twice");
}

#if JUCE_MAC
// Run once before quitting the reader and once in a new process. The fixture
// has Glass Studio (two instruments) and Piano feutré (one instrument).
void checkPublisherOrder(const File& fixture, bool reopened) {
    requireManagementRunner();
    const String glass = "pack:glass-studio/GlassKeys.sfz";
    const String piano = "pack:piano-feutre/" + fixture.getChildFile("entry-path").loadFileAsString().trimEnd();
    const auto preset = fixture.getChildFile("Library order.reborn");
    Plugin player;
    player.prepareToPlay(48000, 256);
    player.setNonRealtime(true);
    require(player.library.contains(glass) && player.library.contains(piano), "Missing ordering fixtures");
    if (reopened) {
        require(player.library.indexOf(piano) < player.library.indexOf(glass), "Order was lost on relaunch");
        require(player.loadPreset(preset), "Could not reopen saved preset after reorder");
        waitForWorker(player);
        require(player.paths[0] == piano && play(player, 60) > .0001f, "Reordering changed preset playback");
        const auto glassPack = managementPack("glass-studio");
        const auto originalPreset = SHA256(preset).toHexString();
        const auto removed = LibraryManagement::remove(glassPack, false);
        require(removed.wasOk(), removed.getErrorMessage());
        player.refreshLibraries();
        require(!player.library.contains(glass) && player.library.contains(piano) && player.paths[0] == piano
                && originalPreset == SHA256(preset).toHexString() && play(player, 60) > .0001f,
                "Deleting one library affected the other installed library or preset");
        return;
    }
    player.load(piano);
    waitForWorker(player);
    require(player.paths[0] == piano && player.savePreset(preset), "Could not save pre-reorder preset");
    player.toggleFavourite(player.library.indexOf(glass));
    const auto sample = ExpansionContent::sampleFor(glass, "Soft.wav");
    StringArray fixedPrefix, glassEntries;
    for (const auto& id : player.library) {
        if (id.startsWith("pack:glass-studio/")) glassEntries.add(id);
        else if (!id.startsWith("pack:")) fixedPrefix.add(id);
    }
    auto expected = fixedPrefix;
    expected.add(piano);
    expected.addArray(glassEntries);
    require(glassEntries.size() == 2 && player.library.indexOf(glass) < player.library.indexOf(piano),
            "Default group order does not match fixture");
    require(!player.reorderLibrary("glass-studio", -1) && !player.reorderLibrary("piano-feutre", 1),
            "Reorder beyond the ends changed the catalogue");
    require(player.reorderLibrary("piano-feutre", -1) && player.library == expected, "Pack did not move as one group");
    require(player.reorderLibrary("piano-feutre", 1) && player.library.indexOf(glass) < player.library.indexOf(piano),
            "Moving a group down failed");
    require(player.reorderLibrary("glass-studio", 1) && player.library == expected, "Moving the other group down failed");
    player.refreshLibraries();
    require(player.library == expected && player.paths[0] == piano && player.favs.contains(glass)
            && sample == ExpansionContent::sampleFor(glass, "Soft.wav") && play(player, 60) > .0001f,
            "Refresh did not preserve order, favourites, sample location and active playback");
}
#endif
