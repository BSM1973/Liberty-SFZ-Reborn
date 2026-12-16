#pragma once

// Called only by the hosted Mac integration test. Start the plugin before the
// installer to exercise the catalogue that was already open in the musician's DAW.
void checkPublisherInstallation(const File& fixture) {
    require(SystemStats::getEnvironmentVariable("RUNNER_ENVIRONMENT", "") == "github-hosted"
            && SystemStats::getEnvironmentVariable("GITHUB_ACTIONS", "") == "true",
            "Test installation requires a disposable GitHub runner");

    auto player = std::make_unique<Plugin>();
    player->prepareToPlay(48000, 256);
    player->setNonRealtime(true);
    waitForWorker(*player);
    const auto previousPaths = player->paths;
    const auto root = ExpansionContent::rootDirectory();
    require(!root.getChildFile("piano-feutre").exists(), "Test bank already installed");
    const auto other = root.getChildFile("fixture-foreign");
    require(other.getChildFile("manifest.sig").existsAsFile(), "Missing foreign publisher fixture");

    const String entry = fixture.getChildFile("entry-path").loadFileAsString().trimEnd();
    const String bank = "pack:piano-feutre/" + entry;
    const String foreign = "pack:fixture-foreign/" + entry;
    require(entry.isNotEmpty() && !player->library.contains(bank) && !player->library.contains(foreign),
            "Wrong initial customer catalogue");
    const File package(fixture.getChildFile("installer-path").loadFileAsString());
    require(package.existsAsFile(), "Publisher package missing");
    const auto canonicalPackage = std::filesystem::canonical(std::filesystem::u8path(package.getFullPathName().toStdString()));
    const auto canonicalFixture = std::filesystem::canonical(std::filesystem::u8path(fixture.getFullPathName().toStdString()));
    const auto relative = canonicalPackage.lexically_relative(canonicalFixture);
    require(!relative.empty() && *relative.begin() != "..", "Installer outside the test fixture");
    ChildProcess installer;
    require(installer.start(StringArray{"/usr/bin/sudo", "-n", "/usr/sbin/installer", "-pkg",
            package.getFullPathName(), "-target", "/"}), "Could not run macOS Installer");
    const auto log = installer.readAllProcessOutput();
    require(installer.waitForProcessToFinish(30000) && installer.getExitCode() == 0, log);

    // Keep the installed manifest's exact Unicode spelling, as the browser does.
    player->refreshLibraries();
    require(player->library.contains(bank) && ExpansionContent::libraryName(bank) == String::fromUTF8("Piano feutré")
            && !player->library.contains(foreign), "Refresh failed to distinguish the two publishing identities");
    require(player->paths == previousPaths, "Refreshing the browser changed the playing sound");
    player->load(bank);
    waitForWorker(*player);
    require(player->paths[0] == bank && play(*player, 21) < .0000001f && play(*player, 60) > .0001f,
            "The installed SFZ did not play its mapped WAV");

    MemoryBlock state;
    player->getStateInformation(state);
    player.reset();
    auto reopened = std::make_unique<Plugin>();
    reopened->prepareToPlay(48000, 256);
    reopened->setNonRealtime(true);
    reopened->setStateInformation(state.getData(), int(state.getSize()));
    waitForWorker(*reopened);
    require(reopened->paths[0] == bank && play(*reopened, 60) > .0001f, "Recalled project lost its signed bank");
}
