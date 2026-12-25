
#include "platform/boot.h"
#include <gccore.h>
#include <fat.h>
#include <cstdio>
#include <cstdlib>

static void (*s_onExit)() = 0;
static volatile bool s_powerOff = false;

static void wiiRequestExit() { if (s_onExit) s_onExit(); }
static void onReset(u32, void*) { wiiRequestExit(); }
static void onPower() { s_powerOff = true; wiiRequestExit(); }

void platformBoot() {
    SYS_STDIO_Report(true);

    static char out[1024];
    setvbuf(stdout, out, _IOLBF, sizeof out);

    if (!fatInit(64, true)) printf("boot: no SD card / USB drive\n");
}
void platformSetupCallbacks(void (*onExit)(), void (*)(), void (*)()) {
    s_onExit = onExit;
    SYS_SetResetCallback(onReset);
    SYS_SetPowerCallback(onPower);
}
void platformDetect(int*, int*) {}
void platformKeepAwake() {}
bool platformStorageReady(const char*) { return true; }
void platformExit() {
    fatUnmount("sd");
    fatUnmount("usb");

    if (s_powerOff || IOS_Open("/dev/dolphin", 0) >= 0) SYS_ResetSystem(SYS_POWEROFF, 0, 0);
    exit(0);
}
