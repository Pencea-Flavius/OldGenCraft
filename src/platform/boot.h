
#pragma once

void platformBoot();

void platformSetupCallbacks(void (*onExit)(), void (*onSuspend)(), void (*onResume)());

void platformDetect(int* isGo, int* onEmulator);

#ifdef __psp__
#include <psppower.h>
static inline void platformKeepAwake() { scePowerTick(0); }
#else
void platformKeepAwake();
#endif

bool platformStorageReady(const char* dir);

void platformExit();
#ifdef PLATFORM_PS2

const char* ps2StorageBoot(const char* argv0);
#endif
