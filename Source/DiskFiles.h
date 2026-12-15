#pragma once
#include <list>
#if REBORN_FACTORY_ONLY
#include "FactoryContent.h"
#include "ExpansionContent.h"
#endif
namespace reborn {
// Constructed on the loading thread, then owned exclusively by the stream worker.
struct DiskFiles {
    juce::AudioFormatManager formats;
    std::vector<juce::File> files;
    struct Handle { int id; std::unique_ptr<juce::AudioFormatReader> reader; };
    std::list<Handle> open;
    juce::AudioBuffer<float> data{2,StreamCache::page+1};
    DiskFiles(){formats.registerBasicFormats();}
    bool read(int id,int start,float* left,float* right){
        auto it=std::find_if(open.begin(),open.end(),[id](auto& h){return h.id==id;});
        if(it==open.end()){
            const auto& file=files.at(id);
           #if REBORN_FACTORY_ONLY
            if(!FactoryContent::isExtractedAsset(file) && !ExpansionContent::isInstalledAsset(file))return false;
           #endif
            std::unique_ptr<juce::AudioFormatReader> reader(formats.createReaderFor(file));
            if(!reader)return false;
            if(open.size()>=64)open.pop_back();
            open.push_front({id,std::move(reader)});
        }else open.splice(open.begin(),open,it);
        auto& reader=*open.front().reader;
        if(start>=reader.lengthInSamples)return false;
        int n=int(std::min<juce::int64>(StreamCache::page+1,reader.lengthInSamples-start));
        data.clear();
        if(!reader.read(&data,0,n,start,true,true))return false;
        std::copy_n(data.getReadPointer(0),StreamCache::page+1,left);
        std::copy_n(data.getReadPointer(reader.numChannels>1?1:0),StreamCache::page+1,right);
        return true;
    }
};
}
