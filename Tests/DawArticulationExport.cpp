#include "../Source/DawArticulationExport.h"
#include <iostream>
using namespace reborn;
#define CHECK(x) do{if(!(x)){std::cerr<<"Line "<<__LINE__<<": "<<#x<<"\n";return 1;}}while(false)
int main(int argc,char** argv){
    ExpressionMap m;m.route.cc=22;
    m.route.slots[0]={0,12};m.route.slots[7]={1,14};m.route.slots[15]={-1,36};
    m.names[0]=u8"Doux & \"été\"";
    m.names[7]="<Accent>\n";
    m.names[15]=m.names[0];
    const auto logic=expressionLogic(m,"Liberty <Test>"),cubase=expressionCubase(m,"Liberty & Test");
    CHECK(!logic.empty()&&!cubase.empty());
    CHECK(logic.find("<key>ArticulationID</key><integer>8</integer>")!=std::string::npos);
    CHECK(logic.find("<key>ArticulationID</key><integer>16</integer>")!=std::string::npos);
    CHECK(logic.find("<key>ArticulationID</key><integer>2</integer>")==std::string::npos);
    CHECK(logic.find("<key>MB1</key><integer>22</integer>")!=std::string::npos);
    CHECK(logic.find("<key>ValueLow</key><integer>16</integer>")!=std::string::npos);
    CHECK(logic.find("Doux &amp; &quot;")!=std::string::npos);
    CHECK(logic.find("&lt;Accent&gt;")!=std::string::npos);
    CHECK(cubase.find("<InstrumentMap>")!=std::string::npos);
    CHECK(cubase.find("name=\"key\" value=\"-1\"")!=std::string::npos);
    CHECK(cubase.find("name=\"articulationtype\" value=\"1\"")!=std::string::npos);
    CHECK(cubase.find("name=\"data1\" value=\"22\"")!=std::string::npos);
    CHECK(cubase.find("name=\"data2\" value=\"16\"")!=std::string::npos);
    CHECK(cubase.find("16 - Doux &amp; &quot;")!=std::string::npos);
    CHECK(cubase.find("8 - &lt;Accent&gt;")!=std::string::npos);
    CHECK(cubase.find("2 - ")==std::string::npos);
    CHECK(dawXmlEscape(std::string("Bad ")+char(0xff))=="Bad \xef\xbf\xbd");
    CHECK(dawXmlEscape(u8"Été 🎵")==u8"Été 🎵");
    CHECK(logic==expressionLogic(m,"Liberty <Test>")&&cubase==expressionCubase(m,"Liberty & Test"));
    auto disabled=m;disabled.route.cc=-1;CHECK(expressionLogic(disabled,"").empty()&&expressionCubase(disabled,"").empty());
    disabled.route.cc=64;CHECK(expressionLogic(disabled,"").empty()&&expressionCubase(disabled,"").empty());
    ExpressionMap empty;empty.route.cc=22;CHECK(expressionLogic(empty,"").empty()&&expressionCubase(empty,"").empty());
    if(argc==2){std::cout<<(std::string(argv[1])=="logic"?logic:cubase);return 0;}
    std::cout<<"Native Logic and Cubase exports: sparse slots, CC, escaping, deterministic IDs, no remote notes OK\n";
}
