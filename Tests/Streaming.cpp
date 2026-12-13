#include "../Source/Engine.h"
#include <fstream>
#include <iostream>
#include <filesystem>
using namespace reborn;
constexpr int page=StreamCache::page, frames=page*22+327;
int main(){
    auto file=std::filesystem::temp_directory_path()/("Reborn-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count())+".pcm");
    Sample full,shortened;
    for(int i=0;i<frames;i++){full.l.push_back(.4f*std::sin(.03*i));full.r.push_back(.35f*std::cos(.07*i));}
    {
        std::ofstream out(file,std::ios::binary);
        for(auto* v:{&full.l,&full.r})out.write((char*)v->data(),frames*sizeof(float));
        if(!out)return 1;
    }
    shortened.file=0;shortened.frames=frames;
    shortened.l.assign(full.l.begin(),full.l.begin()+page+1);
    shortened.r.assign(full.r.begin(),full.r.begin()+page+1);
    shortened.tailL.assign(full.l.end()-page,full.l.end());
    shortened.tailR.assign(full.r.end()-page,full.r.end());
    std::atomic<int> reads{0};
    std::atomic<bool> bad{false};
    auto caller=std::this_thread::get_id();
    auto decode=[&](int id,int start,float* l,float* r){
        if(id!=0||std::this_thread::get_id()==caller)bad=true;
        ++reads;
        std::ifstream in(file,std::ios::binary);
        auto count=std::min(page+1,frames-start);
        in.seekg(start*sizeof(float));in.read((char*)l,count*sizeof(float));
        in.seekg((frames+start)*sizeof(float));in.read((char*)r,count*sizeof(float));
        return bool(in);
    };
    Engine a,b;
    a.bank.samples.push_back(std::move(full));b.bank.samples.push_back(std::move(shortened));
    a.bank.zones.emplace_back();b.bank.zones.emplace_back();
    b.bank.stream=std::make_shared<StreamCache>(decode);
    b.offline=true;
    for(int pass=0;pass<5;pass++){
        for(auto* e:{&a,&b}){
            e->prepare(48000);
            e->cfg.reverse=pass==1;e->cfg.loop=pass==2;
            if(pass==2){e->cfg.p[Start]=30;e->cfg.p[End]=65;}
            if(pass>=3){e->cfg.p[GranularOn]=1;e->cfg.p[GrainPitch]=7;e->cfg.p[Stretch]=150;e->cfg.reverse=pass==4;e->cfg.p[Scatter]=pass==4?22.f:0.f;}
            e->on(60,.75f);e->on(67,.65f);
        }
        float l[257],r[257],ll[257],rr[257];
        for(int i=0;i<810;i++){
            a.render(l,r,257);b.render(ll,rr,257);
            for(int j=0;j<257;j++)if(l[j]!=ll[j]||r[j]!=rr[j]||!std::isfinite(l[j])){
                std::cerr<<"Difference at "<<pass<<" / "<<i*257+j<<"\n";return 2;
            }
        }
    }
    if(bad||reads<20||b.bank.stream->errors||b.bank.stream->misses)return 3;
    b.bank.stream.reset();
    std::filesystem::remove(file);
    // A stalled decoder must never block realtime rendering.
    std::atomic<bool> stalled{true};
    b.bank.stream=std::make_shared<StreamCache>([&](int,int,float*,float*){
        while(stalled)std::this_thread::sleep_for(std::chrono::milliseconds(1));
        return false;
    });
    b.offline=false;b.cfg=Settings{};b.cfg.p[Start]=30;b.reset();b.on(60,.8f);
    float l[128],r[128];b.render(l,r,128);stalled=false;
    if(!b.bank.stream->misses)return 4;
    std::cout<<reads<<" disk pages, identical stereo renders, realtime fallback OK\n";
}
