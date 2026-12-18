#include "../Source/Plugin.cpp"
#include <iostream>

namespace {
using namespace juce;
using namespace reborn;

void require(bool ok,const String& message){
    if(!ok)throw std::runtime_error(message.toStdString());
}

void waitForWorker(Plugin& p){
    const auto deadline=Time::getMillisecondCounterHiRes()+15000.0;
    do{
        {const ScopedLock guard(p.ui);if(p.status!="LOADING")return;}
        Thread::sleep(10);
    }while(Time::getMillisecondCounterHiRes()<deadline);
    throw std::runtime_error("Factory bank load did not finish");
}

std::unique_ptr<XmlElement> snapshot(Plugin& p){
    MemoryBlock data;
    p.getStateInformation(data);
    auto xml=AudioProcessor::getXmlFromBinary(data.getData(),int(data.getSize()));
    require(xml!=nullptr,"Missing session XML");
    return xml;
}

MemoryBlock encode(const XmlElement& xml){
    MemoryBlock bytes;
    AudioProcessor::copyXmlToBinary(xml,bytes);
    return bytes;
}

float play(Plugin& p,int note){
    MidiBuffer notes;
    notes.addEvent(MidiMessage::noteOn(1,note,.85f),0);
    AudioBuffer<float> audio(2,256);
    float peak=0.f;
    for(int block=0;block<8;++block){
        audio.clear();
        p.processBlock(audio,notes);
        peak=jmax(peak,audio.getMagnitude(0,audio.getNumSamples()));
    }
    return peak;
}

#include "Expansion.h"
#include "BankManagement.h"
#include "ExternalLibraries.h"
#if JUCE_MAC
 #include "PublisherInstall.h"
#endif

// This fixture uses the stock SFZ catalogue; private content is tested through
// VST3HostTest --catalogue-smoke without presuming the owner's note mapping.
void run(const File& external,const File& folder,const File& previewFolder){
    const String bank="factory:Articulations.sfz";
    auto player=std::make_unique<Plugin>();
    player->prepareToPlay(48000,256);
    player->setNonRealtime(true);
    const auto initialCatalogue=player->library;
    require(initialCatalogue.contains(bank),"Bundled SFZ missing at startup");
    require(player->addReferences({external.getFullPathName()}).isEmpty()
            && player->library==initialCatalogue,"External SFZ added to customer library");
    player->load(bank);
    waitForWorker(*player);
    require(player->paths[0]==bank && player->status=="READY","Bundled SFZ did not open");
    const auto sample=FactoryContent::sampleFor(bank,"Soft.wav");
    const auto foreignSample=external.getSiblingFile("Soft.wav");
    require(FactoryContent::isExtractedAsset(sample) && foreignSample.existsAsFile()
            && !FactoryContent::isExtractedAsset(foreignSample),"Stream source is not scoped to the factory resources");
    require(play(*player,21)<1.e-7f && play(*player,60)>.0001f,"Unexpected Articulations mapping");

    const String filename=external.getFullPathName();
    player->load(filename,1);
    waitForWorker(*player);
    require(player->paths[0]==bank && player->paths[1].isEmpty() && !player->getRelinkRequest(),
            "External layer load or relink was accepted");
    auto editor=std::unique_ptr<AudioProcessorEditor>(player->createEditor());
    auto* drops=dynamic_cast<FileDragAndDropTarget*>(editor.get());
    require(drops!=nullptr,"Missing drop target");
    const auto userPreset=folder.getChildFile("My sound.reborn");
    player->mix.layer[0].pan=27.f;
    player->publish();
    require(player->savePreset(userPreset),"Cannot save customer preset");
    require(drops->isInterestedInFileDrag({userPreset.getFullPathName()})
            && !drops->isInterestedInFileDrag({filename})
            && !drops->isInterestedInFileDrag({folder.getFullPathName()})
            && !drops->isInterestedInFileDrag({filename,userPreset.getFullPathName()}),
            "Wrong customer file drop policy");
    drops->filesDropped({filename},50,500);
    waitForWorker(*player);
    require(player->library==initialCatalogue && player->paths[0]==bank,"Dropped SFZ was imported");
    player->load(names[1]);
    waitForWorker(*player);
    require(player->paths[0]==names[1],"Initial sound change failed");
    drops->filesDropped({userPreset.getFullPathName()},0,0);
    waitForWorker(*player);
    require(player->paths[0]==bank && player->mix.layer[0].pan==27.f,"Factory preset drop failed");

    const auto id=player->library.indexOf(bank);
    player->toggleFavourite(id);
    const auto valid=snapshot(*player);
    require(valid->getStringAttribute("bank")==bank && valid->getChildByName("layer")->getStringAttribute("path")==bank,
            "Saved session lost the stable factory ID");
    auto catalogueState=std::make_unique<XmlElement>(*valid);
    catalogueState->createNewChildElement("file")->setAttribute("path",filename);
    catalogueState->createNewChildElement("fav")->setAttribute("path",filename);
    auto fresh=std::make_unique<Plugin>();
    auto& p=*fresh;
    p.prepareToPlay(48000,256);
    const auto data=encode(*catalogueState);
    p.setStateInformation(data.getData(),int(data.getSize()));
    waitForWorker(p);
    require(p.paths[0]==bank && p.library==initialCatalogue && p.favs==StringArray{bank},
            "Host recall lost the catalogue or imported external metadata");
    require(!snapshot(p)->toString().contains(filename),"Session retained an external catalogue entry");
    require(play(p,21)<1.e-7f && play(p,60)>.0001f,"Fresh session lost SFZ audio");

    const Plugin::Paths fourLayers{bank,"factory:GlassKeys.sfz",names[1],"factory:Alternance.sfz"};
    p.loadSet(fourLayers,{});
    waitForWorker(p);
    const auto layered=folder.getChildFile("Four parts.reborn");
    require(p.paths==fourLayers && p.savePreset(layered),"Cannot save four factory layers");
    p.setStateInformation(data.getData(),int(data.getSize()));
    waitForWorker(p);
    require(p.paths==player->paths && p.loadPreset(layered),"Cannot reopen the four-layer preset");
    waitForWorker(p);
    require(p.paths==fourLayers,"Secondary factory layers disappeared during preset recall");
    p.setStateInformation(data.getData(),int(data.getSize()));
    waitForWorker(p);

    const auto modifiedPreset=folder.getChildFile("Imported.reborn");
    const auto reject=[&](XmlElement& xml){
        const auto bytes=encode(xml);
        require(modifiedPreset.replaceWithData(bytes.getData(),bytes.getSize()),"Cannot write test preset");
        for(bool fromFile:{false,true}){
            if(fromFile)require(!p.loadPreset(modifiedPreset),"Unapproved preset accepted");
            else p.setStateInformation(bytes.getData(),int(bytes.getSize()));
            waitForWorker(p);
            require(p.paths==player->paths && p.library==initialCatalogue && !p.getRelinkRequest()
                    && p.mix.layer[0].pan==27.f && p.sampleFolders[0].empty(),
                    "Rejected state changed the active instrument or requested an external replacement");
        }
    };
    // Mark an otherwise audible parameter change to detect a partial restore.
    for(const String& bad : StringArray{filename,"factory:Missing.sfz"}){
        XmlElement foreign(*valid);
        foreign.getChildByName("layer")->setAttribute("pan",-52);
        foreign.getChildByName("layer")->getNextElementWithTagName("layer")->setAttribute("path",bad);
        reject(foreign);
    }
    XmlElement rootOnly(*valid);
    rootOnly.deleteAllChildElementsWithTagName("layer");
    rootOnly.setAttribute("bank",filename);
    reject(rootOnly);
    XmlElement redirect(*valid);
    auto* layer=redirect.getChildByName("layer");
    layer->setAttribute("pan",-52);
    layer->setAttribute("relativePath",external.getFileName());
    reject(redirect);
    layer->removeAttribute("relativePath");
    auto* mapping=layer->createNewChildElement("sampleFolder");
    mapping->setAttribute("source","");
    mapping->setAttribute("path",external.getParentDirectory().getFullPathName());
    reject(redirect);
    p.panic.store(true);
    require(play(p,60)>.0001f,"Rejecting a foreign preset silenced the factory bank");

    const File output=previewFolder==File{}?folder:previewFolder;
    require(output.createDirectory().wasOk(),"Cannot create fixture output folder");
    const Plugin::Paths split{"factory:GlassKeys.sfz","factory:Alternance.sfz"};
    player->loadSet(split,{});
    waitForWorker(*player);
    require(player->paths==split,"Missing bundled Glass Split sounds or mapping include");
    player->mix.layer[0].hi=59;
    player->mix.layer[1].lo=60;
    player->mix.layer[0].pan=0;
    player->publish();
    const auto splitPreset=output.getChildFile("Glass Split.reborn");
    require(player->savePreset(splitPreset) && p.loadPreset(splitPreset),"Glass Split save/recall failed");
    waitForWorker(p);
    require(p.paths==split && p.mix.layer[0].hi==59 && p.mix.layer[1].lo==60,"Split mapping changed");
    for(int note:{59,60}){
        p.panic.store(true);
        require(play(p,note)>.0001f,"Silent split note");
        for(int i=0;i<4;++i)
            require(p.rack.part[i].notes[note].down==(i==(note==59?0:1)),"Split played the wrong layer");
    }
    if(previewFolder!=File{}){
        std::unique_ptr<AudioProcessorEditor> view(p.createEditor());
        view->setSize(1866,1252);
        auto image=view->createComponentSnapshot(view->getLocalBounds());
        FileOutputStream file(output.getChildFile("Liberty-SFZ-Reborn-Catalogue.png"));
        require(image.isValid() && file.openedOk() && file.setPosition(0) && file.truncate().wasOk()
                && PNGImageFormat().writeImageToStream(image,file),"Cannot save factory UI preview");
    }
}
}

#if JUCE_WINDOWS
int wmain(int argc,wchar_t** argv){
    const auto arg=[&](int i){return juce::String(argv[i]);};
#else
int main(int argc,char** argv){
    const auto arg=[&](int i){return juce::String::fromUTF8(argv[i]);};
#endif
    try{
        require(argc==2 || argc==3,"Expected existing Articulations.sfz and optional preview folder");
        ScopedJuceInitialiser_GUI gui;
        const auto temp=File::getSpecialLocation(File::tempDirectory).getChildFile("Reborn-"+Uuid().toString());
        require(temp.createDirectory().wasOk(),"Cannot create temporary test folder");
        const ScopeGuard cleanup{[&]{temp.deleteRecursively();}};
       #if JUCE_MAC
        if(argc==2 && arg(1)=="--remove-clean-installed-demo"){
            requireManagementRunner();
            const auto pack = managementPack("glass-studio");
            const auto outcome = LibraryManagement::remove(pack, false);
            require(outcome.wasOk() && !pack.directory.exists(),
                    "Unmodified installer-owned library could not be moved to Trash: " + outcome.getErrorMessage());
            std::cout<<"Unmodified installer-owned library removed without test permission overrides\n";
            return 0;
        }
       #endif
        if(argc==3 && arg(1)=="--external-libraries"){
            checkExternalLibraries(File(arg(2)),temp);
            std::cout<<"External storage, playback, duplicate handling, disconnection and stable project recall verified\n";
            return 0;
        }
        if(argc==2 && arg(1)=="--remove-installed-demo"){
            removeInstalledDemo(temp);
            std::cout<<"Native removal preserved neighbouring files, preset and unrelated layer\n";
            return 0;
        }
       #if JUCE_MAC
        if(argc==3 && (arg(1)=="--reorder-libraries" || arg(1)=="--reopen-library-order")){
            checkPublisherOrder(File(arg(2)), arg(1)=="--reopen-library-order");
            std::cout<<"Library group order and playback verified\n";
            return 0;
        }
        if(argc==3 && arg(1)=="--publisher-installation"){
            checkPublisherInstallation(File(arg(2)));
            std::cout<<"Signed Library Studio installer discovered, played and recalled in factory-only reader\n";
            return 0;
        }
       #endif
        if(argc==3 && arg(1)=="--missing-expansion"){
            beforeExpansionInstall(File::getCurrentWorkingDirectory().getChildFile(arg(2)));
            std::cout<<"Missing library preserved in pre-install DAW autosave\n";
            return 0;
        }
        if(arg(1)=="--installed-expansion"){
            installedExpansion(temp,argc==3?File::getCurrentWorkingDirectory().getChildFile(arg(2)):File{});
            std::cout<<"Installed Glass Studio discovery, MIDI, preset and session recall, and content integrity passed\n";
            return 0;
        }
        const File external(arg(1));
        require(external.existsAsFile(),"Missing author-edition SFZ fixture");
        run(external,temp,argc==3?File(arg(2)):File{});
        std::cout<<"Customer catalogue, MIDI, UI import policy and session/preset recall passed\n";
        return 0;
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
