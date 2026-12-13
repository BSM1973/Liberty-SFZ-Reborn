#include <chrono>
#include "../Source/Preprocess.h"
#include "../Source/Engine.h"
#include <iostream>

using namespace reborn;
#define CHECK(x) do { if(!(x)){std::cerr<<"Failed line "<<__LINE__<<": "<<#x<<"\n";return 1;} }while(false)

Sample sample(const string& path){
    if(path!="Bright.wav"&&path!="Soft.wav")throw std::runtime_error(path);
    Sample s;
    s.l.assign(44100,path=="Bright.wav"?.5f:.25f);
    return s;
}
int main(int argc,char** argv){
    CHECK(argc==2);
    Engine e;e.prepare(44100);
    e.bank=parse(SfzSource::load(fs::u8path(argv[1])),sample);
    CHECK(e.bank.samples.size()==2&&e.bank.zones.size()==2);
    CHECK(e.bank.zones[1].attack==.005&&e.bank.zones[1].release==.25);
    e.on(60,.5f);
    CHECK(e.region==0&&e.voice[1].key==-1);
    float l[512],r[512];
    e.render(l,r,110);
    CHECK(e.voice[0].env>.48&&e.voice[0].env<.51);
    for(int i=0;i<16;i++)e.render(l,r,512);
    CHECK(std::abs(e.voice[0].env-.8)<.001);
    e.off(60);
    for(int i=0;i<22;i++)e.render(l,r,512);
    CHECK(e.voice[0].key==-1);
    e.on(61,1);CHECK(e.region==0);
    e.on(60,1);CHECK(e.region==1);
    e.on(60,.25f);CHECK(e.region==0);
    e.reset();e.on(61,.5f);CHECK(e.region==0);
    e.reset();
    e.bank=parse("<group> key=C4 <region> sample=Soft.wav "
                 "<region> trigger=release_key sample=Bright.wav "
                 "<region> trigger=release sample=Soft.wav",sample);
    e.pedal(true);e.on(60,.6f);CHECK(e.voice[1].key==-1);
    e.off(60);CHECK(e.region==1&&e.voice[2].key==-1&&!e.voice[0].released);
    e.off(60);CHECK(e.voice[2].key==-1);
    e.pedal(false);CHECK(e.region==2&&e.voice[0].released);
    e.pedal(false);CHECK(e.voice[3].key==-1);
    e.cfg.loop=true;e.render(l,r,512);
    CHECK(!e.voice[1].looping&&!e.voice[2].looping);
    e.reset();e.cfg.legato=true;e.on(60,.8f);e.on(75,1);
    CHECK(e.voice[0].key==60);
    auto dir=fs::temp_directory_path()/("RebornTest-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(dir));
    for(auto line:{"#include \"bad.sfz\"","#include \"missing.inc\"","#include \"../outside.inc\"","#define invalid"}){
        std::ofstream(dir/"bad.sfz")<<line;
        bool failed=false;
        try{SfzSource::load(dir/"bad.sfz");}catch(const std::runtime_error&){failed=true;}
        fs::remove(dir/"bad.sfz");CHECK(failed);
    }
    fs::remove(dir);
    std::cout<<"SFZ mapping, ADSR, alternation and pedal OK\n";
}
