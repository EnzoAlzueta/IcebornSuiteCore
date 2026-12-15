#pragma once
#include <windows.h>
#include <algorithm>
#include <array>
#include <cwchar>
#include <filesystem>
#include <string>
#include <vector>

// Module discovery (Core dev.24): nativePC/IcebornSuite/modules/<id>/<version>/module.dll.
// Versions use the adapter's order: 0.1.0-dev.N, and a release above its dev builds.
namespace meter {
struct ModuleVersion {
    std::array<unsigned,4> parts{};
    std::wstring name;
    std::filesystem::path file;
};
inline bool parseModuleVersion(const std::wstring& name,std::array<unsigned,4>& parts) {
    unsigned major{},minor{},patch{},dev{};
    wchar_t tail{};
    if(swscanf_s(name.c_str(),L"%u.%u.%u-dev.%u%c",&major,&minor,&patch,&dev,&tail,1u)==4 && dev>0)
        {parts={major,minor,patch,dev};return true;}
    if(swscanf_s(name.c_str(),L"%u.%u.%u%c",&major,&minor,&patch,&tail,1u)==3)
        {parts={major,minor,patch,~0u};return true;}
    return false;
}
// Installed versions of one module, newest first.
inline std::vector<ModuleVersion> moduleVersions(const std::filesystem::path& directory) {
    std::vector<ModuleVersion> found;
    std::error_code error;
    for(std::filesystem::directory_iterator it(directory,error),end;!error && it!=end;it.increment(error)) {
        ModuleVersion version;
        version.name=it->path().filename().wstring();
        if(!it->is_directory(error) || !parseModuleVersion(version.name,version.parts)) continue;
        version.file=it->path()/L"module.dll";
        if(std::filesystem::is_regular_file(version.file,error)) found.push_back(std::move(version));
    }
    std::sort(found.begin(),found.end(),[](const auto& a,const auto& b){return a.parts>b.parts;});
    return found;
}
// Loads the newest version that `load` accepts; a DLL with another ABI falls through to the next.
template<class Load> auto loadNewest(const std::filesystem::path& directory,Load load,std::wstring* loaded=nullptr) {
    decltype(load(std::filesystem::path{})) result{};
    for(const auto& version:moduleVersions(directory)) {
        result=load(version.file);
        if(result) {if(loaded)*loaded=version.name;break;}
    }
    return result;
}
// Module folder names outside `known`: lowercase letters, digits and '-', at most 31 characters.
inline std::vector<std::string> extraModuleIds(const std::filesystem::path& root,const std::vector<std::string>& known) {
    std::vector<std::string> ids;
    std::error_code error;
    for(std::filesystem::directory_iterator it(root,error),end;!error && it!=end;it.increment(error)) {
        if(!it->is_directory(error)) continue;
        const auto name=it->path().filename().wstring();
        if(name.empty() || name.size()>31 || !std::all_of(name.begin(),name.end(),[](wchar_t c){
               return (c>=L'a' && c<=L'z') || (c>=L'0' && c<=L'9') || c==L'-';})) continue;
        std::string id;  // ASCII, checked above
        for(const auto c:name) id+=static_cast<char>(c);
        if(std::find(known.begin(),known.end(),id)==known.end()) ids.push_back(id);
    }
    std::sort(ids.begin(),ids.end());
    return ids;
}
}
