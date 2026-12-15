#pragma once
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <algorithm>
#include <stdexcept>
#include <string>
#include <vector>
#include <cctype>

namespace reborn {
namespace fs = std::filesystem;

// One instance per load, used only by the bank loading thread.
class SfzSource {
    using Path = fs::path;
    static constexpr size_t limit = 16000000;
    Path root;
    std::function<void(const Path&)> inspectPath;
    std::map<std::string,std::string> symbols;
    std::vector<Path> stack;
    std::string result;
    size_t input = 0, files = 0;
    static std::string trim(std::string s) {
        s.erase(s.find_last_not_of(" \t\r\n")+1);
        s.erase(0,s.find_first_not_of(" \t\r\n"));
        return s;
    }
    std::string expand(const std::string& line) const {
        std::string out;
        for(size_t i=0;i<line.size();){
            if(line[i]!='$'){out+=line[i++];continue;}
            const auto start=i++;
            while(i<line.size() && (std::isalnum((unsigned char)line[i])||line[i]=='_'))++i;
            const auto key=line.substr(start,i-start);
            const auto it=symbols.find(key);
            if(it==symbols.end())out+=key;
            else out+=it->second;
            if(out.size()>limit)throw std::runtime_error("SFZ expansion too large");
        }
        return out;
    }
    void read(const Path& file){
        if(stack.size()>=16||++files>1024)throw std::runtime_error("SFZ include limit");
        if(std::find(stack.begin(),stack.end(),file)!=stack.end())throw std::runtime_error("Circular SFZ include");
        if(!fs::is_regular_file(file)||fs::file_size(file)>limit-input)
            throw std::runtime_error("Missing or oversized SFZ file");
        std::ifstream in(file,std::ios::binary);
        if(!in)throw std::runtime_error("Cannot open SFZ file");
        stack.push_back(file);
        std::string line;
        bool first=true;
        while(std::getline(in,line)){
            input+=line.size()+1;
            if(input>limit)throw std::runtime_error("SFZ input too large");
            if(first&&line.compare(0,3,"\xef\xbb\xbf")==0)line.erase(0,3);
            first=false;
            auto comment=line.find("//");
            if(comment!=std::string::npos)line.erase(comment);
            line=trim(line);
            if(line.empty())continue;
            if(line.compare(0,7,"#define")==0){
                auto def=trim(line.substr(7));
                auto end=def.find_first_of(" \t");
                if(end==std::string::npos||end<2||def.front()!='$')throw std::runtime_error("Invalid SFZ #define");
                auto value=expand(trim(def.substr(end)));
                if(value.size()>4096||symbols.size()>=4096)throw std::runtime_error("SFZ variable limit");
                symbols[def.substr(0,end)]=value;
            }else if(line.compare(0,8,"#include")==0){
                auto name=expand(trim(line.substr(8)));
                if(name.size()<3||name.front()!='"'||name.back()!='"')throw std::runtime_error("Invalid SFZ #include");
                name=name.substr(1,name.size()-2);
                std::replace(name.begin(),name.end(),'\\','/');
                auto rel=fs::u8path(name);
                if(rel.has_root_path())throw std::runtime_error("Absolute include unsupported");
                auto candidate=file.parent_path()/rel;
                if(inspectPath)inspectPath(candidate);
                auto path=fs::weakly_canonical(candidate);
                auto local=path.lexically_relative(root);
                if(local.empty()||*local.begin()=="..")throw std::runtime_error("Include outside SFZ folder");
                if(!fs::exists(path))throw std::runtime_error("Missing include: "+name);
                read(path);
            }else{
                result+=expand(line);
                result+='\n';
                if(result.size()>limit)throw std::runtime_error("Expanded SFZ too large");
            }
        }
        if(in.bad())throw std::runtime_error("SFZ read error");
        stack.pop_back();
    }
public:
    static std::string load(const Path& file,std::function<void(const Path&)> inspectPath={}){
        SfzSource source;
        source.inspectPath=std::move(inspectPath);
        if(source.inspectPath)source.inspectPath(file);
        auto path=fs::canonical(file);
        source.root=path.parent_path();
        source.read(path);
        return std::move(source.result);
    }
};
}
