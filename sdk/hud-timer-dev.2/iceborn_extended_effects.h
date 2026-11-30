#pragma once
#include <stdint.h>

// Extends the HUD timer callback with the same row layout and a larger capacity.
// A zero duration means the remaining time is known but the full duration is unavailable.
#define ICEBORN_EXTENDED_HUD_ABI 0x00020001u
#define ICEBORN_EXTENDED_HUD_CAPACITY 96u

enum IcebornExtendedEffect : uint32_t {
    ICEBORN_TOOL_FIRST=0x100, ICEBORN_TOOL_COUNT=20,
    ICEBORN_DASH_JUICE=0x200, ICEBORN_ASTERA_JERKY, ICEBORN_MIGHT_PILL,
    ICEBORN_ADAMANT_SEED, ICEBORN_ADAMANT_PILL, ICEBORN_HARDSHELL_POWDER,
    ICEBORN_COOL_DRINK, ICEBORN_HOT_DRINK,
    ICEBORN_STATUS_FIRST=0x300, ICEBORN_STATUS_COUNT=81
};
