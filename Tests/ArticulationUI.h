#pragma once
namespace reborn {
bool EditorTest::articulationPanel(const File& previews){
    auto instance=std::make_unique<Plugin>();auto& p=*instance;
    p.prepareToPlay(48000,256);
    auto sample=[](string){Sample s;s.l.assign(4096,.2f);return s;};
    string mapping="<global> sw_lokey=12 sw_hikey=24 sw_default=12 ";
    for(int n=12;n<23;++n)mapping+="<region> key=60 sw_last="+std::to_string(n)+" sw_label=Art "+std::to_string(n)+" sample=a ";
    mapping+="<region> key=61 sw_down=60 sw_label=Hold sample=b";
    p.engine.bank=parse(mapping,sample);
    p.rack.part[1].bank=parse("<global> sw_default=12 <region> key=62 sw_last=12 sw_label=Soft sample=c "
                             "<region> key=62 sw_last=14 sw_label=Bright sample=d",sample);
    p.rack.reset();
    AudioBuffer<float> audio(2,256);MidiBuffer midi;
    auto render=[&]{p.processBlock(audio,midi);};render();
    Editor editor(p);editor.setSize(1866,1252);
    UI_EXPECT(editor.findChildWithID("library-search")==&editor.search&&editor.search.isVisible());
    UI_EXPECT(editor.findChildWithID("keyswitch-note")==&editor.switchNoteField&&!editor.switchNoteField.isVisible());
    UI_EXPECT(editor.findChildWithID("keyswitch-name")==&editor.switchNameField&&!editor.switchNameField.isVisible());
    auto click=[&](Point<int> pt){gesture(editor,pt,pt);};
    click(editor.managerButton().getCentre());
    UI_EXPECT(editor.tab==7&&editor.managerLayer==0&&editor.managerRows.size()==12&&editor.managerPages()==2);
    UI_EXPECT(p.french&&screenshot(editor,previews,"04-Articulations-Manager-FR"));
    click({1300,editor.managerRow(2).getCentreY()});render();
    ArticulationLayerState a,b;
    UI_EXPECT(p.articulationDisplay.read(0,a)&&p.articulationDisplay.read(1,b));
    UI_EXPECT(a.selected(p.engine.bank.articulations[2])&&b.selected(p.rack.part[1].bank.articulations[0]));
    UI_EXPECT(!p.engine.notes[14].down&&p.engine.previousNote==-1);
    click({526,904});UI_EXPECT(editor.managerPage==1);
    click({830,386});UI_EXPECT(editor.managerFilter==2&&editor.managerRows.size()==1&&editor.managerPage==0);
    click({1300,editor.managerRow(0).getCentreY()});render();
    UI_EXPECT(editor.managerFocus==11&&!p.engine.notes[60].down);
    click({500,386});UI_EXPECT(editor.managerFilter==0&&editor.managerRows.size()==12);
    click({1220,386});UI_EXPECT(editor.managerSort==1);
    click({1220,386});UI_EXPECT(editor.managerSort==2);
    click({525,330});UI_EXPECT(editor.managerLayer==1&&editor.libraryLayer()==1&&editor.managerRows.size()==2);
    click({1300,editor.managerRow(1).getCentreY()});render();
    UI_EXPECT(p.articulationDisplay.read(1,b)&&b.selected(p.rack.part[1].bank.articulations[1]));
    UI_EXPECT(p.articulationDisplay.read(0,a)&&a.selected(p.engine.bank.articulations[2]));
    // Physical MIDI is still broadcast; manager selection does not consume it.
    midi.addEvent(MidiMessage::noteOn(10,12,juce::uint8(99)),0);render();
    midi.addEvent(MidiMessage::noteOff(10,12),0);render();
    UI_EXPECT(p.articulationDisplay.read(0,a)&&a.selected(p.engine.bank.articulations[0]));
    UI_EXPECT(p.articulationDisplay.read(1,b)&&b.selected(p.rack.part[1].bank.articulations[0]));
    // Bind one persistent articulation to a layer-specific automation slot.
    click({1300,editor.managerRow(1).getCentreY()});render();
    click(editor.automationButton().getCentre());UI_EXPECT(editor.automationEditing);
    click(editor.automationSlotBox(4).getCentre());click({580,768});
    UI_EXPECT(p.automation.layers[1].slots[3].note==14);
    click(editor.expressionAutoBox().getCentre());
    UI_EXPECT(p.automation.layers[1].slots[0].note==12&&p.automation.layers[1].slots[3].note==14);
    click({1090,830});UI_EXPECT(p.automation.layers[1].cc==20);
    UI_EXPECT(screenshot(editor,previews,"09-Articulation-Automation-FR"));
    midi.addEvent(MidiMessage::noteOn(10,12,juce::uint8(99)),0);render();
    midi.addEvent(MidiMessage::noteOff(10,12),0);render();
    midi.addEvent(MidiMessage::controllerEvent(10,20,4),64);render();
    UI_EXPECT(p.articulationDisplay.read(0,a)&&a.selected(p.engine.bank.articulations[0]));
    UI_EXPECT(p.articulationDisplay.read(1,b)&&b.selected(p.rack.part[1].bank.articulations[1]));
    UI_EXPECT(!p.engine.notes[14].down&&!p.rack.part[1].notes[14].down);
    p.setHostAutomationValue(1,4);render();
    midi.addEvent(MidiMessage::noteOn(10,12,juce::uint8(99)),0);render();
    midi.addEvent(MidiMessage::noteOff(10,12),0);render();
    UI_EXPECT(p.articulationDisplay.read(1,b)&&b.selected(p.rack.part[1].bank.articulations[0]));
    p.setHostAutomationValue(1,0);render();p.setHostAutomationValue(1,4);render();
    UI_EXPECT(p.articulationDisplay.read(1,b)&&b.selected(p.rack.part[1].bank.articulations[1]));
    click({1300,275});UI_EXPECT(!editor.automationEditing&&editor.tab==7);
    // Edit the selected layer's persistent note, without changing its SFZ.
    click({1300,editor.managerRow(1).getCentreY()});render();
    click({1300,965});UI_EXPECT(editor.switchEditing&&editor.switchEditNote==14);
    UI_EXPECT(editor.switchNoteField.isVisible()&&editor.switchNameField.isVisible()&&editor.search.isVisible());
    UI_EXPECT(screenshot(editor,previews,"07-Keyswitch-Editor-FR"));
    editor.switchNoteField.setText("60",false);click({650,735});
    UI_EXPECT(p.switchMapping.target[14]==14); // playable conflict
    click({830,503});UI_EXPECT(p.switchLearn.load()==-2);
    midi.addEvent(MidiMessage::noteOn(10,30,juce::uint8(99)),0);render();
    UI_EXPECT(!p.engine.notes[30].down&&p.switchLearn.load()==30);
    editor.syncSwitchEditor();UI_EXPECT(editor.switchNoteField.getText()=="30");
    editor.switchNameField.setText("Brillant",false);click({650,735});
    UI_EXPECT(p.switchMapping.target[14]==30&&p.switchNames[1][14]=="Brillant");
    midi.addEvent(MidiMessage::noteOff(10,30),0);render();
    midi.addEvent(MidiMessage::noteOn(10,12,juce::uint8(99)),0);render();
    midi.addEvent(MidiMessage::noteOff(10,12),0);render();
    midi.addEvent(MidiMessage::noteOn(10,14,juce::uint8(99)),0);render();
    UI_EXPECT(p.articulationDisplay.read(1,b)&&b.selected(p.rack.part[1].bank.articulations[0]));
    midi.addEvent(MidiMessage::noteOff(10,14),0);render();
    midi.addEvent(MidiMessage::noteOn(10,30,juce::uint8(99)),0);render();
    UI_EXPECT(p.articulationDisplay.read(1,b)&&b.selected(p.rack.part[1].bank.articulations[1]));
    UI_EXPECT(editor.keyboardLegend(30).reserved&&editor.keyboardLegend(14).roles==0);
    midi.addEvent(MidiMessage::noteOff(10,30),0);render();
    click({1750,177});UI_EXPECT(!p.french);
    editor.setSize(1120,751);
    UI_EXPECT(screenshot(editor,previews,"08-Keyswitch-Editor-Compact-EN"));
    click({1300,275});UI_EXPECT(!editor.switchEditing&&editor.tab==7);
    UI_EXPECT(!editor.switchNoteField.isVisible()&&!editor.switchNameField.isVisible()&&editor.search.isVisible());
    editor.setSize(1120,751);
    UI_EXPECT(screenshot(editor,previews,"05-Articulations-Manager-Compact-EN"));
    click({1300,275});UI_EXPECT(editor.tab==0);
    click(editor.managerButton().getCentre());UI_EXPECT(editor.tab==7);
    click({595,330});UI_EXPECT(editor.managerLayer==2&&editor.managerRows.empty());
    UI_EXPECT(screenshot(editor,previews,"06-Articulations-Manager-Empty"));
    p.rack.part[2].bank=parse("<master> sw_lokey=40 sw_hikey=41 sw_default=40 "
        "<region> key=70 sw_last=40 sample=a <region> key=70 sw_last=41 sample=b "
        "<master> sw_lokey=44 sw_hikey=45 sw_default=44 "
        "<region> key=71 sw_last=44 sample=c <region> key=71 sw_last=45 sample=d",sample);
    ++p.articulationBankRevision[2];p.rack.part[2].reset();render();
    click({600,editor.managerRow(1).getCentreY()});
    click(editor.automationButton().getCentre());UI_EXPECT(editor.automationEditing);
    click(editor.automationSlotBox(3).getCentre());click(editor.automationAddBox().getCentre());
    UI_EXPECT(p.automation.layers[2].targetCount(3)==1);
    click({1300,275});click({600,editor.managerRow(3).getCentreY()});
    click(editor.automationButton().getCentre());click(editor.automationSlotBox(3).getCentre());
    click(editor.automationAddBox().getCentre());
    UI_EXPECT(p.automation.layers[2].targetCount(3)==2);
    click({900,768});render();
    UI_EXPECT(p.rack.part[2].domainSelection[0]==42&&p.rack.part[2].domainSelection[1]==46);
    UI_EXPECT(screenshot(editor,previews,"10-Multi-Articulation-Compact-EN"));
    return true;
}
}
