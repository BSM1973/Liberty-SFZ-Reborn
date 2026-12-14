#include "../Source/Engine.h"
#include <iostream>

using namespace reborn;

#define CHECK(expr) do { if(!(expr)) { std::cerr << __LINE__ << ": " #expr << '\n'; return false; } } while(false)

static void prepare(Engine& e, bool granular, bool reverse, bool forced=false) {
    // All four loop frames are silent. Only the release tail contains an impulse.
    e.bank=parse("<region> key=60 sample=tail.wav loop_mode=loop_sustain loop_start=2 loop_end=5 "
                 "ampeg_attack=0 ampeg_sustain=100 ampeg_release=2",[](string){
        Sample s; s.rate=24000; s.l.assign(16,0.f); s.l[6]=1.f; return s;
    });
    e.prepare(48000);
    e.cfg.reverse=reverse; e.cfg.loop=forced; e.cfg.routes=0;
    for(auto& fx:e.cfg.fx)fx=false;
    e.cfg.p[Motion]=0; e.cfg.p[GrainPitch]=0; e.cfg.p[GranularOn]=granular?1.f:0.f;
    e.cfg.p[Scatter]=0; e.cfg.p[Stretch]=100; e.cfg.p[Attack]=0; e.cfg.p[Fade]=0;
    e.on(60,1);
}

static float peak(Engine& e,int count){
    float result=0;
    for(int i=0;i<count;++i){
        float left=0,right=0; e.render(&left,&right,1);
        result=std::max({result,std::abs(left),std::abs(right)});
    }
    return result;
}

static bool rendered(){
    for(bool granular:{false,true}){
        Engine forward; prepare(forward,granular,false);
        CHECK(peak(forward,1024)==0.f);
        Engine reverse; prepare(reverse,granular,true);
        CHECK(peak(reverse,32)>.001f); // First pass must retain the tail.
        peak(reverse,2048);
        CHECK(peak(reverse,512)<1.e-5f);
    }
    Engine released,forced;
    prepare(released,false,false); prepare(forced,false,false,true);
    peak(released,1000); peak(forced,1000);
    released.off(60); forced.off(60);
    CHECK(peak(released,256)>.001f);
    CHECK(peak(forced,256)==0.f);
    return true;
}

static bool stencil(bool stream){
    constexpr int page=StreamCache::page, frames=7*page;
    constexpr int start=page+3, end=4*page+9; // Same direct-mapped cache slot.
    Sample full; full.l.assign(frames,0.f); full.r=full.l;
    full.l[start]=.75f; full.r[start]=-.25f;
    full.l[end]=.25f; full.r[end]=.75f;
    full.l[end+1]=-.75f; full.r[end+1]=.25f;
    Sample sample;
    std::atomic<int> decodes{0};
    std::shared_ptr<StreamCache> cache;
    if(stream){
        sample.file=0; sample.frames=frames;
        cache=std::make_shared<StreamCache>([&](int,int at,float* left,float* right){
            const int count=std::min(page+1,frames-at);
            std::copy_n(full.l.data()+at,count,left);
            std::copy_n(full.r.data()+at,count,right);
            ++decodes;
            return true;
        });
    }else sample=full;
    LoopFirstSample first;
    SourceView src{sample,cache.get(),0,0,frames,true,{start,end+1},&first};
    StereoFrame out;
    for(int i=0;i<8;++i){
        CHECK(src.read(end+.5,0,out) && out.l==.5 && out.r==.25);
        CHECK(src.read(end+.25,0,out) && out.l==.375 && out.r==.5);
    }
    if(stream)CHECK(decodes==2 && cache->misses==0 && cache->errors==0);
    // Released or approaching from the far side: use the physical neighbor.
    src.first=nullptr;
    CHECK(src.read(end+.5,0,out) && out.l==-.25 && out.r==.5);
    return true;
}

int main(){
    if(!rendered() || !stencil(false) || !stencil(true))return 1;
    std::cout<<"Fractional stereo loop interpolation, reverse entry, release tail and streamed seams verified\n";
}
