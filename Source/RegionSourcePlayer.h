#pragma once
#include "Engine.h"

namespace reborn {
// A dry monitor of one SFZ sample. Only the audio thread touches this transport;
// the processor stops it before replacing the primary bank.
class RegionSourcePlayer {
    int selected=-1,fadeFrames=1,releaseLeft=0,restartLeft=0;
    FrameRange sourceBounds{},trim{};
    // In these units one source frame is hostRate ticks, and one output frame
    // advances by sample.rate ticks. Both directions span the same duration.
    double phase=0,hostRate=44100,duration=0,ratio=1,ramp=1;
    bool reverse=false;
    StereoFrame last{},restartFrom{};

    double readFrame() const {
        const double offset=phase/hostRate;
        const double at=reverse?trim.limit-1-offset:trim.first+offset;
        return std::clamp(at,double(trim.first),double(trim.limit-1));
    }

public:
    bool active() const { return selected>=0; }
    int region() const { return selected; }
    float position() const { return active()?sourceBounds.proportion(readFrame()):0.f; }

    void reset(){ selected=-1;releaseLeft=restartLeft=0;last={}; }

    bool start(const Engine& engine,int index){
        const auto& bank=engine.bank;
        if(index<0 || index>=int(bank.zones.size()))return false;
        const auto& zone=bank.zones[size_t(index)];
        const auto& sample=bank.samples[size_t(zone.sample)];
        const auto bounds=engine.trimmedRange(zone);
        if(bounds.length()<=0 || sample.rate<=0 || engine.sr<=0)return false;

        // A restart while a previous take is sounding ramps from its last
        // emitted sample, even if the new take starts on a different disk page.
        restartFrom=last;
        fadeFrames=std::max(1,int(std::lround(.004*engine.sr)));
        restartLeft=active()?fadeFrames:0;
        releaseLeft=0;
        selected=index;
        sourceBounds=zone.sourceRange(sample.size());
        trim=bounds;
        phase=0;
        hostRate=engine.sr;
        duration=trim.length()*hostRate;
        reverse=engine.cfg.reverse;
        ratio=sample.rate/hostRate;
        // Very short drum hits must still reach a usable level.
        ramp=std::max(1.,std::min(double(fadeFrames),trim.length()/(4.*ratio)));
        return true;
    }

    void stop(){
        if(active() && releaseLeft==0)releaseLeft=fadeFrames;
    }

    void render(const Engine& engine,float* left,float* right,int frames){
        std::fill_n(left,frames,0.f);
        std::fill_n(right,frames,0.f);
        if(!active() || frames<=0)return;
        const auto& zone=engine.bank.zones[size_t(selected)];
        const auto& sample=engine.bank.samples[size_t(zone.sample)];
        const SourceView src{sample,engine.bank.stream.get(),StreamCache::auditionLane,
                             trim.first,trim.limit,engine.offline};
        if(reverse!=engine.cfg.reverse){
            const double lastSample=(trim.length()-1)*hostRate;
            phase=std::clamp(lastSample-phase,0.,lastSample);
            reverse=engine.cfg.reverse;
        }
        const int direction=reverse?-1:1;
        const bool loop=PlaybackLoop::source(trim,engine.cfg.loop).active();
        for(int i=0;i<frames;++i){
            const double frame=readFrame();
            if(sample.file>=0 && i%32==0)src.prefetch(0,frame,direction);
            StereoFrame value;
            src.read(frame,0,value);
            const double toEdge=std::max(0.,std::min(frame-trim.first,double(trim.limit-1)-frame));
            const double edgeGain=std::min(1.,(toEdge/ratio+1.)/ramp);
            value.l*=edgeGain;value.r*=edgeGain;
            if(restartLeft>0){
                const double previous=double(--restartLeft)/fadeFrames;
                value.l+=(restartFrom.l-value.l)*previous;
                value.r+=(restartFrom.r-value.r)*previous;
            }
            if(releaseLeft>0){
                const double release=double(--releaseLeft)/fadeFrames;
                value.l*=release;value.r*=release;
                if(releaseLeft==0){reset();break;}
            }
            left[i]=float(value.l);right[i]=float(value.r);
            last=value;
            phase+=sample.rate;
            if(phase>=duration){
                if(!loop){reset();break;}
                phase=std::fmod(phase,duration);
            }
        }
    }
};
}
