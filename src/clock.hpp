#pragma once
#include "runtime.hpp"
#include <filesystem>

namespace meter {
struct ClockSettings {
    int x=98, y=2, scale=100, format24=1, opacity=100, backgroundPercent=70, visible=1, accent=1;
    bool operator==(const ClockSettings&) const = default;
};
ClockSettings clockSettings();
void setClockSettings(const ClockSettings&);
const IcebornClockModule* loadClock(const std::filesystem::path&);

// Worker-side cache: calls the module once per period or when the format changes.
class ClockFeed {
public:
    explicit ClockFeed(const IcebornClockModule* module):module_(module) {}
    void show(Scene&, uint64_t now);
private:
    const IcebornClockModule* module_;
    char text_[ICEBORN_CLOCK_TEXT]{};
    uint64_t sampled_{};
    uint32_t flags_{~0u};
};
}
