#pragma once

namespace reborn {
bool EditorTest::relinkUI(const File& examples,const File& previews) {
    const auto root=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
    const ScopeGuard cleanup{[&]{root.deleteRecursively();}};
    const auto rehearsal=root.getChildFile("Rehearsal"), stage=root.getChildFile("Stage");
    const auto bankPath=String::fromUTF8("Banks/Piano des îles.sfz");
    const auto savedBank=rehearsal.getChildFile(bankPath);
    const auto presetPath="Presets/Concert.reborn";
    const auto savedPreset=rehearsal.getChildFile(presetPath);
    const auto preset=stage.getChildFile(presetPath);
    const auto original=stage.getChildFile(bankPath);
    const auto renamed=original.getSiblingFile(String::fromUTF8("Piano de tournée.sfz"));
    UI_EXPECT(savedPreset.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(savedBank.getParentDirectory().createDirectory().wasOk());
    UI_EXPECT(examples.getChildFile("Soft.wav").copyFileTo(savedBank.getSiblingFile("Soft.wav")));
    UI_EXPECT(savedBank.replaceWithText("<region> key=60 sample=Soft.wav"));
    {
        auto author=std::make_unique<Plugin>();
        Plugin::Paths paths{names[1],savedBank.getFullPathName()};
        author->loadSet(paths,{});
        UI_EXPECT(waitLoad(*author));
        author->mix.layer[0].hi=59;
        author->mix.layer[1].lo=60;
        author->publish();
        UI_EXPECT(author->savePreset(savedPreset));
    }
    UI_EXPECT(rehearsal.moveFileTo(stage) && original.moveFileTo(renamed));

    auto owner=std::make_unique<Plugin>();
    auto& p=*owner;
    p.prepareToPlay(44100,256);
    p.setNonRealtime(true);
    Editor editor(p);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    auto openPreset=[&]{editor.filesDropped(StringArray{preset.getFullPathName()},0,0);};
    auto dropPoint=[&]{return (editor.relinkTarget().getCentre().toFloat()*editor.scale()).roundToInt();};
    const StringArray replacement{renamed.getFullPathName()};
    const auto livePaths=p.paths;
    click({320,177});click({1396,278});
    UI_EXPECT(editor.tab==1 && editor.zoom && p.french);
    const auto banner=editor.relinkTarget();
    auto renderBanner=[&]{
        return editor.createComponentSnapshot((banner.toFloat()*editor.scale()).getSmallestIntegerContainer());
    };
    auto differentPixels=[](const Image& a,const Image& b){
        int changed=0;
        if(a.isValid() && a.getBounds()==b.getBounds())
            for(int y=0;y<a.getHeight();y+=3)
                for(int x=0;x<a.getWidth();x+=3)
                    if(a.getPixelAt(x,y)!=b.getPixelAt(x,y))++changed;
        return changed;
    };
    const auto normal=renderBanner();
    openPreset();
    UI_EXPECT(!waitLoad(p) && p.paths==livePaths);
    const auto request=p.getRelinkRequest();
    UI_EXPECT(request && request->layer==1 && request->path==original.getFullPathName());
    UI_EXPECT(editor.relinkTitle(*request)==String::fromUTF8("SFZ introuvable · Couche B"));
    UI_EXPECT(Plugin::bankLeaf(request->path)==original.getFileName());
    UI_EXPECT(Plugin::bankLeaf("X:\\Concert\\Piano.sfz")=="Piano.sfz");
    UI_EXPECT(Plugin::bankLeaf("/Concert/Piano\\felt.sfz")=="Piano\\felt.sfz");
    const auto missing=renderBanner();
    UI_EXPECT(differentPixels(normal,missing)>300);
    UI_EXPECT(readyWave(editor.waveData(p.engine.bank.zones[0])));
    UI_EXPECT(screenshot(editor,previews,"01-Retrouver-SFZ"));

    // A dismissed file chooser leaves the same recovery action available.
    editor.completeRelink(request->token,File{});
    const auto afterCancel=p.getRelinkRequest();
    UI_EXPECT(afterCancel && afterCancel->token==request->token && p.paths==livePaths);
    click({1750,177});
    UI_EXPECT(!p.french && editor.relinkTitle(*request)==String::fromUTF8("Missing SFZ · Layer B"));
    UI_EXPECT(differentPixels(missing,renderBanner())>50);
    editor.setSize(746,501);
    UI_EXPECT(renderBanner().isValid());
    const auto point=dropPoint();
    const StringArray wavOnly{examples.getChildFile("Soft.wav").getFullPathName()};
    UI_EXPECT(!editor.isInterestedInFileDrag(wavOnly));
    editor.filesDropped(wavOnly,point.x,point.y);
    const auto afterWav=p.getRelinkRequest();
    UI_EXPECT(afterWav && afterWav->token==request->token);
    UI_EXPECT(editor.isInterestedInFileDrag(replacement));
    editor.fileDragEnter(replacement,point.x,point.y);
    editor.filesDropped(replacement,point.x,point.y);
    UI_EXPECT(waitLoad(p) && !p.getRelinkRequest());
    UI_EXPECT(p.paths[0]==names[1] && p.paths[1]==renamed.getFullPathName());
    UI_EXPECT(p.mix.layer[0].hi==59 && p.mix.layer[1].lo==60);
    UI_EXPECT(!p.library.contains(original.getFullPathName()));
    AudioBuffer<float> audio(2,256);
    MidiBuffer notes;
    notes.addEvent(MidiMessage::noteOn(1,60,.85f),0);
    p.processBlock(audio,notes);
    UI_EXPECT(!p.rack.part[0].notes[60].down && p.rack.part[1].notes[60].down && audio.getMagnitude(0,256)>.0001f);
    click({1260,177});click({449,437});
    UI_EXPECT(editor.tab==5 && editor.target==1 && editor.layerName(1)==renamed.getFileNameWithoutExtension());
    editor.setSize(1866,1252);
    UI_EXPECT(screenshot(editor,previews,"02-Relinked-Layers"));

    // A new recall supersedes both an outstanding dialog and a drag that
    // entered the old banner. Neither may satisfy the new request by mistake.
    openPreset();
    UI_EXPECT(!waitLoad(p));
    const auto previous=p.getRelinkRequest();
    UI_EXPECT(previous && renderBanner().isValid());
    const auto full=dropPoint();
    editor.fileDragEnter(replacement,full.x,full.y);
    editor.openPresetFile(preset);
    UI_EXPECT(!waitLoad(p));
    const auto current=p.getRelinkRequest();
    UI_EXPECT(current && current->token!=previous->token && renderBanner().isValid());
    editor.completeRelink(previous->token,renamed);
    editor.filesDropped(replacement,full.x,full.y);
    const auto stillMissing=p.getRelinkRequest();
    UI_EXPECT(stillMissing && stillMissing->token==current->token);

    // A mixed drop on the banner uses normal library import and the selected
    // layer. Here A is selected while the missing reference is on B.
    click({449,373});
    const auto other=examples.getChildFile("GlassKeys.sfz");
    const StringArray mixed{examples.getChildFile("Bright.wav").getFullPathName(),other.getFullPathName()};
    UI_EXPECT(editor.target==0 && editor.isInterestedInFileDrag(mixed));
    editor.fileDragEnter(mixed,full.x,full.y);
    editor.filesDropped(mixed,full.x,full.y);
    UI_EXPECT(waitLoad(p) && !p.getRelinkRequest() && p.paths[0]==other.getFullPathName());
    UI_EXPECT(p.paths[1]==renamed.getFullPathName());

    // A single replacement dropped elsewhere also follows the normal import
    // path. Its filename alone must never silently repair another layer.
    openPreset();
    UI_EXPECT(!waitLoad(p) && p.getRelinkRequest() && renderBanner().isValid());
    editor.fileDragEnter(replacement,120,523);
    editor.filesDropped(replacement,120,523);
    UI_EXPECT(waitLoad(p) && !p.getRelinkRequest() && p.paths[0]==renamed.getFullPathName());
    return true;
}
}
