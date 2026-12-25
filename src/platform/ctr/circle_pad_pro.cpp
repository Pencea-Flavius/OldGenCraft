
#include "platform/ctr/circle_pad_pro.h"
#include <cstdlib>
#include <malloc.h>
#include <cstring>

namespace {
const u32 SHARED = 0x1000, RECV_PACKETS = 160, RECV = 2000 + RECV_PACKETS * 8, SEND_PACKETS = 32, SEND = 512 + SEND_PACKETS * 8;
static_assert(RECV + SEND + 0x30 <= SHARED, "status, two buffers and what is in them");
const s64 MS = 1000000;
Handle s_ir = 0, s_block = 0, s_quit = 0, s_got = 0;
u8* s_shared = 0;
u32 s_next = 0;
Thread s_thread = 0;
volatile u32 s_keys = 0, s_stick = 0;

Result call(u32 header, u32 a = 0, u32* out = 0) {
    u32* c = getThreadCommandBuffer();
    c[0] = header; c[1] = a;
    const Result r = svcSendSyncRequest(s_ir);
    if (R_FAILED(r)) return r;
    if (out) *out = c[3];
    return (Result)c[1];
}
Result open() {
    u32* c = getThreadCommandBuffer();
    c[0] = IPC_MakeHeader(0x18, 6, 2);
    c[1] = SHARED; c[2] = RECV; c[3] = RECV_PACKETS; c[4] = SEND; c[5] = SEND_PACKETS;
    c[6] = 4;
    c[7] = IPC_Desc_SharedHandles(1); c[8] = s_block;
    const Result r = svcSendSyncRequest(s_ir);
    s_next = 0;
    return R_FAILED(r) ? r : (Result)c[1];
}
Result say(const u8* what, u32 size) {
    u32* c = getThreadCommandBuffer();
    c[0] = IPC_MakeHeader(0xD, 1, 2);
    c[1] = size; c[2] = IPC_Desc_StaticBuffer(size, 0); c[3] = (u32)what;
    const Result r = svcSendSyncRequest(s_ir);
    return R_FAILED(r) ? r : (Result)c[1];
}
u8 crc8(const u8* p, int n) {
    u8 c = 0;
    while (n--) { c ^= *p++; for (int i = 0; i < 8; i++) c = (u8)(c << 1 ^ (c & 0x80 ? 7 : 0)); }
    return c;
}

int take(u8* out, int room) {
    if (!*(volatile u32*)(s_shared + 0x18)) return 0;
    const u8* const places = s_shared + 0x20;
    const u8* const bytes = places + RECV_PACKETS * 8;
    const u32 ring = RECV - RECV_PACKETS * 8;
    u32 at, size;
    memcpy(&at, places + s_next * 8, 4);
    memcpy(&size, places + s_next * 8 + 4, 4);
    static u8 raw[128];
    int n = 0;
    if (size >= 4 && size <= sizeof raw) {
        for (u32 i = 0; i < size; i++) raw[i] = bytes[(at + i) % ring];
        const int head = raw[2] & 0x40 ? 4 : 3;
        n = raw[2] & 0x3F;
        if (head == 4) n = n << 8 | raw[3];
        if (n > room || head + n + 1 != (int)size || crc8(raw, size)) n = 0;
        else memcpy(out, raw + head, n);
    }
    call(IPC_MakeHeader(0x19, 1, 0), 1);
    s_next = (s_next + 1) % RECV_PACKETS;
    return n;
}

int ask(const u8* what, int size, u8* answer, int want, u8 id) {
    for (int tries = 0; tries < 4; tries++) {
        say(what, size);
        const Handle ev[2] = { s_got, s_quit };
        s32 which = -1;
        const Result r = svcWaitSynchronizationN(&which, ev, 2, false, 50 * MS);
        if (R_FAILED(r) || R_DESCRIPTION(r) == RD_TIMEOUT) continue;
        if (which == 1) return -1;
        for (int n; *(volatile u32*)(s_shared + 0x18); )
            if ((n = take(answer, want)) == want && answer[0] == id) return 1;
    }
    return 0;
}
struct Rest { int x, y; float kx, ky; };
int calibration(Rest* c) {

    for (int off = 0; off <= 0x400; off += 0x400) {
        const u8 what[6] = { 2, 100, (u8)off, (u8)(off >> 8), 0x40, 0 };
        u8 a[5 + 0x40];
        const int r = ask(what, sizeof what, a, sizeof a, 0x11);
        if (r != 1) return r;
        for (const u8* s = a + 5; s < a + sizeof a; s += 16) {
            if (crc8(s, 15) != s[15]) continue;
            c->x = s[1] | (s[2] & 15) << 8;
            c->y = s[2] >> 4 | s[3] << 4;
            memcpy(&c->kx, s + 4, 4); memcpy(&c->ky, s + 8, 4);
            return 1;
        }
    }
    return 0;
}
int along(int raw, int rest, float k) {
    const float v = (float)(raw - rest) * k / 8;
    return v > 156 ? 156 : v < -156 ? -156 : (int)v;
}
void run(void*) {
    for (bool quit = false; !quit; ) {
        Handle status = 0;
        s_got = 0;

        const bool there = R_SUCCEEDED(open());
        if (there && R_SUCCEEDED(call(IPC_MakeHeader(0xC, 0, 0), 0, &status)) &&
            R_SUCCEEDED(call(IPC_MakeHeader(0xA, 0, 0), 0, &s_got))) {
            for (int tries = 0; tries < 4 && !quit; tries++) {
                call(IPC_MakeHeader(6, 1, 0), 1);
                const Handle ev[2] = { status, s_quit };
                s32 which = -1;
                const Result r = svcWaitSynchronizationN(&which, ev, 2, false, 14 * MS);
                if (R_SUCCEEDED(r) && R_DESCRIPTION(r) != RD_TIMEOUT) quit = which == 1;
                if (quit || *(volatile u8*)(s_shared + 8) == 2) break;

                if (R_SUCCEEDED(call(IPC_MakeHeader(9, 0, 0)))) svcWaitSynchronization(status, 14 * MS);
            }
            Rest c;
            int ok = !quit && *(volatile u8*)(s_shared + 8) == 2 ? calibration(&c) : 0;
            while (ok == 1 && *(volatile u8*)(s_shared + 8) == 2) {
                const u8 what[3] = { 1, 0x20, 0x87 };
                u8 a[6];
                ok = ask(what, sizeof what, a, sizeof a, 0x10);
                if (ok != 1) break;
                const int x = along(a[1] | (a[2] & 15) << 8, c.x, c.kx), y = along(a[2] >> 4 | a[3] << 4, c.y, c.ky);
                s_stick = (u32)(u16)x | (u32)(u16)y << 16;
                s_keys = CPP_THERE | (a[4] & 0x20 ? 0 : KEY_ZL) | (a[4] & 0x40 ? 0 : KEY_ZR) | (a[4] & 0x80 ? 0 : KEY_R);
            }
            quit |= ok < 0;
        }
        s_keys = s_stick = 0;
        if (there) {
            call(IPC_MakeHeader(9, 0, 0));
            call(IPC_MakeHeader(3, 0, 0));
            call(IPC_MakeHeader(4, 0, 0));
            call(IPC_MakeHeader(2, 0, 0));
        }
        if (status) svcCloseHandle(status);
        if (s_got) svcCloseHandle(s_got);
        if (!quit) quit = R_DESCRIPTION(svcWaitSynchronization(s_quit, 1000 * MS)) != RD_TIMEOUT;
    }
}
void stop() {
    if (!s_thread) return;
    svcSignalEvent(s_quit);
    if (R_FAILED(threadJoin(s_thread, 2000 * MS))) return;
    threadFree(s_thread);
    s_thread = 0;
}
bool ready() {
    if (R_FAILED(srvGetServiceHandle(&s_ir, "ir:USER"))) return false;
    s_shared = (u8*)memalign(0x1000, SHARED);
    if (!s_shared) return false;
    memset(s_shared, 0, SHARED);

    if (R_FAILED(svcCreateMemoryBlock(&s_block, (u32)s_shared, SHARED, MEMPERM_READ, MEMPERM_READWRITE)) ||
        R_FAILED(svcCreateEvent(&s_quit, RESET_STICKY))) return false;
    atexit(stop);
    return true;
}
}

void cppSet(bool on) {
    static bool was = false;
    if (on == was) return;
    was = on;
    if (!on) { stop(); return; }
    static const bool ok = ready();
    if (!ok || s_thread) return;
    svcClearEvent(s_quit);
    s_thread = threadCreate(run, 0, 0x1000, 0x28, -2, false);
}
u32 cppRead(circlePosition* stick) {
    const u32 s = s_stick;
    stick->dx = (s16)s;
    stick->dy = (s16)(s >> 16);
    return s_keys;
}
