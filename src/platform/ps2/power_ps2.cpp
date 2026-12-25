
#include "platform/power.h"
#include <kernel.h>
#define NEWLIB_PORT_AWARE
#include <fileXio_rpc.h>

extern bool g_ps2Pfs;

namespace {
int s_lock = -1, s_held = 0;
}

void powerHoldInit() {
    ee_sema_t sd = {};
    sd.init_count = 1;
    sd.max_count = 1;
    s_lock = CreateSema(&sd);
}
void powerHoldAcquire() {
    if (s_lock >= 0) WaitSema(s_lock);
    s_held++;
    if (s_lock >= 0) SignalSema(s_lock);
}
void powerHoldRelease() {
    if (s_lock >= 0) WaitSema(s_lock);
    if (--s_held <= 0) {
        s_held = 0;
        if (g_ps2Pfs) fileXioSync("pfs0:", FXIO_WAIT);
    }
    if (s_lock >= 0) SignalSema(s_lock);
}
