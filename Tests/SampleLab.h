#pragma once
namespace reborn {
// A streamed file whose playable region contains signal only on the right.
// Peaks just outside the SFZ offset/end distinguish the region from the file.
struct StereoExample {
    static constexpr int first=32768, limit=163840, frames=196608;
    File dir=File::getSpecialLocation(File::tempDirectory).getNonexistentChildFile("Liberty-Sample-Lab","",false);
    File bank=dir.getChildFile("Stereo Pulse.sfz");
    ~StereoExample(){dir.deleteRecursively();}
    bool write() const {
        if(dir.createDirectory().failed())return false;
        FileOutputStream out(dir.getChildFile("Pulse.wav"));
        if(!out.openedOk())return false;
        out.write("RIFF",4);out.writeInt(36+4*frames);out.write("WAVEfmt ",8);out.writeInt(16);
        out.writeShort(1);out.writeShort(2);out.writeInt(44100);out.writeInt(44100*4);
        out.writeShort(4);out.writeShort(16);out.write("data",4);out.writeInt(4*frames);
        for(int i=0;i<frames;i++) {
            const int relative=i-first;
            short right=0;
            if(relative>=8192 && i<limit-8192) {
                const double envelope=std::exp(-double((relative-8192)%28500)/7900.);
                right=short(22000*envelope*std::sin(relative*.083));
            }
            if(i==first+(limit-first)/2)right=-32767;
            if(i==limit-1)right=24576;
            const short left=i==first-1 || i==limit ? 32767 : 0;
            out.writeShort(left);out.writeShort(right);
        }
        out.flush();
        return out.getStatus().wasOk() && bank.replaceWithText(
            "<group> sample=Pulse.wav\n"
            "<region> key=60 offset=32768 end=163839\n"
            "<region> key=61 offset=163840 end=163855\n");
    }
};

static bool readyWave(const WaveformPreview::Data& data) {
    for(int i=0;i<1000 && data.status.load()==WaveformPreview::Status::reading;++i) Thread::sleep(5);
    return data.status.load()==WaveformPreview::Status::ready;
}

bool EditorTest::streamedSampleRelink() {
    StereoExample example;
    UI_EXPECT(example.write());
    const auto folder=example.dir.getChildFile("Audio live");
    const auto relocated=folder.getChildFile("Pulse.wav");
    UI_EXPECT(folder.createDirectory().wasOk() && example.dir.getChildFile("Pulse.wav").moveFileTo(relocated));

    auto proc=std::make_unique<Plugin>();
    proc->prepareToPlay(44100,256);
    proc->setNonRealtime(true);
    proc->load(example.bank.getFullPathName());
    UI_EXPECT(!waitLoad(*proc));
    const auto missing=proc->getRelinkRequest();
    UI_EXPECT(missing && missing->layer==0 && missing->sample=="Pulse.wav");
    UI_EXPECT(proc->relinkSampleFolder(missing->token,folder) && waitLoad(*proc));
    const auto& bank=proc->engine.bank;
    UI_EXPECT(bank.samples.size()==1 && bank.stream && bank.samples[0].file>=0);
    UI_EXPECT(bank.samples[0].streamPath==relocated.getFullPathName().toStdString());

    Editor editor(*proc);
    const auto& wave=editor.waveData(bank.zones.front());
    UI_EXPECT(readyWave(wave) && wave.peaks[WaveformPreview::columns/2]>.99f);
    AudioBuffer<float> audio(2,256);
    MidiBuffer notes;
    notes.addEvent(MidiMessage::noteOn(1,60,.85f),0);
    float rightPeak=0.f;
    for(int i=0;i<100;++i){
        proc->processBlock(audio,notes);
        rightPeak=jmax(rightPeak,audio.getMagnitude(1,0,audio.getNumSamples()));
    }
    UI_EXPECT(rightPeak>.001f && bank.stream->errors==0);
    return true;
}

bool EditorTest::sampleLab(const File& previews) {
    StereoExample example;
    UI_EXPECT(example.write());
    Plugin proc;
    proc.prepareToPlay(44100,256);
    proc.setNonRealtime(true);
    Editor editor(proc);
    editor.setSize(1866,1252);
    auto click=[&](Point<int> point){gesture(editor,point,point);};
    click({320,176});
    UI_EXPECT(editor.tab==1);
    const auto& demo=editor.waveData(proc.engine.bank.zones[0]);
    UI_EXPECT(readyWave(demo) && *std::max_element(demo.peaks.begin(),demo.peaks.end())>.2f);

    StringArray files{example.bank.getFullPathName()};
    editor.filesDropped(files,0,0);
    UI_EXPECT(waitLoad(proc));
    const auto& bank=proc.engine.bank;
    UI_EXPECT(bank.samples.size()==1 && bank.samples[0].file>=0 && bank.stream && bank.zones.size()==2);
    // Change region immediately. A result from an earlier read must never replace it.
    editor.waveData(bank.zones[0]);
    const auto& narrow=editor.waveData(bank.zones[1]);
    UI_EXPECT(readyWave(narrow));
    UI_EXPECT(narrow.peaks.front()>.99f && narrow.peaks.back()==0);
    const auto& full=editor.waveData(bank.zones[0]);
    UI_EXPECT(readyWave(full));
    UI_EXPECT(full.peaks.front()==0 && std::abs(full.peaks.back()-.75f)<.001f);
    UI_EXPECT(full.peaks[WaveformPreview::columns/2]>.99f);
    UI_EXPECT(&editor.waveData(bank.zones[1])==&narrow && &editor.waveData(bank.zones[0])==&full);
    UI_EXPECT(bank.stream->misses==0 && bank.stream->errors==0);

    gesture(editor,{453,594},{686,594});
    gesture(editor,{1385,594},{1152,594});
    UI_EXPECT(editor.val(Start)==25 && editor.val(End)==75);
    click({1396,278});
    UI_EXPECT(editor.zoom);
    gesture(editor,{682,905},{540,905});
    gesture(editor,{1155,905},{1296,905});
    UI_EXPECT(editor.val(Start)==10 && editor.val(End)==90);

    AudioBuffer<float> audio(2,256);
    MidiBuffer notes;
    auto play=[&] {
        notes.addEvent(MidiMessage::allSoundOff(1),0);
        notes.addEvent(MidiMessage::noteOn(1,60,.85f),1);
        proc.processBlock(audio,notes);
    };
    play();
    const auto& voice=proc.engine.voice[0];
    const auto range=bank.zones[0].sourceRange(bank.samples[0].size());
    UI_EXPECT(voice.key==60 && voice.a==range.first+range.length()/10 && voice.b==range.first+range.length()*9/10);
    UI_EXPECT(proc.position>.10f && proc.position<.11f);
    // Keep a visible playhead while exporting both native views.
    for(int i=0;i<115;i++)proc.processBlock(audio,notes);
    UI_EXPECT(proc.position>.32f && proc.position<.34f);
    click({1750,177});
    UI_EXPECT(!proc.french && screenshot(editor,previews,"02-Sample-Lab-Zoom"));
    click({1396,278});
    click({1608,177});
    UI_EXPECT(!editor.zoom && proc.french && screenshot(editor,previews,"01-Labo-Echantillon"));
    click({675,682});
    click({805,682});
    play();
    UI_EXPECT(proc.engine.cfg.reverse && proc.position>.89f && proc.position<.90f && proc.grainCount==2);
    for(int i=0;i<2;++i)
        UI_EXPECT(std::abs(proc.grainMarkers[i].pos.load()-range.proportion(voice.grains.head[i].pos))<.00001f);
    UI_EXPECT(bank.stream->errors==0);
    return true;
}
}
