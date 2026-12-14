#pragma once

namespace reborn {
bool EditorTest::portableExample(const File& examples,const File& destination) {
    const auto banks=destination.getChildFile("Banks");
    const auto preset=destination.getChildFile("Presets/Glass Split.reborn");
    UI_EXPECT(preset.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(banks.getChildFile("Mapping").createDirectory().wasOk());
    for (const char* name : {"GlassKeys.sfz","Alternance.sfz","Mapping/Alternance.inc","Soft.wav","Bright.wav"})
        UI_EXPECT(examples.getChildFile(name).copyFileTo(banks.getChildFile(name)));

    {
        auto author=std::make_unique<Plugin>();
        author->load(banks.getChildFile("GlassKeys.sfz").getFullPathName(),0);
        UI_EXPECT(waitLoad(*author));
        author->load(banks.getChildFile("Alternance.sfz").getFullPathName(),1);
        UI_EXPECT(waitLoad(*author));
        author->mix.layer[0].hi=59;
        author->mix.layer[1].lo=60;
        author->publish();
        UI_EXPECT(author->savePreset(preset));
    }

    // The distributed preset needs only relative references. Ordinary user
    // saves additionally retain their original bank locations as fallbacks.
    MemoryBlock data;
    UI_EXPECT(preset.loadFileAsData(data));
    auto xml=AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize()));
    UI_EXPECT(xml && xml->getStringAttribute("relativePath")=="../Banks/GlassKeys.sfz");
    xml->removeAttribute("bank");
    for (auto* layer : xml->getChildIterator()) {
        if (layer->hasTagName("layer") && layer->hasAttribute("relativePath"))
            layer->removeAttribute("path");
    }
    UI_EXPECT(!xml->toString().contains(destination.getFullPathName()));
    AudioProcessor::copyXmlToBinary(*xml,data);
    UI_EXPECT(preset.replaceWithData(data.getData(),data.getSize()));

    // Reopen the exact kit in another directory and play one note on either
    // side of the split. Reset the voices between notes to isolate each layer.
    const auto moved=File::getSpecialLocation(File::tempDirectory)
                         .getNonexistentChildFile("Liberty-Portable-Example","",false);
    const ScopeGuard cleanup{[&]{moved.deleteRecursively();}};
    UI_EXPECT(destination.copyDirectoryTo(moved));
    auto auditionKit=[&](const File& expectedBanks,bool renamed,const File& audioFolder=File{}) {
        auto player=std::make_unique<Plugin>();
        player->prepareToPlay(44100,256);
        player->setNonRealtime(true);
        Editor editor(*player);
        StringArray dropped{moved.getChildFile("Presets/Glass Split.reborn").getFullPathName()};
        UI_EXPECT(editor.isInterestedInFileDrag(dropped));
        editor.filesDropped(dropped,0,0);
        if (renamed) {
            UI_EXPECT(!waitLoad(*player));
            const auto missing=player->getRelinkRequest();
            UI_EXPECT(missing && player->relinkFolder(missing->token,expectedBanks));
        }
        if (audioFolder!=File{}) {
            for(int layer : {0,1}) {
                UI_EXPECT(!waitLoad(*player));
                const auto next=player->getRelinkRequest();
                UI_EXPECT(next && next->bankLocated && next->layer==layer && next->sample.isNotEmpty());
                UI_EXPECT(player->relinkSampleFolder(next->token,audioFolder));
            }
        }
        UI_EXPECT(waitLoad(*player) && !player->getRelinkRequest());
        UI_EXPECT(player->paths[0]==expectedBanks.getChildFile("GlassKeys.sfz").getFullPathName());
        UI_EXPECT(player->paths[1]==expectedBanks.getChildFile("Alternance.sfz").getFullPathName());
        UI_EXPECT(player->paths[2].isEmpty() && player->paths[3].isEmpty());
        UI_EXPECT(player->mix.layer[0].hi==59 && player->mix.layer[1].lo==60);
        AudioBuffer<float> audio(2,256);
        for (int note : {59,60}) {
            player->panic.store(true);
            MidiBuffer midi;
            midi.addEvent(MidiMessage::noteOn(1,note,.85f),0);
            player->processBlock(audio,midi);
            for (int layer=0;layer<4;++layer)
                UI_EXPECT(player->rack.part[layer].notes[note].down==(layer==(note<60?0:1)));
            UI_EXPECT(audio.getMagnitude(0,256)>.0001f);
        }
        UI_EXPECT(player->rack.part[1].region==0);
        MidiBuffer repeated;
        repeated.addEvent(MidiMessage::noteOff(1,60),0);
        repeated.addEvent(MidiMessage::noteOn(1,60,.85f),1);
        player->processBlock(audio,repeated);
        UI_EXPECT(player->rack.part[1].region==1 && audio.getMagnitude(0,256)>.0001f);
        return true;
    };
    const auto movedBanks=moved.getChildFile("Banks");
    UI_EXPECT(auditionKit(movedBanks,false));
    const auto concert=moved.getChildFile("Banques concert");
    UI_EXPECT(movedBanks.moveFileTo(concert));
    UI_EXPECT(auditionKit(concert,true));
    const auto audio=moved.getChildFile("Prises audio");
    UI_EXPECT(audio.createDirectory().wasOk());
    for(const char* wave : {"Soft.wav","Bright.wav"})
        UI_EXPECT(concert.getChildFile(wave).moveFileTo(audio.getChildFile(wave)));
    UI_EXPECT(auditionKit(concert,true,audio));
    return true;
}
}
