#include "sampling.hpp"
#include "language.hpp"
#include "settings.hpp"
#include "crowns.hpp"
#include "clock.hpp"
#include "exe_hash.hpp"
#include "module_scan.hpp"
#include <cstdio>
#include <cstdarg>
#include <chrono>
#include <algorithm>
#include <fstream>
#include <thread>
namespace meter {
std::atomic<bool> stopping{};
namespace {
// Diagnostic messages (hooks, renderer, input) also go to core-dev5.log, at most 64 per session.
std::mutex logMutex;
std::filesystem::path logFile;
int logLines=0;
}
void log(const char* format,...) {
    char text[512]{};
    va_list args; va_start(args,format); vsnprintf_s(text,sizeof(text),_TRUNCATE,format,args); va_end(args);
    OutputDebugStringA(text);
    OutputDebugStringA("\n");
    std::lock_guard lock(logMutex);
    if(logFile.empty() || logLines>=64) return;
    if(std::ofstream out(logFile,std::ios::app); out)
        out<<"  ["<<GetTickCount64()<<"] "<<text<<(++logLines==64?" (further messages omitted)":"")<<'\n';
}
namespace {
int32_t readExact(void*,uint64_t address,void* dest,uint32_t size) {
    SIZE_T bytes{};
    return size && address>=0x10000 && address<=0x800000000000ull-size &&
        ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),dest,size,&bytes) && bytes==size;
}
IcebornFrame questSample(uint64_t base) {
    IcebornFrame frame{sizeof(IcebornFrame),421810,0,0,0,base,nullptr,readExact};
    uint64_t ptr{},check{};
    std::array<int32_t,3> quest{};
    if(readExact(nullptr,base+0x0500ed30,&ptr,sizeof(ptr)) && ptr>=0x10000 &&
       ptr<0x800000000000ull-0x60 && readExact(nullptr,ptr+0x4c,quest.data(),sizeof(quest)) &&
       readExact(nullptr,base+0x0500ed30,&check,sizeof(check)) && ptr==check) {
        frame.quest=quest[0]; frame.state=quest[2]; frame.generation=ptr;
    }
    return frame;
}
}
DWORD WINAPI start(void*) {
    try {
        wchar_t path[32768]{};
        auto n=GetModuleFileNameW(nullptr,path,32768);
        if (!n || n>=32768) return 1;
        const std::filesystem::path game(path);
        if (_wcsicmp(game.filename().c_str(),L"MonsterHunterWorld.exe") ||
            executable_hash(game)!="c2ebbbd2c49f216d484e31a5219bed419eb1e5e7d206d02cba040a3ab79d90ea") return 1;
        Modules modules{};
        const auto suite=game.parent_path()/L"nativePC"/L"IcebornSuite";
        const auto root=suite/L"modules";
        const auto user=suite/L"user";
        std::filesystem::create_directories(user);
        std::ofstream diagnostic(user/L"core-dev5.log",std::ios::app);
        diagnostic<<"Core 0.1.0-dev.24: supported 421810, PID "<<GetCurrentProcessId()<<std::endl;
        {std::lock_guard lock(logMutex);logFile=user/L"core-dev5.log";}
        const auto ini=user/L"core.ini";
        initializeLanguage(ini);
        diagnostic<<"HUD language: "<<languageCode()<<std::endl;
        auto setting=[&](const wchar_t* key,int fallback,int low,int high) {
            return std::clamp(static_cast<int>(GetPrivateProfileIntW(L"panels",key,fallback,ini.c_str())),low,high);
        };
        Placement placement;
        placement.left=setting(L"Left",-1,-1,8192);
        placement.top_percent=setting(L"TopPercent",2,0,100);
        placement.scale_percent=setting(L"ScalePercent",100,40,175);
        placement.opacity_percent=setting(L"OpacityPercent",100,10,100);
        placement.background_percent=loadBackgroundPercent(ini,L"panels",placement.background_percent,placement.opacity_percent);
        placement.visible=setting(L"Visible",1,0,1)!=0;
        placement.healthStyle=static_cast<HealthStyle>(setting(L"HealthStyle",0,0,2));
        setMonsterHealthAlways(setting(L"MonsterHealthAlways",0,0,1)!=0);
        placement.x_percent=setting(L"HorizontalPercent",-1,-1,100);
        wchar_t pair[48]{},more{};int x{},y{};
        GetPrivateProfileStringW(L"panels",L"Position",L"",pair,48,ini.c_str());
        if(swscanf_s(pair,L"%d,%d%c",&x,&y,&more,1u)==2 && x>=-1 && x<=100 && y>=0 && y<=100) {
            placement.x_percent=x;placement.top_percent=y;
        }
        setPanelPlacement(placement);
        const auto timerSetting=[&](const wchar_t* key,int fallback,int low,int high) {
            return std::clamp(static_cast<int>(GetPrivateProfileIntW(L"timers",key,fallback,ini.c_str())),low,high);
        };
        const Placement timerLayout{-1,timerSetting(L"TopPercent",12,0,100),
            timerSetting(L"ScalePercent",100,40,175),timerSetting(L"HorizontalPercent",98,0,100),
            timerSetting(L"Visible",1,0,1)!=0};
        setTimerPlacement(timerLayout);
        // Each module loads from its newest modules/<id>/<version>/module.dll that passes the ABI checks.
        const auto enabled=[&](const std::string& id) {
            const auto key=std::filesystem::path(id).wstring();
            return GetPrivateProfileIntW(L"modules",key.c_str(),1,ini.c_str())!=0;
        };
        const auto ready=[&](const std::string& id,const std::wstring& version) {
            diagnostic<<"Module ready: "<<id<<' '<<std::filesystem::path(version).string()<<std::endl;
        };
        std::wstring version;
        const IcebornTimerModule* timers=nullptr;
        const IcebornHudTimerModule* hudTimers=nullptr;
        if(timerLayout.visible && enabled("buff-tracker")) {
            timers=loadNewest(root/L"buff-tracker",[&](const std::filesystem::path& file){return loadTimers(file,&hudTimers);},&version);
            if(timers)ready("buff-tracker",version);
        }
        const IcebornCrownModule* crowns=nullptr;
        if(enabled("crown-tracker")) {
            crowns=loadNewest(root/L"crown-tracker",loadCrowns,&version);
            if(crowns)ready("crown-tracker",version);
        }
        int loaded=0;
        bool hp=false;
        // Known panel modules first, then any other folder whose newest module is a panel with the folder's ID.
        std::vector<std::string> panels{"monster-info","tool-tracker"};
        const auto extra=extraModuleIds(root,{"monster-info","tool-tracker","buff-tracker","crown-tracker","clock"});
        panels.insert(panels.end(),extra.begin(),extra.end());
        for(const auto& id:panels) {
            if(!enabled(id))continue;
            if(loadNewest(root/std::filesystem::path(id),[&](const std::filesystem::path& file){return loadPanel(file,id.c_str(),modules);},&version)) {
                ++loaded; hp=hp || id=="monster-info"; ready(id,version);
            }
        }
        const IcebornClockModule* clockModule=nullptr;
        if(enabled("clock")) {
            clockModule=loadNewest(root/L"clock",loadClock,&version);
            if(clockModule)ready("clock",version);
        }
        initializeSettings(ini,hp,crowns!=nullptr,hudTimers!=nullptr,clockModule!=nullptr);
        HMODULE pinned{};
        if(!GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
               reinterpret_cast<LPCWSTR>(&start),&pinned)) return 3;
        if(!installHooks()) {removeHooks();return 4;}
        const auto base=reinterpret_cast<uint64_t>(GetModuleHandleW(nullptr));
        CrownFeed crownFeed;
        ClockFeed clockFeed(clockModule);
        bool reported=false;
        while(!stopping.load()) {
            updateGameLanguage();
            findDamageSettings();
            serviceSettings();
            if(!loaded && !timers && !crowns) {
                // Clock only: no game memory is read.
                if(clockModule) {Scene scene{};clockFeed.show(scene,GetTickCount64());publish(scene);}
                std::this_thread::sleep_for(std::chrono::milliseconds(200));
                continue;
            }
            auto frame=questSample(base);
            auto scene=samplePanels(modules,frame,timers,hudTimers,hudTimers && timerPlacement().compactTimers);
            std::array<IcebornCrownRow,ICEBORN_MAX_CROWNS> crownRows{};
            const auto count=crowns?crowns->sample(&frame,crownRows.data(),static_cast<uint32_t>(crownRows.size())):-1;
            const auto now=GetTickCount64();
            if(scene.count || scene.timerCount || crowns) {
                auto check=questSample(base);
                if(check.quest!=frame.quest || check.state!=frame.state || check.generation!=frame.generation)
                    scene={};
                else if(crowns) {
                    if(count>=0 && static_cast<size_t>(count)<=crownRows.size())
                        crownFeed.observe(frame,{crownRows.data(),static_cast<size_t>(count)},now);
                    crownFeed.show(scene,crownSettings(),now);
                }
            }
            if(scene.count && !reported) {
                diagnostic<<"First active panel: quest "<<frame.quest<<", rows "<<scene.count<<std::endl;
                reported=true;
            }
            clockFeed.show(scene,now); // After the quest check, which may clear the scene.
            publish(scene);
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
    } catch(...) { log("Core startup or sample failed."); publish({}); return 5; }
    return 0;
}
}
extern "C" __declspec(dllexport) void IcebornStartCore() {
    static std::once_flag once;
    std::call_once(once,[]{if(auto thread=CreateThread(nullptr,0,meter::start,nullptr,0,nullptr)) CloseHandle(thread);});
}
BOOL WINAPI DllMain(HINSTANCE,DWORD reason,LPVOID) {
    if(reason==DLL_PROCESS_DETACH) meter::stopping=true;
    return TRUE;
}
