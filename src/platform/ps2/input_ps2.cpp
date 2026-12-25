
#include "platform/input.h"
#include <kernel.h>
#include <libpad.h>
#include <loadfile.h>

namespace {
alignas(64) char s_padBuf[256];
bool s_open = false, s_analogSet = false;

void neutral(InputPad* pad) {
    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
}

InputPad s_now;
volatile unsigned int s_tapped = 0;
volatile int s_unread = 0;
int s_wake = -1, s_intc = -1;

int onVblank(int) { iSignalSema(s_wake); ExitHandler(); return 0; }
void readPad(InputPad* pad);
void padThread(void*) {
    for (;;) {
        WaitSema(s_wake);
        InputPad p;
        readPad(&p);
        DI();

        if (++s_unread > 15) s_tapped = 0;
        s_tapped |= p.buttons & ~s_now.buttons;
        s_now = p;
        EI();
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
    s_open = padPortOpen(0, 0, s_padBuf) != 0;
    neutral(&s_now);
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
void readPad(InputPad* pad) {
    neutral(pad);
    if (!s_open) return;
    const int state = padGetState(0, 0);
    if (state != PAD_STATE_STABLE && state != PAD_STATE_FINDCTP1) {
        if (state == PAD_STATE_DISCONN) s_analogSet = false;
        return;
    }

    if (!s_analogSet && state == PAD_STATE_STABLE) {
        padSetMainMode(0, 0, PAD_MMODE_DUALSHOCK, PAD_MMODE_LOCK);
        s_analogSet = true;
        return;
    }
    struct padButtonStatus st;
    if (padRead(0, 0, &st) == 0) return;
    pad->buttons = 0xFFFFu ^ st.btns;
    if ((st.mode >> 4) == 0x7) {
        pad->lx = st.ljoy_h; pad->ly = st.ljoy_v;
        pad->rx = st.rjoy_h; pad->ry = st.rjoy_v;

        if (!pad->rx && !pad->ry) pad->rx = 1;
    }
}
}

void inputPeek(InputPad* pad) {
    if (s_wake < 0) { readPad(pad); return; }
    DI();
    *pad = s_now;
    pad->buttons |= s_tapped;
    s_tapped = 0;
    s_unread = 0;
    EI();
}
void inputSticks(InputPad* pad) {
    if (s_wake < 0) { readPad(pad); return; }
    DI();
    *pad = s_now;
    EI();
}

void inputRead(InputPad* pad) { inputPeek(pad); }

void ps2InputStop() { if (s_intc >= 0) RemoveIntcHandler(INTC_VBLANK_S, s_intc); s_intc = -1; }
bool inputStripSystem(InputPad*) { return false; }
