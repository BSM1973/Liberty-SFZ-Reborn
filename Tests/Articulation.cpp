#include "../Source/Bank.h"
#include "../Source/Preprocess.h"
#include <iostream>
#include <chrono>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
static Sample sample(string){Sample s;s.l.resize(64);return s;}
int main(int argc,char** argv){
    CHECK(argc==2);
    auto examples=fs::u8path(argv[1]);
    const auto factory=parse(SfzSource::load(examples/"Articulations.sfz"),sample);
    CHECK(factory.articulations.size()==3);
    CHECK(factory.articulations[0].select==36&&factory.articulations[0].defaultLatch);
    CHECK(factory.articulations[0].labels==std::vector<string>{"Soft"});
    CHECK(factory.articulations[1].labels==std::vector<string>{"Bright"});
    CHECK(factory.articulations[2].labels==std::vector<string>{"Random"});
    CHECK(factory.articulations[2].regions==2&&factory.articulations[2].attacks==2);
    CHECK(factory.zones[2].articulationIndex==2&&factory.zones[3].articulationIndex==2);
    CHECK(factory.switches[37]&&factory.selectionLabel(37)=="C#2");
    CHECK(factory.selectionLabel(36)=="Soft");
    for(const char* name:{"GlassKeys.sfz","Alternance.sfz","Boucles.sfz"}){
        auto b=parse(SfzSource::load(examples/name),sample);
        CHECK(b.articulations.empty());
        for(const auto& z:b.zones)CHECK(z.articulationIndex==-1);
    }
    auto b=parse("<global> sw_lokey=12 sw_hikey=16 sw_default=12 "
                 "<group> sw_last=12 sw_label=Long sustain lokey=48 hikey=65 "
                 "<region> sample=a <region> sample=b trigger=release_key "
                 "<region> sample=c trigger=release "
                 "<group> sw_last=14 key=60 <region> sample=d "
                 "<region> sample=e sw_label=Short "
                 "<region> sample=f sw_label=Other "
                 "<group> sw_down=60 key=62 <region> sw_label=Hold sample=g "
                 "<group> sw_up=60 key=62 <region> sample=h "
                 "<group> sw_previous=60 key=63 <region> sample=i",sample);
    CHECK(b.articulations.size()==5);
    const auto& a=b.articulations[0];
    CHECK(a.regions==3&&a.attacks==1&&a.keyUps==1&&a.releases==1);
    CHECK(a.lowKey==48&&a.highKey==65&&a.defaultLatch&&a.domain==0);
    CHECK(a.labels.size()==1&&articulationName(a)=="Long sustain");
    CHECK(b.articulations[1].hasConflictingLabels()&&b.articulations[1].labels.size()==2);
    CHECK(b.selectionLabel(14)=="D0"&&articulationName(b.articulations[1])=="KS D0 (14)");
    CHECK(!b.switches[60]&&b.articulations[2].down==60&&b.articulations[3].up==60);
    CHECK(b.articulations[4].previous==60&&b.articulations[4].select==-1);
    CHECK(articulationName(b.articulations[3],false)=="Up C4 (60)");
    CHECK(articulationName(b.articulations[4],false)=="After C4 (60)");
    // Identical note, different ranges or conjunctions remain distinct.
    b=parse("<master> sw_lokey=0 sw_hikey=12 sw_default=12 "
            "<region> key=60 sw_last=12 sw_label=A sample=a "
            "<region> key=61 sw_last=12 sw_down=20 sw_label=B sample=b "
            "<master> sw_lokey=10 sw_hikey=24 sw_default=24 "
            "<region> key=60 sw_last=12 sw_label=C sample=c "
            "<region> key=61 sw_last=24 sample=d ",sample);
    CHECK(b.articulations.size()==4&&b.articulations[0].domain!=b.articulations[2].domain);
    CHECK(b.articulations[0].defaultLatch&&b.articulations[1].defaultLatch&&!b.articulations[2].defaultLatch);
    CHECK(b.articulations[3].defaultLatch&&b.selectionLabel(12)=="C0");
    CHECK(b.selectionLabel(24)=="C1");
    b=parse("<global> sw_default=0 <region> sw_last=0 sample=a "
            "<region> sw_last=127 sample=b <region> key=60 sample=c",sample);
    CHECK(b.articulations.size()==2&&b.articulations[0].defaultLatch);
    CHECK(b.selectionLabel(0)=="C-1"&&b.selectionLabel(127)=="G9");
    CHECK(b.zones[2].articulationIndex==-1&&b.selectionLabel(-1).empty());
    CHECK(demo(0).articulations.empty());
    // The real preprocessor resolves included mapping and macros before detection.
    const auto temp=fs::temp_directory_path()/("RebornArticulation-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    CHECK(fs::create_directory(temp));
    struct Cleanup {fs::path path;~Cleanup(){std::error_code ec;fs::remove_all(path,ec);}} cleanup{temp};
    std::ofstream(temp/"bank.sfz")<<"#define $KS 24\n<global> sw_lokey=24 sw_hikey=28 sw_default=$KS\n"
                                     "#include \"mapping.inc\"\n";
    std::ofstream(temp/"mapping.inc")<<"<group> sw_last=$KS sw_label="<<u8"Soutenu \u00e9tendu"
                                      <<"\n<region> key=60 sample=a\n";
    const auto included=parse(SfzSource::load(temp/"bank.sfz"),sample);
    CHECK(included.articulations.size()==1&&included.articulations[0].defaultLatch);
    CHECK(included.articulations[0].labels.front()==u8"Soutenu \u00e9tendu");
    CHECK(articulationName(b.articulations[0],true)=="KS C-1 (0)");
    std::cout<<"Automatic articulation catalogue, inherited labels, conflict detection, defaults and factory banks OK\n";
}
