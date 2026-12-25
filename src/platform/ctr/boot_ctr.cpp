
#include "platform/boot.h"
#include "platform/power.h"
#include <3ds.h>
#include <sys/iosupport.h>
#include <cstdio>
#include <cstdlib>

extern "C" {
u32 __stacksize__ = 256 * 1024;
u32 __ctru_linear_heap_size = 33 * 1024 * 1024;

void __real___system_allocateHeaps(void);
void __wrap___system_allocateHeaps(void) {
    if (osGetMemRegionSize(MEMREGION_APPLICATION) >= 120u << 20) __ctru_linear_heap_size = 57 * 1024 * 1024;
    __real___system_allocateHeaps();
}
}

static void (*s_onExit)() = 0;
static void (*s_onSuspend)() = 0;
static void (*s_onResume)() = 0;
static aptHookCookie s_hook;

extern bool g_ctrApplet;
static void onApt(APT_HookType t, void*) {
    if (g_ctrApplet && (t == APTHOOK_ONSUSPEND || t == APTHOOK_ONRESTORE)) return;
    if ((t == APTHOOK_ONSUSPEND || t == APTHOOK_ONSLEEP) && s_onSuspend) s_onSuspend();
    if ((t == APTHOOK_ONRESTORE || t == APTHOOK_ONWAKEUP) && s_onResume) s_onResume();
}

void platformBoot() {
    consoleDebugInit(debugDevice_SVC);
    devoptab_list[STD_OUT] = devoptab_list[STD_ERR];
    static char out[1024];
    setvbuf(stdout, out, _IOLBF, sizeof out);
    osSetSpeedupEnable(true);
}
void platformSetupCallbacks(void (*onExit)(), void (*onSuspend)(), void (*onResume)()) {
    s_onExit = onExit; s_onSuspend = onSuspend; s_onResume = onResume;
    aptHook(&s_hook, onApt, 0);
}
void platformDetect(int*, int*) {}

void platformKeepAwake() { if (!aptMainLoop() && s_onExit) s_onExit(); }
bool platformStorageReady(const char*) { return true; }
void platformExit() { exit(0); }

void powerHoldInit() {}
void powerHoldAcquire() {}
void powerHoldRelease() {}
