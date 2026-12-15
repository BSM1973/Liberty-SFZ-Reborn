// Use the instrument's own mapping and opcode implementation when collecting the
// assets to ship. No author-side paths are written to the flattened SFZ.
#include "../Source/Preprocess.h"
#include "../Source/Bank.h"
#include <iostream>

namespace {
namespace fs = std::filesystem;
int inspect(fs::path root, const fs::path& entry, const fs::path& mapping, const fs::path& samples) {
    root=fs::canonical(root);
    std::ofstream deps(samples,std::ios::binary);
    const auto validate=[&](const fs::path& candidate) {
        const auto relative=candidate.lexically_relative(root);
        if(relative.empty() || relative.is_absolute())throw std::runtime_error("Mapping outside factory directory");
        auto cursor=root;
        for(const auto& part:relative){
            if(part=="..")cursor=cursor.parent_path();
            else cursor/=part;
            const auto local=cursor.lexically_relative(root);
            if(local.empty() || *local.begin()==".." || fs::is_symlink(cursor))
                throw std::runtime_error("Unapproved mapping path: "+candidate.u8string());
        }
        const auto dependency=candidate.lexically_normal().generic_u8string();
        if(dependency.find_first_of("\r\n")!=std::string::npos)throw std::runtime_error("Multiline mapping path");
        deps<<"mapping "<<dependency<<'\n';
    };
    const auto source=reborn::SfzSource::load(root/entry,validate);
    reborn::parse(source,[&](const std::string& path){
        if(path.find_first_of("\r\n")!=std::string::npos)throw std::runtime_error("Multiline sample path");
        deps<<"sample "<<path<<'\n';
        return reborn::Sample{};
    });
    std::ofstream out(mapping,std::ios::binary);
    out.write(source.data(),static_cast<std::streamsize>(source.size()));
    deps.close();out.close();
    if(!deps || !out)throw std::runtime_error("Failed to write factory mapping");
    return 0;
}
}
#ifdef _WIN32
int wmain(int argc, wchar_t** argv)
#else
int main(int argc, char** argv)
#endif
{
    try {
        if(argc!=5)throw std::runtime_error("Expected factory root, entry, mapping output and sample list");
        return inspect(argv[1],argv[2],argv[3],argv[4]);
    } catch(const std::exception& e) {std::cerr<<e.what()<<'\n';return 1;}
}
