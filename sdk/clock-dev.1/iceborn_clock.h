#pragma once
#include <stdint.h>
/* Clock module contract. Core calls sample from its worker thread, never from the
   render thread, at most once per period_ms (or right after a format change).
   The module needs no game memory: it formats the Windows local time. */
#define ICEBORN_CLOCK_ABI 0x00010000u
#define ICEBORN_CLOCK_PERIOD_MS 1000u
#define ICEBORN_CLOCK_TEXT 16u
#define ICEBORN_CLOCK_24H 0x1u
#ifdef __cplusplus
extern "C" {
#endif
typedef struct IcebornClockModule {
    uint32_t size, abi, period_ms;
    /* Writes a NUL-terminated ASCII time such as "14:05" or "2:05 PM" into text.
       Returns its length without the NUL, or 0 when capacity is too small. */
    uint32_t (*sample)(uint32_t flags, char* text, uint32_t capacity);
} IcebornClockModule;
typedef const IcebornClockModule* (*IcebornQueryClock)(uint32_t abi);
#ifdef __cplusplus
}
#endif
