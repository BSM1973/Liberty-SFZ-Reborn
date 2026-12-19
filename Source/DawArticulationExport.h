#pragma once
#include "ExpressionMap.h"

namespace reborn {
// Native DAW files carry host-side names and CC commands, not SFZ mappings.
// Each slot emits precisely the configured CC and slot value; no note events.
inline std::string dawXmlEscape(const std::string& input){
    std::string out;
    const auto value=expressionLabel(input);
    for(size_t i=0;i<value.size();){
        const auto first=static_cast<unsigned char>(value[i]);
        if(first<128){
            switch(first){
                case '&':out+="&amp;";break;case '<':out+="&lt;";break;case '>':out+="&gt;";break;
                case '"':out+="&quot;";break;case '\'':out+="&apos;";break;default:out+=char(first);
            }
            ++i;continue;
        }
        // SFZ labels can originate in legacy encodings. Repair invalid UTF-8
        // locally so the generated XML is always well-formed.
        const int length=first>=0xc2&&first<=0xdf?2:first>=0xe0&&first<=0xef?3:first>=0xf0&&first<=0xf4?4:0;
        bool valid=length>0&&i+size_t(length)<=value.size();
        unsigned code=length==2?first&31:length==3?first&15:first&7;
        if(valid)for(int j=1;j<length;++j){
            const auto c=static_cast<unsigned char>(value[i+size_t(j)]);
            if((c&0xc0)!=0x80){valid=false;break;}code=(code<<6)|(c&63);
        }
        const unsigned minimum=length==2?0x80:length==3?0x800:0x10000;
        valid=valid&&code>=minimum&&code<=0x10ffff&&!(code>=0xd800&&code<=0xdfff)&&code!=0xfffe&&code!=0xffff;
        if(valid){out.append(value,i,size_t(length));i+=size_t(length);}
        else{out+="\xef\xbf\xbd";++i;}
    }
    return out;
}
inline bool dawMapReady(const ExpressionMap& map){
    return ArticulationAutomation::allowedCC(map.route.cc)&&!expressionEmpty(map);
}
// Logic's single-event Output dictionary is the controller-only form,
// as used by public Logic Pro articulation sets. ValueLow is the exact CC value.
inline std::string expressionLogic(const ExpressionMap& map,const std::string& name){
    if(!dawMapReady(map))return {};
    std::ostringstream out;out.imbue(std::locale::classic());
    out<<"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
         "<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n"
         "<plist version=\"1.0\"><dict>\n";
    auto number=[&](const char* key,int value){out<<"<key>"<<key<<"</key><integer>"<<value<<"</integer>\n";};
    auto str=[&](const char* key,const std::string& value){out<<"<key>"<<key<<"</key><string>"<<dawXmlEscape(value)<<"</string>\n";};
    out<<"<key>Articulations</key><array>\n";
    for(int s=1;s<=ArticulationAutomation::count;++s){
        if(!map.route.slots[s-1].valid())continue;
        out<<"<dict>\n";number("ArticulationID",s);number("ID",1000+s);str("Name",expressionName(map,s));
        out<<"<key>Output</key><dict>\n";number("MB1",map.route.cc);str("Status","Controller");number("ValueLow",s);
        out<<"</dict>\n</dict>\n";
    }
    out<<"</array>\n";str("Name",name.empty()?"Liberty SFZ Reborn":name);
    out<<"<key>Switches</key><array/>\n</dict></plist>\n";return out.str();
}
// Cubase legacy InstrumentMap schema, single mutually-exclusive group of
// Direction articulations. Numeric object identifiers are unique within each
// file. Remote keys are unassigned, and pitch/velocity/length remain unchanged.
inline std::string expressionCubase(const ExpressionMap& map,const std::string& name){
    if(!dawMapReady(map))return {};
    std::ostringstream out;out.imbue(std::locale::classic());
    unsigned nextId=100000;
    auto object=[&](const char* type,const char* key=nullptr){
        out<<"<obj class=\""<<type<<"\"";
        if(key)out<<" name=\""<<key<<"\"";
        out<<" ID=\""<<++nextId<<"\">\n";
    };
    auto integer=[&](const char* key,int value){out<<"<int name=\""<<key<<"\" value=\""<<value<<"\"/>\n";};
    auto real=[&](const char* key){out<<"<float name=\""<<key<<"\" value=\"1\"/>\n";};
    auto str=[&](const char* key,const std::string& value){
        out<<"<string name=\""<<key<<"\" value=\""<<dawXmlEscape(value)<<"\" wide=\"true\"/>\n";
    };
    auto member=[&](const char* key,int ownership){
        out<<"<member name=\""<<key<<"\">\n";integer("ownership",ownership);
    };
    auto list=[&]{out<<"<list name=\"obj\" type=\"obj\">\n";};
    auto visual=[&](const std::string& label){
        object("USlotVisuals");integer("displaytype",1);integer("articulationtype",1);integer("symbol",73);
        str("text",label);str("description",label);integer("group",0);out<<"</obj>\n";
    };
    auto neutral=[&]{
        integer("channel",-1);real("velocityFact");real("lengthFact");
        integer("minVelocity",0);integer("maxVelocity",127);integer("transpose",0);
        integer("minPitch",0);integer("maxPitch",127);
    };
    // Disambiguate duplicate labels: Cubase matches the visual articulation
    // names across the definitions and sound slots in this legacy format.
    auto nameFor=[&](int slot){return std::to_string(slot)+" - "+expressionName(map,slot);};
    out<<"<?xml version=\"1.0\" encoding=\"utf-8\"?>\n<InstrumentMap>\n";
    str("name",name.empty()?"Liberty SFZ Reborn":name);
    member("slotvisuals",1);list();
    for(int s=1;s<=ArticulationAutomation::count;++s)if(map.route.slots[s-1].valid())visual(nameFor(s));
    out<<"</list>\n</member>\n";
    member("slots",1);list();
    // An empty neutral slot mirrors the legacy map's unassigned sound.
    auto soundSlot=[&](int slot){
        object("PSoundSlot");
        object("PSlotThruTrigger","remote");integer("status",144);integer("data1",-1);out<<"</obj>\n";
        object("PSlotMidiAction","action");integer("version",600);
        member("noteChanger",1);list();object("PSlotNoteChanger");neutral();out<<"</obj>\n</list>\n</member>\n";
        member("midiMessages",1);
        if(slot>0){
            list();object("POutputEvent");integer("status",176);integer("data1",map.route.cc);integer("data2",slot);
            out<<"</obj>\n</list>\n";
        }
        out<<"</member>\n";neutral();integer("key",-1);out<<"</obj>\n";
        member("sv",2);
        if(slot>0){list();visual(nameFor(slot));out<<"</list>\n";}
        out<<"</member>\n<member name=\"name\">\n";str("s",slot>0?nameFor(slot):"----");
        out<<"</member>\n";integer("color",slot>0?(slot-1)%16+1:0);out<<"</obj>\n";
    };
    soundSlot(0);
    for(int s=1;s<=ArticulationAutomation::count;++s)if(map.route.slots[s-1].valid())soundSlot(s);
    out<<"</list>\n</member>\n";member("controller",1);out<<"</member>\n</InstrumentMap>\n";
    return out.str();
}
}
