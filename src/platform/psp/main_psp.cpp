
#include "platform/boot.h"
#include <pspkernel.h>
#include <pspiofilemgr.h>
#include <psppower.h>
#include <pspfpu.h>
#include <stddef.h>

PSP_MODULE_INFO("MinecraftPSP", 0, 0, 1);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);

PSP_HEAP_THRESHOLD_SIZE_KB(1024);

extern "C" void* __real__sbrk(ptrdiff_t n);
extern "C" void* __wrap__sbrk(ptrdiff_t n) {
    static bool first = true;
    if (first && sceKernelTotalFreeMemSize() > 32 * 1024 * 1024) sce_newlib_heap_threshold_kb_size = 1536;
    first = false;
    return __real__sbrk(n);
}

void platformBoot() {
    scePowerSetClockFrequency(333, 333, 166);

    pspFpuSetEnable(0);
}

static void (*s_onExit)();
static void (*s_onSuspend)();
static void (*s_onResume)();

static int powerCallback(int , int pwrflags, void* ) {
    if (pwrflags & (PSP_POWER_CB_SUSPENDING | PSP_POWER_CB_STANDBY)) s_onSuspend();
    if (pwrflags & PSP_POWER_CB_RESUME_COMPLETE) s_onResume();
    return 0;
}

static int exitCallback(int , int , void* ) {
    s_onExit();
    return 0;
}

static int callbackThread(SceSize , void* ) {
    int cbid = sceKernelCreateCallback("Exit Callback", exitCallback, 0);
    sceKernelRegisterExitCallback(cbid);

    int pcb = sceKernelCreateCallback("Power Callback", powerCallback, 0);

    if (pcb >= 0) scePowerRegisterCallback(-1, pcb);
    sceKernelSleepThreadCB();
    return 0;
}

void platformSetupCallbacks(void (*onExit)(), void (*onSuspend)(), void (*onResume)()) {
    s_onExit = onExit; s_onSuspend = onSuspend; s_onResume = onResume;
    int thid = sceKernelCreateThread("update_thread", callbackThread,
                                     0x11, 0xFA0, 0, 0);
    if (thid >= 0)
        sceKernelStartThread(thid, 0, 0);
}

void platformDetect(int* isGo, int* onEmulator) {
    SceUID d = sceIoDopen("ef0:/");
    if (d >= 0) { sceIoDclose(d); *isGo = 1; }
    if (sceIoDevctl("kemulator:", 0x00000003, 0, 0, 0, 0) == 0) *onEmulator = 1;
}

bool platformStorageReady(const char* dir) {
    SceUID d = sceIoDopen(dir);
    if (d < 0) return false;
    sceIoDclose(d);
    return true;
}

void platformExit() { sceKernelExitGame(); }
