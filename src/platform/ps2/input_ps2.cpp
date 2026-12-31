
#include "platform/input.h"
#include <kernel.h>
#include <libpad.h>
#include <loadfile.h>
#include "world/level/level.h"

namespace {

void neutral(InputPad* pad) {
    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
}

struct Port {
    alignas(64) char buf[256];
    bool open, analogSet;
    InputPad now;
    volatile unsigned int tapped;
    volatile int unread;
    int bad;
} s_port[MAX_LOCAL_PLAYERS];
int s_wake = -1, s_intc = -1;

bool readPad(int port, InputPad* pad);
void freshen(int port) {
    Port& o = s_port[port];
    if (!o.analogSet) return;
    InputPad p;
    if (!readPad(port, &p)) return;
    DI();
    o.tapped |= p.buttons & ~o.now.buttons;
    o.now = p;
    EI();
}

int onVblank(int) { iSignalSema(s_wake); ExitHandler(); return 0; }
void padThread(void*) {
    for (;;) {
        WaitSema(s_wake);
        for (int i = 0; i < MAX_LOCAL_PLAYERS; i++) {
            Port& o = s_port[i];
            InputPad p;

            if (readPad(i, &p)) o.bad = 0;
            else if (++o.bad < 2) p = o.now;
            DI();

            if (++o.unread > 15) o.tapped = 0;
            o.tapped |= p.buttons & ~o.now.buttons;
            o.now = p;
            EI();
        }
    }
}
}

void inputInit() {

    extern bool g_ps2OwnIop;
    if (!g_ps2OwnIop) {
        SifLoadModule("rom0:SIO2MAN", 0, 0);
        SifLoadModule("rom0:PADMAN", 0, 0);
    }
    if (padInit(0) != 1) return;
    for (int i = 0; i < MAX_LOCAL_PLAYERS; i++) {
        s_port[i].open = padPortOpen(i, 0, s_port[i].buf) != 0;
        neutral(&s_port[i].now);
    }
    ee_sema_t sema = {};
    sema.max_count = 1;
    s_wake = CreateSema(&sema);
    static unsigned char stack[0x2000] __attribute__((aligned(16)));
    ee_thread_t td = {};
    td.func = (void*)padThread;
    td.stack = stack;
    td.stack_size = sizeof stack;
    td.gp_reg = &_gp;
    td.initial_priority = 0x17;
    const int th = s_wake >= 0 ? CreateThread(&td) : -1;
    if (th < 0 || StartThread(th, 0) < 0) { s_wake = -1; return; }
    s_intc = AddIntcHandler(INTC_VBLANK_S, onVblank, -1);
    EnableIntc(INTC_VBLANK_S);
}

namespace {
bool readPad(int port, InputPad* pad) {
    Port& o = s_port[port];
    neutral(pad);
    if (!o.open) return false;
    const int state = padGetState(port, 0);
    if (state != PAD_STATE_STABLE && state != PAD_STATE_FINDCTP1) {
        if (state == PAD_STATE_DISCONN) o.analogSet = false;
        return false;
    }

    if (!o.analogSet && state == PAD_STATE_STABLE) {
        padSetMainMode(port, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
        o.analogSet = true;
        return false;
    }
    struct padButtonStatus st;
    if (padRead(port, 0, &st) == 0 || !st.mode || !st.btns) return false;
    pad->buttons = 0xFFFFu ^ st.btns;
    if ((st.mode >> 4) == 0x7) {
        pad->lx = st.ljoy_h; pad->ly = st.ljoy_v;
        pad->rx = st.rjoy_h; pad->ry = st.rjoy_v;

        if (!pad->rx && !pad->ry) pad->rx = 1;
    }
    return true;
}
}

void inputPeekPlayer(int port, InputPad* pad) {
    if (s_wake < 0) { readPad(port, pad); return; }
    Port& o = s_port[port];
    freshen(port);
    DI();
    *pad = o.now;
    pad->buttons |= o.tapped;
    o.tapped = 0;
    o.unread = 0;
    EI();
}
void inputPeek(InputPad* pad) { inputPeekPlayer(0, pad); }
bool inputSecondPad() { return s_port[1].analogSet; }
void inputSticks(InputPad* pad) {
    const int port = g_level.currentPlayerIdx();
    if (s_wake < 0) { readPad(port, pad); return; }
    freshen(port);
    DI();
    *pad = s_port[port].now;
    EI();
}

void inputRead(InputPad* pad) { inputPeek(pad); }

void ps2InputStop() { if (s_intc >= 0) RemoveIntcHandler(INTC_VBLANK_S, s_intc); s_intc = -1; }
bool inputStripSystem(InputPad*) { return false; }
