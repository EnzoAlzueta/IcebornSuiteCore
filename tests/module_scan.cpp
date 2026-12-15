// Module discovery test (Core dev.24). Usage: module_scan.exe [clock module.dll] [other module DLL]
#include "../src/module_scan.hpp"
#include "../src/clock.hpp"
#include <cstdio>
#include <fstream>

namespace fs=std::filesystem;
static int failures=0;
static void check(bool ok,const char* what) {
    std::printf("%s %s\n",ok?"PASS":"FAIL",what);
    if(!ok)++failures;
}
static void touch(const fs::path& file) {
    fs::create_directories(file.parent_path());
    std::ofstream(file,std::ios::binary)<<"not a dll";
}

int main(int argc,char** argv) {
    const auto root=fs::temp_directory_path()/L"iceborn-module-scan";
    std::error_code error;
    fs::remove_all(root,error);
    const auto clock=root/L"clock";
    for(const auto* name:{L"0.1.0-dev.2",L"0.1.0-dev.10",L"0.1.0",L"0.2.0-dev.1",L"junk",L"0.1.0-dev.0",L"0.1.0-dev.3x"})
        touch(clock/name/L"module.dll");
    fs::create_directories(clock/L"0.9.0");  // no module.dll
    const auto versions=meter::moduleVersions(clock);
    std::wstring order;
    for(const auto& v:versions) order+=v.name+L" ";
    check(order==L"0.2.0-dev.1 0.1.0 0.1.0-dev.10 0.1.0-dev.2 ","versions sorted newest first, junk skipped");
    check(meter::moduleVersions(root/L"missing").empty(),"missing module folder is empty");

    fs::create_directories(root/L"my-panel");
    fs::create_directories(root/L"Upper");
    fs::create_directories(root/L"monster-info");
    touch(root/L"file-not-folder");
    const auto extra=meter::extraModuleIds(root,{"clock","monster-info"});
    check(extra.size()==1 && extra[0]=="my-panel","extra module IDs exclude known and invalid names");

    int calls=0;
    std::wstring loaded;
    const auto picked=meter::loadNewest(clock,[&](const fs::path& file)->const char* {
        ++calls; return file.parent_path().filename()==L"0.1.0-dev.10"?"ok":nullptr;},&loaded);
    check(picked && calls==3 && loaded==L"0.1.0-dev.10","load falls through to the newest accepted version");

    if(argc>=3) {
        // Real DLLs: a newer folder with another module's DLL and a broken file fall through to the clock.
        fs::remove_all(clock,error);
        fs::create_directories(clock/L"0.1.0-dev.1");
        fs::copy_file(argv[1],clock/L"0.1.0-dev.1"/L"module.dll");
        fs::create_directories(clock/L"0.1.0-dev.3");
        fs::copy_file(argv[2],clock/L"0.1.0-dev.3"/L"module.dll");
        touch(clock/L"0.1.0-dev.4"/L"module.dll");
        const auto* api=meter::loadNewest(clock,meter::loadClock,&loaded);
        check(api && loaded==L"0.1.0-dev.1","real clock module chosen after rejected newer folders");
        char text[ICEBORN_CLOCK_TEXT]{};
        check(api && api->sample(ICEBORN_CLOCK_24H,text,sizeof(text))==5,"loaded clock samples HH:MM");
    }
    std::printf(failures?"FAILED\n":"ALL PASS\n");
    return failures?1:0;
}
