
#include "platform/sys.h"
#include <3ds.h>
#include <cstdlib>
#include <cstring>

extern bool g_new3ds;

namespace {
const int SLOTS = 16, SEMAS = 64;
struct Slot {
    bool used, detached;
    volatile bool done;
    Thread id;
    SysThreadFn fn;
    int prio, stackBytes, flags;
    unsigned int argSize;
    void* arg;
};
Slot s_threads[SLOTS];
LightSemaphore s_semas[SEMAS];
volatile bool s_semaUsed[SEMAS];
int s_mainPrio = 0x20;

int ctrPrio(int psp) {
    const int p = 0x30 + psp - 0x20;
    return p < 0x19 ? 0x19 : p > 0x3F ? 0x3F : p;
}
bool valid(SysThread t) { return t >= 0 && t < SLOTS && s_threads[t].used; }
void release(Slot& t) {
    if (t.id) { threadJoin(t.id, U64_MAX); threadFree(t.id); }
    free(t.arg);
    memset(&t, 0, sizeof t);
}
void trampoline(void* p) {
    Slot& t = *(Slot*)p;
    t.fn(t.argSize, t.arg);
    t.done = true;
}
Slot* self() {
    const Thread me = threadGetCurrent();
    if (me) for (Slot& t : s_threads) if (t.used && t.id == me) return &t;
    return 0;
}
}

unsigned long long sysTimeUs64() {
    static const u64 s_boot = svcGetSystemTick();
    return (unsigned long long)((double)(svcGetSystemTick() - s_boot) * (1.0 / CPU_TICKS_PER_USEC));
}
unsigned int sysTimeUs() { return (unsigned int)sysTimeUs64(); }
void sysSleepUs(unsigned int us) { svcSleepThread((s64)us * 1000); }

SysThread sysThreadCreate(const char*, SysThreadFn fn, int prio, int stackBytes, int flags) {
    for (Slot& t : s_threads) if (t.used && t.detached && t.done) release(t);
    for (int i = 0; i < SLOTS; i++) {
        Slot& t = s_threads[i];
        if (t.used) continue;
        t.used = true;
        t.fn = fn;
        t.prio = prio;
        t.flags = flags;
        t.stackBytes = stackBytes + 8192;
        return i;
    }
    return -1;
}
int sysThreadStart(SysThread h, unsigned int argSize, void* argp) {
    if (!valid(h)) return -1;
    Slot& t = s_threads[h];
    if (argSize && argp) {
        t.arg = malloc(argSize);
        if (!t.arg) return -1;
        memcpy(t.arg, argp, argSize);
        t.argSize = argSize;
    }
    const int core = !t.flags ? -2 : g_new3ds ? 2 : t.flags & SYS_THREAD_OTHER_CORE ? 1 : -2;
    t.id = threadCreate(trampoline, &t, t.stackBytes, ctrPrio(t.prio), core, false);
    if (!t.id && core == 2) t.id = threadCreate(trampoline, &t, t.stackBytes, ctrPrio(t.prio), 1, false);
    if (!t.id && core != -2) t.id = threadCreate(trampoline, &t, t.stackBytes, ctrPrio(t.prio), -2, false);
    return t.id ? 0 : -1;
}
int sysThreadWaitEnd(SysThread h) {
    if (!valid(h)) return -1;
    if (s_threads[h].id) threadJoin(s_threads[h].id, U64_MAX);
    return 0;
}
int sysThreadDelete(SysThread h) {
    if (!valid(h)) return -1;
    Slot& t = s_threads[h];
    if (!t.id || t.done) release(t);
    else t.detached = true;
    return 0;
}
void sysThreadExitDelete() { if (Slot* t = self()) t->detached = true; }
int sysThreadId() { u32 id = 0; svcGetThreadId(&id, CUR_THREAD_HANDLE); return (int)id; }
int sysThreadPriority() { Slot* t = self(); return t ? t->prio : s_mainPrio; }
void sysThreadSetPriority(int prio) {
    if (Slot* t = self()) t->prio = prio; else s_mainPrio = prio;
    svcSetThreadPriority(CUR_THREAD_HANDLE, ctrPrio(prio));
}

int g_ctrCore[2] = { -1, -1 };
int sysCtrCore() { return (int)svcGetProcessorID(); }

SysSema sysSemaCreate(const char*, int init, int max) {
    for (int i = 0; i < SEMAS; i++) {
        if (__atomic_test_and_set(&s_semaUsed[i], __ATOMIC_ACQUIRE)) continue;
        LightSemaphore_Init(&s_semas[i], (s16)init, (s16)(max > 32767 ? 32767 : max));
        return i;
    }
    return -1;
}
void sysSemaWait(SysSema s) { if (s >= 0) LightSemaphore_Acquire(&s_semas[s], 1); }
void sysSemaSignal(SysSema s) {
    if (s < 0) return;
    LightSemaphore& l = s_semas[s];
    if (l.current_count < l.max_count) LightSemaphore_Release(&l, 1);
}
void sysSemaDelete(SysSema s) { if (s >= 0) __atomic_clear(&s_semaUsed[s], __ATOMIC_RELEASE); }

unsigned int sysFreeMem() { return 0; }
unsigned int sysMaxFreeMem() { return 0; }
