
#include "platform/sys.h"
#include <kernel.h>
#include <timer.h>
#include <delaythread.h>
#include <cstdlib>
#include <cstring>
#include <cstdint>
#include <malloc.h>

extern void* _gp;

namespace {
const int SLOTS = 16;

struct Thread {
    bool used = false, detached = false;
    int tid = -1, done = -1;
    SysThreadFn fn = 0;
    unsigned int argSize = 0;
    void* arg = 0;
    void* stack = 0;
};
Thread s_threads[SLOTS];

bool valid(SysThread t) { return t >= 0 && t < SLOTS && s_threads[t].used; }

void release(Thread& t) {
    DeleteThread(t.tid);
    DeleteSema(t.done);
    free(t.stack);
    t = Thread();
}

bool dormant(int tid) {
    ee_thread_status_t st;
    return ReferThreadStatus(tid, &st) >= 0 && (st.status & THS_DORMANT);
}

void reclaim() {
    for (Thread& t : s_threads)
        if (t.used && t.detached && dormant(t.tid)) release(t);
}

void trampoline(void* p) {
    Thread& t = s_threads[(int)(intptr_t)p];
    t.fn(t.argSize, t.arg);
    free(t.arg);
    t.arg = 0;
    SignalSema(t.done);
    ExitThread();
}
}

unsigned long long sysTimeUs64() {
    const unsigned long long t = GetTimerSystemTime(), K = 1820444ull;
    return ((t >> 16) * K >> 12) + ((t & 0xFFFF) * K >> 28);
}
unsigned int sysTimeUs() { return (unsigned int)sysTimeUs64(); }
void sysSleepUs(unsigned int us) { DelayThread((s32)us); }

SysThread sysThreadCreate(const char*, SysThreadFn fn, int prio, int stackBytes, int) {
    reclaim();
    for (int i = 0; i < SLOTS; i++) {
        Thread& t = s_threads[i];
        if (t.used) continue;
        t.stack = memalign(64, stackBytes);
        ee_sema_t sd = {};
        sd.init_count = 0;
        sd.max_count = 1;
        t.done = CreateSema(&sd);
        ee_thread_t td = {};
        td.func = (void*)trampoline;
        td.stack = t.stack;
        td.stack_size = stackBytes;
        td.gp_reg = &_gp;
        td.initial_priority = prio;
        t.tid = t.stack && t.done >= 0 ? CreateThread(&td) : -1;
        if (t.tid < 0) {
            if (t.done >= 0) DeleteSema(t.done);
            free(t.stack);
            t = Thread();
            return -1;
        }
        t.used = true;
        t.fn = fn;
        return i;
    }
    return -1;
}

int sysThreadStart(SysThread t, unsigned int argSize, void* argp) {
    if (!valid(t)) return -1;

    Thread& th = s_threads[t];
    th.argSize = argSize;
    th.arg = 0;
    if (argSize && argp) { th.arg = malloc(argSize); memcpy(th.arg, argp, argSize); }
    return StartThread(th.tid, (void*)(intptr_t)t) < 0 ? -1 : 0;
}

int sysThreadWaitEnd(SysThread t) {
    if (!valid(t)) return -1;
    WaitSema(s_threads[t].done);
    SignalSema(s_threads[t].done);
    return 0;
}

int sysThreadDelete(SysThread t) {
    if (!valid(t)) return -1;
    if (dormant(s_threads[t].tid)) release(s_threads[t]);
    else s_threads[t].detached = true;
    return 0;
}

void sysThreadExitDelete() {
    const int tid = GetThreadId();
    for (Thread& t : s_threads)
        if (t.used && t.tid == tid) t.detached = true;
}

int sysThreadId() { return GetThreadId(); }
int sysThreadPriority() {
    ee_thread_status_t st;
    return ReferThreadStatus(GetThreadId(), &st) >= 0 ? st.current_priority : 0x20;
}
void sysThreadSetPriority(int prio) { ChangeThreadPriority(GetThreadId(), prio); }

SysSema sysSemaCreate(const char*, int init, int max) {
    ee_sema_t sd = {};
    sd.init_count = init;
    sd.max_count = max;
    return CreateSema(&sd);
}
void sysSemaWait(SysSema s) { WaitSema(s); }
void sysSemaSignal(SysSema s) { SignalSema(s); }
void sysSemaDelete(SysSema s) { DeleteSema(s); }

unsigned int sysFreeMem() { return 0; }
unsigned int sysMaxFreeMem() { return 0; }
