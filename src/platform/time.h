#ifndef MCPSP_PLATFORM_TIME_H
#define MCPSP_PLATFORM_TIME_H

#include "platform/sys.h"

static inline bool timeReached(unsigned int nowUs, unsigned int deadlineUs) {
    return (int)(nowUs - deadlineUs) >= 0;
}

extern unsigned long long g_timeBootUs;

static inline float nowSeconds() {
    if (g_timeBootUs == 0) {
        g_timeBootUs = sysTimeUs64();
    }
    return (float)(sysTimeUs64() - g_timeBootUs) / 1000000.0f;
}

extern float g_gameSeconds;
extern bool  g_gameFrozen;

static inline float gameSeconds() { return g_gameSeconds; }
static inline bool  gameFrozen()  { return g_gameFrozen; }

#endif
