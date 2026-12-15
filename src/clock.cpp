#include "clock.hpp"
#include <cstring>

namespace meter {
namespace {
std::mutex clockMutex;
ClockSettings savedClock;
}
ClockSettings clockSettings() {
    std::lock_guard lock(clockMutex);
    return savedClock;
}
void setClockSettings(const ClockSettings& value) {
    std::lock_guard lock(clockMutex);
    savedClock=value;
}
const IcebornClockModule* loadClock(const std::filesystem::path& path) {
    if(!path.is_absolute())return nullptr;
    auto library=LoadLibraryExW(path.c_str(),nullptr,LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR|LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!library)return nullptr;
    const auto query=reinterpret_cast<IcebornQueryClock>(GetProcAddress(library,"IcebornQueryClockModule"));
    const auto* api=query?query(ICEBORN_CLOCK_ABI):nullptr;
    if(api && api->size==sizeof(*api) && api->abi==ICEBORN_CLOCK_ABI &&
       api->period_ms==ICEBORN_CLOCK_PERIOD_MS && api->sample) return api; // Process-owned.
    FreeLibrary(library);
    return nullptr;
}
void ClockFeed::show(Scene& scene,uint64_t now) {
    const auto settings=clockSettings();
    if(!module_ || !settings.visible) {text_[0]=0;flags_=~0u;scene.clock[0]=0;return;}
    const uint32_t flags=settings.format24?ICEBORN_CLOCK_24H:0u;
    if(flags!=flags_ || now-sampled_>=module_->period_ms) {
        char text[ICEBORN_CLOCK_TEXT]{};
        const auto length=module_->sample(flags,text,sizeof(text));
        if(length && length<sizeof(text) && !text[length]) memcpy(text_,text,sizeof(text_));
        else text_[0]=0;
        flags_=flags;sampled_=now;
    }
    memcpy(scene.clock,text_,sizeof(scene.clock));
}
}
