#include "../Source/Layers.h"
#include <iostream>

using namespace reborn;

#define CHECK(test) do { if(!(test)){std::cerr<<__FILE__<<':'<<__LINE__<<": " #test<<'\n';return false;} } while(false)

struct Stereo {
    std::vector<float> l,r;
    explicit Stereo(int frames):l(frames),r(frames){}
};

static Stereo render(Layers& rack,int frames){
    Stereo audio(frames);
    rack.render(audio.l.data(),audio.r.data(),frames);
    return audio;
}

static Sample tone(int frames, int rate){
    Sample s;
    s.rate=rate;
    for(int i=0;i<frames;++i){
        s.l.push_back(float(.8*std::sin(tau*440*i/rate)));
        s.r.push_back(float(.55*std::cos(tau*293*i/rate)));
    }
    return s;
}

static bool sourceAtNativePitch(int rate, bool reverse){
    Layers rack;
    auto& engine=rack.part[0];
    engine.bank=parse("<region> key=12 transpose=36 pan=100 volume=-40 trigger=release_key "
                      "sw_last=11 offset=400 end=9999 sample=release",[](string){return tone(11000,24000);});
    rack.prepare(rate);
    Settings s;
    s.p[LimiterOn]=0;s.p[Start]=25;s.p[End]=75;s.p[Transpose]=-12;
    s.p[GranularOn]=1;s.p[GrainFreeze]=1;s.reverse=reverse;
    rack.mix.layer[0].mute=true;
    rack.update(s,true);
    CHECK(!rack.source.start(engine,-1) && !rack.source.start(engine,1));
    CHECK(rack.source.start(engine,0));
    // The SFZ bounds contain 9600 source frames. Their middle half is [2800,7600).
    const int first=2800,limit=7600,frames=rate/5;
    const auto& sample=engine.bank.samples[0];
    const int remaining=rate/24000+1;
    const auto audio=render(rack,frames-remaining);
    CHECK(rack.source.active() && rack.source.region()==0);
    for(int i=rate/100;i<frames-rate/100;++i){
        const double offset=double(i)*24000/rate;
        const double pos=reverse?limit-1-offset:first+offset;
        const int index=int(pos);
        const auto interpolate=[&](const std::vector<float>& values){
            return values[index]+(values[index+1]-values[index])*(pos-index);
        };
        CHECK(std::abs(audio.l[i]-interpolate(sample.l))<2.e-6);
        CHECK(std::abs(audio.r[i]-interpolate(sample.r))<2.e-6);
    }
    const auto end=render(rack,remaining+8);
    CHECK(!rack.source.active() && rack.source.region()<0);
    for(size_t i=size_t(remaining+1);i<end.l.size();++i)CHECK(end.l[i]==0 && end.r[i]==0);
    return true;
}

static bool independentOfMidi(){
    Layers rack;
    auto& e=rack.part[0];
    e.bank=parse("<group> key=60 seq_length=2 <region> seq_position=1 sample=first "
                 "<region> seq_position=2 sample=second "
                 "<region> trigger=release sw_last=13 lovel=1 hivel=8 sample=release",
                 [](string name){
                     Sample s;s.l.assign(4096,name=="first"?.1f:name=="second"?.3f:-.7f);
                     return s;
                 });
    rack.prepare(44100);
    Settings s;s.p[LimiterOn]=0;
    rack.update(s,true);
    const auto initial=e.articulation;
    for(int index:{1,1,2}){
        CHECK(rack.source.start(e,index));
        const auto audio=render(rack,1024);
        const float expected=index==1?.3f:-.7f;
        CHECK(std::abs(audio.l[600]-expected)<1.e-6f && audio.l[600]==audio.r[600]);
        rack.source.stop();render(rack,512);
        CHECK(!rack.source.active() && e.articulation==initial && !e.notes[60].down);
    }
    // Switching straight from a positive attack to a negative release sample
    // should fade from the last output and then settle on the new sample alone.
    CHECK(rack.source.start(e,1));
    float before=render(rack,512).l.back();
    CHECK(rack.source.start(e,2));
    const auto switched=render(rack,512);
    CHECK(std::abs(switched.l.front()-before)<.01f && std::abs(switched.l.back()+.7f)<1.e-6f);
    rack.source.stop();render(rack,512);
    // The MIDI round robin is still on its first take. Reading a release sample
    // directly while that note is held must also leave its subsequent take alone.
    rack.on(60,.85f);CHECK(e.region==0);
    CHECK(rack.source.start(e,2));render(rack,256);rack.source.stop();render(rack,256);
    CHECK(e.notes[60].down && e.region==0);
    rack.off(60);rack.on(60,.85f);
    CHECK(e.region==1);
    return true;
}

static bool controls(){
    Layers rack;
    auto& e=rack.part[0];
    e.bank=parse("<region> key=39 sample=constant",[](string){
        Sample s;s.rate=48000;s.l.assign(2048,.8f);s.r.assign(2048,-.4f);return s;
    });
    rack.prepare(48000);
    Settings s;s.loop=true;s.p[Master]=6;s.p[LimiterOn]=1;s.p[LimiterThreshold]=-12;
    rack.update(s,true);
    CHECK(rack.source.start(e,0));
    const auto held=render(rack,2048*3+1000);
    const auto ceiling=std::pow(10.f,-12.f/20);
    for(int cycle=0;cycle<4;++cycle){
        const int i=2048*cycle+800;
        CHECK(std::abs(held.l[i]-ceiling)<1.e-5 && std::abs(held.r[i]+ceiling*.5f)<1.e-5);
    }
    CHECK(rack.source.active());
    s.mute=true;rack.update(s,true);
    const auto muted=render(rack,512);
    CHECK(muted.l.back()==0 && muted.r.back()==0 && rack.source.active());
    s.mute=false;s.p[LimiterOn]=0;s.p[Master]=-6;rack.update(s,true);
    const auto resumed=render(rack,1500);
    CHECK(std::abs(resumed.l.back()-.8f*std::pow(10.f,-6.f/20))<1.e-6);
    rack.source.stop();
    const auto stop=render(rack,512);
    CHECK(stop.l[0]>resumed.l.back()*.95f && stop.l[0]<resumed.l.back()+1.e-6);
    CHECK(!rack.source.active() && stop.l.back()==0 && stop.r.back()==0);
    return true;
}

static bool shortRegionDuration(){
    Layers rack;
    auto& engine=rack.part[0];
    engine.bank=parse("<region> key=60 sample=short",[](string){
        Sample s;s.rate=24000;s.l={.25f,.75f};s.r={-.5f,0.f};return s;
    });
    for(bool reverse:{false,true}){
        Settings s;s.reverse=reverse;s.p[LimiterOn]=0;
        rack.prepare(48000);rack.update(s,true);
        const std::array<float,4> left=reverse?std::array<float,4>{.75f,.5f,.25f,.25f}
                                              :std::array<float,4>{.25f,.5f,.75f,.75f};
        const std::array<float,4> right=reverse?std::array<float,4>{0.f,-.25f,-.5f,-.5f}
                                               :std::array<float,4>{-.5f,-.25f,0.f,0.f};
        CHECK(rack.source.start(engine,0));
        for(int i=0;i<4;++i){
            const auto part=render(rack,1);
            CHECK(part.l[0]==left[i] && part.r[0]==right[i]);
            CHECK(rack.source.active()==(i<3));
        }
        s.loop=true;rack.update(s,true);CHECK(rack.source.start(engine,0));
        const auto repeated=render(rack,12);
        for(int i=0;i<12;++i)
            CHECK(repeated.l[i]==left[i%4] && repeated.r[i]==right[i%4]);
    }
    return true;
}

static bool streamed(){
    constexpr int page=StreamCache::page,frames=9*page+270;
    const auto pcm=tone(frames,44100);
    std::atomic<int> reads{0};
    Layers ram,disk;
    auto& ramBank=ram.part[0].bank;
    auto& diskBank=disk.part[0].bank;
    const string sfz="<region> key=60 sample=file <region> key=61 offset=33000 end=62000 sample=file";
    ramBank=parse(sfz,[&](string){return pcm;});
    diskBank=parse(sfz,[&](string){
        Sample s;s.file=0;s.frames=frames;s.rate=pcm.rate;
        s.l.assign(pcm.l.begin(),pcm.l.begin()+page+1);s.r.assign(pcm.r.begin(),pcm.r.begin()+page+1);
        s.tailL.assign(pcm.l.end()-page,pcm.l.end());s.tailR.assign(pcm.r.end()-page,pcm.r.end());
        return s;
    });
    diskBank.stream=std::make_shared<StreamCache>([&](int file,int start,float* left,float* right){
        if(file!=0 || start<0 || start>=frames)return false;
        int n=std::min(page+1,frames-start);
        std::copy_n(pcm.l.data()+start,n,left);std::copy_n(pcm.r.data()+start,n,right);
        ++reads;return true;
    });
    for(bool reverse:{false,true}){
        Settings s;s.reverse=reverse;
        for(auto* rack:{&ram,&disk}){
            rack->prepare(48000);rack->update(s,true);rack->on(60,.8f);
            CHECK(rack->source.start(rack->part[0],1));
        }
        // The normal voice and Source stream different PCM pages simultaneously.
        const auto a=render(ram,24000),b=render(disk,24000);
        CHECK(a.l==b.l && a.r==b.r);
    }
    CHECK(reads>3 && diskBank.stream->errors==0 && diskBank.stream->misses==0);
    return true;
}

int main(){
    for(int rate:{48000,96000})
        for(bool reverse:{false,true})
            if(!sourceAtNativePitch(rate,reverse))return 1;
    if(!independentOfMidi() || !controls() || !shortRegionDuration() || !streamed())return 1;
    std::cout<<"Dry selected regions, stereo/rate, reverse/trim, master, MIDI independence and streamed PCM verified\n";
}
