#pragma once

namespace reborn {
bool EditorTest::libraryHostChanges(const File& examples) {
    // Model a host that saves the session as soon as the plug-in marks it dirty.
    struct Host final : AudioProcessorListener {
        explicit Host(Plugin& processor) : proc(processor) { proc.addListener(this); }
        ~Host() override { proc.removeListener(this); }
        Plugin& proc;
        std::atomic<bool> wrongThread{false};
        MemoryBlock saved;
        int calls=0;
        void audioProcessorParameterChanged(AudioProcessor*,int,float) override {}
        void audioProcessorChanged(AudioProcessor*,const ChangeDetails& changes) override {
            if(!changes.nonParameterStateChanged)return;
            if(!MessageManager::getInstance()->isThisTheMessageThread()){
                wrongThread.store(true);
                return;
            }
            ++calls;
            proc.getStateInformation(saved);
        }
        bool check(bool expectChange) {
            MessageManager::getInstance()->runDispatchLoopUntil(25);
            MemoryBlock now;
            proc.getStateInformation(now);
            const bool ok=!wrongThread.load() && (expectChange ? calls>0 && saved==now : calls==0);
            calls=0;
            return ok;
        }
    };

    auto processor=std::make_unique<Plugin>();
    auto& p=*processor;
    p.prepareToPlay(44100,256);
    Editor editor(p);
    editor.setSize(1866,1252);
    Host host(p);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto drop=[&](const StringArray& files){editor.filesDropped(files,0,0);};
    const auto glass=examples.getChildFile("GlassKeys.sfz").getFullPathName();
    const auto alternate=examples.getChildFile("Alternance.sfz").getFullPathName();
    const auto missing=examples.getChildFile("Missing-Library-Test-File.sfz").getFullPathName();

    click({1610,177});
    UI_EXPECT(p.french && host.check(false));
    click({1750,177});
    UI_EXPECT(!p.french && host.check(true));
    click({1750,177});
    UI_EXPECT(host.check(false));
    click({332,522});
    UI_EXPECT(p.favs==StringArray{names[0]} && host.check(true));
    click({1790,278});
    UI_EXPECT(p.favs.isEmpty() && host.check(true));

    drop({glass});
    UI_EXPECT(waitLoad(p) && p.paths[0]==glass && host.check(true));
    // Adding a reference can change only the library: A already plays GlassKeys.
    drop({glass,alternate});
    UI_EXPECT(waitLoad(p) && p.library.contains(alternate) && p.paths[0]==glass && host.check(true));
    drop({glass,alternate});
    UI_EXPECT(waitLoad(p) && host.check(false));
    click({1790,278});
    UI_EXPECT(p.favs==StringArray{glass} && host.check(true));

    click({1260,177});click({449,437});
    UI_EXPECT(editor.tab==5 && editor.target==1 && host.check(false));
    drop({alternate});
    UI_EXPECT(waitLoad(p) && p.paths[0]==glass && p.paths[1]==alternate && host.check(true));
    const MemoryBlock session=host.saved;
    MemoryBlock preset;
    p.writeState(preset,true);
    UI_EXPECT(host.check(false));

    editor.assignSound(missing);
    UI_EXPECT(!waitLoad(p) && p.paths[1]==alternate && !p.library.contains(missing) && host.check(false));
    click({1390,437});
    UI_EXPECT(waitLoad(p) && p.paths[1].isEmpty() && host.check(true));
    click({1390,437});
    UI_EXPECT(waitLoad(p) && host.check(false));
    p.readState(preset.getData(),int(preset.getSize()),true);
    UI_EXPECT(waitLoad(p) && p.paths[1]==alternate && host.check(true));
    p.readState(preset.getData(),int(preset.getSize()),true);
    UI_EXPECT(waitLoad(p) && host.check(false));

    // Same layers, changed sound: applying a preset can modify only DSP settings.
    click({84,177});click(editor.reverseButton().getCentre());
    UI_EXPECT(p.settings.reverse);
    // Discard any notification for the independent edit before testing preset recall.
    MessageManager::getInstance()->runDispatchLoopUntil(25);
    host.calls=0;
    p.readState(preset.getData(),int(preset.getSize()),true);
    UI_EXPECT(waitLoad(p) && !p.settings.reverse && host.check(true));

    // A DAW restore can arrive before a queued user edit reaches its listener.
    // Once restored, that pending edit must not mark the reopened session dirty.
    click({1610,177});
    UI_EXPECT(p.french);
    host.calls=0;
    p.setStateInformation(session.getData(),int(session.getSize()));
    UI_EXPECT(waitLoad(p) && !p.french && host.check(false));

    auto restored=std::make_unique<Plugin>();
    Host restoredHost(*restored);
    restored->setStateInformation(session.getData(),int(session.getSize()));
    UI_EXPECT(waitLoad(*restored) && restored->paths==p.paths && restored->library==p.library);
    UI_EXPECT(restored->favs==StringArray{glass} && !restored->french && restoredHost.check(false));
    return true;
}
}
