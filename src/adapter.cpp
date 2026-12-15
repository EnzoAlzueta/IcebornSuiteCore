#include <windows.h>
#include <algorithm>
#include <array>
#include <cwchar>
#include <filesystem>
#include <vector>
namespace {
// Orders runtime folders such as 0.1.0-dev.23 or 0.2.0. A release sorts above its dev builds.
struct Version {
    std::array<unsigned,4> parts{};
    std::filesystem::path file;
};
bool parse(const std::wstring& name,Version& out) {
    unsigned major{},minor{},patch{},dev{};
    wchar_t tail{};
    if(swscanf_s(name.c_str(),L"%u.%u.%u-dev.%u%c",&major,&minor,&patch,&dev,&tail,1u)==4 && dev>0)
        {out.parts={major,minor,patch,dev};return true;}
    if(swscanf_s(name.c_str(),L"%u.%u.%u%c",&major,&minor,&patch,&tail,1u)==3)
        {out.parts={major,minor,patch,~0u};return true;}
    return false;
}
std::vector<Version> candidates(const std::filesystem::path& runtime) {
    std::vector<Version> found;
    std::error_code error;
    for(std::filesystem::directory_iterator it(runtime,error),end;!error && it!=end;it.increment(error)) {
        Version version;
        if(!it->is_directory(error) || !parse(it->path().filename().wstring(),version)) continue;
        version.file=it->path()/L"iceborn_suite_core.dll";
        if(std::filesystem::is_regular_file(version.file,error)) found.push_back(std::move(version));
    }
    std::sort(found.begin(),found.end(),[](const Version& a,const Version& b){return a.parts>b.parts;});
    return found;
}
DWORD WINAPI start(void* module) {
    try {
        wchar_t path[32768]{};
        auto n=GetModuleFileNameW(static_cast<HMODULE>(module),path,32768);
        if(!n || n>=32768) return 1;
        const auto nativePC=std::filesystem::path(path).parent_path().parent_path();
        // Newest Core first; an unloadable folder falls through to the next one.
        for(const auto& version:candidates(nativePC/L"IcebornSuite"/L"runtime")) {
            auto core=LoadLibraryExW(version.file.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
            if(!core) continue;
            auto entry=reinterpret_cast<void(*)()>(GetProcAddress(core,"IcebornStartCore"));
            if(!entry) {FreeLibrary(core);continue;}
            entry();
            return 0;
        }
    } catch(...) {}
    return 1;
}
}
BOOL WINAPI DllMain(HINSTANCE module,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_ATTACH) {
        if(auto thread=CreateThread(nullptr,0,start,module,0,nullptr)) CloseHandle(thread);
    }
    return TRUE;
}
