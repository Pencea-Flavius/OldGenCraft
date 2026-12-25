
#include "platform/sys.h"
#include <chrono>
#include <condition_variable>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <thread>

namespace {
const int MAX_HANDLES = 64;

struct Thread {
    SysThreadFn fn = 0;
    std::thread th;
    bool used = false;
};
struct Sema {
    std::mutex m;
    std::condition_variable cv;
    int count = 0, max = 0;
    bool used = false;
};
Thread s_threads[MAX_HANDLES];
Sema s_semas[MAX_HANDLES];
std::mutex s_tableLock;
const auto s_boot = std::chrono::steady_clock::now();
thread_local int t_threadId = 0;

bool validThread(SysThread t) { return t >= 0 && t < MAX_HANDLES && s_threads[t].used; }
bool validSema(SysSema s) { return s >= 0 && s < MAX_HANDLES && s_semas[s].used; }
}

unsigned long long sysTimeUs64() {
    return (unsigned long long)std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now() - s_boot).count();
}
unsigned int sysTimeUs() { return (unsigned int)sysTimeUs64(); }
void sysSleepUs(unsigned int us) { std::this_thread::sleep_for(std::chrono::microseconds(us)); }

SysThread sysThreadCreate(const char*, SysThreadFn fn, int, int, int) {
    std::lock_guard<std::mutex> g(s_tableLock);
    for (int i = 0; i < MAX_HANDLES; i++)
        if (!s_threads[i].used && !s_threads[i].th.joinable()) {
            s_threads[i].used = true;
            s_threads[i].fn = fn;
            return i;
        }
    return -1;
}

int sysThreadStart(SysThread t, unsigned int argSize, void* argp) {
    if (!validThread(t)) return -1;

    void* copy = 0;
    if (argSize && argp) { copy = malloc(argSize); memcpy(copy, argp, argSize); }

    std::lock_guard<std::mutex> g(s_tableLock);
    SysThreadFn fn = s_threads[t].fn;
    s_threads[t].th = std::thread([fn, argSize, copy, t]() {
        t_threadId = t + 1;
        fn(argSize, copy);
        free(copy);
    });
    return 0;
}

int sysThreadWaitEnd(SysThread t) {
    if (!validThread(t)) return -1;
    if (s_threads[t].th.joinable()) s_threads[t].th.join();
    return 0;
}

int sysThreadDelete(SysThread t) {
    if (!validThread(t)) return -1;
    if (s_threads[t].th.joinable()) s_threads[t].th.detach();
    s_threads[t].used = false;
    return 0;
}

void sysThreadExitDelete() {
    const int t = t_threadId - 1;
    if (!validThread(t)) return;
    std::lock_guard<std::mutex> g(s_tableLock);
    if (s_threads[t].th.joinable()) s_threads[t].th.detach();
    s_threads[t].used = false;
}

int sysThreadId() { return t_threadId; }
int sysThreadPriority() { return 0x20; }
void sysThreadSetPriority(int) {}

SysSema sysSemaCreate(const char*, int init, int max) {
    std::lock_guard<std::mutex> g(s_tableLock);
    for (int i = 0; i < MAX_HANDLES; i++)
        if (!s_semas[i].used) {
            s_semas[i].used = true;
            s_semas[i].count = init;
            s_semas[i].max = max;
            return i;
        }
    return -1;
}

void sysSemaWait(SysSema s) {
    if (!validSema(s)) return;
    Sema& m = s_semas[s];
    std::unique_lock<std::mutex> l(m.m);
    m.cv.wait(l, [&] { return m.count > 0; });
    m.count--;
}

void sysSemaSignal(SysSema s) {
    if (!validSema(s)) return;
    Sema& m = s_semas[s];
    {
        std::lock_guard<std::mutex> l(m.m);
        if (m.count < m.max) m.count++;
    }
    m.cv.notify_one();
}

void sysSemaDelete(SysSema s) {
    if (validSema(s)) s_semas[s].used = false;
}

unsigned int sysFreeMem() { return 512u << 20; }
unsigned int sysMaxFreeMem() { return 512u << 20; }
