
#include "platform/sys.h"
#include <gccore.h>
#include <ogc/lwp_watchdog.h>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <unistd.h>

namespace {
const int SLOTS = 16;
struct Thread {
    bool used, started, detached;
    volatile bool done;
    lwp_t id;
    SysThreadFn fn;
    int prio;
    unsigned int argSize;
    void* arg;
    void* stack;
    int stackBytes;
};
Thread s_threads[SLOTS];
int s_mainPrio = 0x20;

int lwpPrio(int psp) {
    const int p = 64 + (0x20 - psp) * 2;
    return p < 1 ? 1 : p > 126 ? 126 : p;
}
bool valid(SysThread t) { return t >= 0 && t < SLOTS && s_threads[t].used; }

void release(Thread& t) {
    if (t.started) LWP_JoinThread(t.id, 0);
    free(t.arg);
    free(t.stack);
    memset(&t, 0, sizeof t);
}
void reclaim() {
    for (Thread& t : s_threads) if (t.used && t.detached && t.done) release(t);
}
void* trampoline(void* p) {
    Thread& t = *(Thread*)p;
    t.fn(t.argSize, t.arg);
    t.done = true;
    return 0;
}
Thread* self() {
    const lwp_t me = LWP_GetSelf();
    for (Thread& t : s_threads) if (t.used && t.started && t.id == me) return &t;
    return 0;
}
}

unsigned long long sysTimeUs64() {
    static const u64 s_boot = gettime();
    return ticks_to_microsecs(gettime() - s_boot);
}
unsigned int sysTimeUs() { return (unsigned int)sysTimeUs64(); }
void sysSleepUs(unsigned int us) { usleep(us); }

SysThread sysThreadCreate(const char*, SysThreadFn fn, int prio, int stackBytes, int) {
    reclaim();
    for (int i = 0; i < SLOTS; i++) {
        Thread& t = s_threads[i];
        if (t.used) continue;
        t.stackBytes = stackBytes + 16384;
        t.stack = memalign(32, t.stackBytes);
        if (!t.stack) return -1;
        t.used = true;
        t.fn = fn;
        t.prio = prio;
        return i;
    }
    return -1;
}
int sysThreadStart(SysThread h, unsigned int argSize, void* argp) {
    if (!valid(h)) return -1;
    Thread& t = s_threads[h];
    if (argSize && argp) {
        t.arg = malloc(argSize);
        if (!t.arg) return -1;
        memcpy(t.arg, argp, argSize);
        t.argSize = argSize;
    }

    t.started = true;
    if (LWP_CreateThread(&t.id, trampoline, &t, t.stack, t.stackBytes, lwpPrio(t.prio)) < 0) {
        t.started = false;
        return -1;
    }
    return 0;
}
int sysThreadWaitEnd(SysThread h) {
    if (!valid(h)) return -1;
    while (s_threads[h].started && !s_threads[h].done) usleep(500);
    return 0;
}
int sysThreadDelete(SysThread h) {
    if (!valid(h)) return -1;
    Thread& t = s_threads[h];
    if (!t.started || t.done) release(t);
    else t.detached = true;
    return 0;
}

void sysThreadExitDelete() { if (Thread* t = self()) t->detached = true; }
int sysThreadId() { return (int)LWP_GetSelf(); }
int sysThreadPriority() { Thread* t = self(); return t ? t->prio : s_mainPrio; }
void sysThreadSetPriority(int prio) {
    if (Thread* t = self()) t->prio = prio; else s_mainPrio = prio;
    LWP_SetThreadPriority(LWP_GetSelf(), lwpPrio(prio));
}

SysSema sysSemaCreate(const char*, int init, int max) {
    sem_t s;
    return LWP_SemInit(&s, init, max) < 0 ? -1 : (int)s;
}
void sysSemaWait(SysSema s) { LWP_SemWait((sem_t)s); }
void sysSemaSignal(SysSema s) { LWP_SemPost((sem_t)s); }
void sysSemaDelete(SysSema s) { LWP_SemDestroy((sem_t)s); }

unsigned int sysFreeMem() { return 0; }
unsigned int sysMaxFreeMem() { return 0; }
