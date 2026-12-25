
#pragma once
#include "platform/platform.h"

typedef int SysThread;
typedef int SysSema;

typedef int (*SysThreadFn)(unsigned int argSize, void* argp);

#if __has_include(<pspkernel.h>)
#include <pspkernel.h>
#include <pspthreadman.h>
#include <pspsysmem.h>

#define SYS_THREAD_VFPU PSP_THREAD_ATTR_VFPU
#define SYS_THREAD_OTHER_CORE 0
#define SYS_THREAD_FREE_CORE  0
static inline void sysBarrier() {}

static inline unsigned int sysTimeUs() { return sceKernelGetSystemTimeLow(); }
static inline unsigned long long sysTimeUs64() { return (unsigned long long)sceKernelGetSystemTimeWide(); }
static inline void sysSleepUs(unsigned int us) { sceKernelDelayThread(us); }

static inline SysThread sysThreadCreate(const char* name, SysThreadFn fn, int prio, int stackBytes, int flags) {
    return sceKernelCreateThread(name, (SceKernelThreadEntry)fn, prio, stackBytes, flags, 0);
}

static inline int  sysThreadStart(SysThread t, unsigned int argSize, void* argp) { return sceKernelStartThread(t, argSize, argp); }
static inline int  sysThreadWaitEnd(SysThread t) { return sceKernelWaitThreadEnd(t, 0); }
static inline int  sysThreadDelete(SysThread t) { return sceKernelDeleteThread(t); }
static inline void sysThreadExitDelete() { sceKernelExitDeleteThread(0); }
static inline int  sysThreadId() { return sceKernelGetThreadId(); }
static inline int  sysThreadPriority() { return sceKernelGetThreadCurrentPriority(); }
static inline void sysThreadSetPriority(int prio) { sceKernelChangeThreadPriority(0, prio); }

static inline SysSema sysSemaCreate(const char* name, int init, int max) { return sceKernelCreateSema(name, 0, init, max, 0); }
static inline void sysSemaWait(SysSema s) { sceKernelWaitSema(s, 1, 0); }
static inline void sysSemaSignal(SysSema s) { sceKernelSignalSema(s, 1); }
static inline void sysSemaDelete(SysSema s) { sceKernelDeleteSema(s); }

static inline unsigned int sysFreeMem() { return (unsigned int)sceKernelTotalFreeMemSize(); }
static inline unsigned int sysMaxFreeMem() { return (unsigned int)sceKernelMaxFreeMemSize(); }

#else
#define SYS_THREAD_VFPU 0

#define SYS_THREAD_OTHER_CORE 1
#define SYS_THREAD_FREE_CORE  2

static inline void sysBarrier() { __sync_synchronize(); }

unsigned int sysTimeUs();
unsigned long long sysTimeUs64();
void sysSleepUs(unsigned int us);

SysThread sysThreadCreate(const char* name, SysThreadFn fn, int prio, int stackBytes, int flags);
int  sysThreadStart(SysThread t, unsigned int argSize, void* argp);
int  sysThreadWaitEnd(SysThread t);
int  sysThreadDelete(SysThread t);
void sysThreadExitDelete();
int  sysThreadId();
int  sysThreadPriority();
void sysThreadSetPriority(int prio);

SysSema sysSemaCreate(const char* name, int init, int max);
void sysSemaWait(SysSema s);
void sysSemaSignal(SysSema s);
void sysSemaDelete(SysSema s);

unsigned int sysFreeMem();
unsigned int sysMaxFreeMem();
#endif
