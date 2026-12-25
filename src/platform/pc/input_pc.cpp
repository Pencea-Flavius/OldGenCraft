
#include "platform/input.h"
#include "platform/menu_pointer.h"
#include "platform/pc/pc_window.h"
#include "render/render_manager.h"
#include <cmath>
#include <SDL2/SDL.h>

static SDL_GameController* s_pad = 0;
static bool s_gameplay = false, s_taken = false;
unsigned int menuFaceSwap(unsigned int buttons);
static unsigned int s_escBit = 0;
static int s_wheel = 0;

namespace {
unsigned int s_frame = ~0u;
bool s_container = false, s_containerAsked = false;
static bool s_wheelOwn = false, s_wheelOwnAsked = false;
static int s_ownWheel = 0;
bool s_ownCursor = false, s_ownCursorAsked = false;
bool s_leftWas = false, s_rightWas = false;
}

void inputPcOwnCursor() { s_ownCursorAsked = true; }
void inputPcModal() { s_drawnN[s_cur] = 0; }

int inputPcWheel() {
    s_wheelOwnAsked = true;
    const int n = s_ownWheel;
    s_ownWheel = 0;
    return n;
}

bool inputPcPointer(float* x, float* y) {
    s_containerAsked = true;
    *x = s_mx; *y = s_my;
    return s_moved;
}

void inputInit() {
    SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER);
}

void pcInputEvent(const SDL_Event& e) {
    if (e.type == SDL_MOUSEWHEEL) { s_wheel += e.wheel.y; s_menuWheel += e.wheel.y; }
}

static void perFrame() {

    if (s_gameplay != s_taken) {
        s_gameplay = s_taken;
        SDL_SetRelativeMouseMode(s_gameplay ? SDL_TRUE : SDL_FALSE);
        SDL_GetRelativeMouseState(0, 0);
    }
    s_taken = false;

    if (s_ownCursor != s_ownCursorAsked) {
        s_ownCursor = s_ownCursorAsked;
        SDL_ShowCursor(s_ownCursor ? SDL_DISABLE : SDL_ENABLE);
    }
    s_ownCursorAsked = false;
    s_container = s_containerAsked;
    s_containerAsked = false;
    s_wheelOwn = s_wheelOwnAsked;
    s_wheelOwnAsked = false;
    if (s_wheelOwn) { s_ownWheel += s_menuWheel; s_menuWheel = 0; } else s_ownWheel = 0;
    const int last = s_cur;
    s_cur ^= 1;
    s_drawnN[s_cur] = 0;

    int wx, wy, ww, wh;
    const Uint32 m = SDL_GetMouseState(&wx, &wy);
    SDL_GetWindowSize(pcWindow(), &ww, &wh);
    const float mx = ww > 0 ? wx * (float)Renderer::SCREEN_WIDTH / ww : 0;
    const float my = wh > 0 ? wy * (float)Renderer::SCREEN_HEIGHT / wh : 0;
    s_moved = mx != s_mx || my != s_my;
    s_mx = mx; s_my = my;
    const bool left = m & SDL_BUTTON(SDL_BUTTON_LEFT), right = m & SDL_BUTTON(SDL_BUTTON_RIGHT);
    s_lastSynth = s_synth;
    s_synth = 0;
    if (s_gameplay) { s_menuWheel = 0; s_tx = -1; }
    else if (s_container) {
        s_tx = -1;
        if (!s_lastSynth && s_menuWheel) {
            s_synth = s_menuWheel > 0 ? BTN_UP : BTN_DOWN;
            s_menuWheel += s_menuWheel > 0 ? -1 : 1;
        }
    }
    else menuMouse(s_drawn[last], s_drawnN[last], left, left && !s_leftWas, right && !s_rightWas);
    s_leftWas = left; s_rightWas = right;
}

static unsigned char axis(Sint16 v) { return (unsigned char)((v + 32768) >> 8); }

void inputPeek(InputPad* pad) {
    if (g_renderer.FrameId() != s_frame) { s_frame = g_renderer.FrameId(); perFrame(); }
    if (!s_pad || !SDL_GameControllerGetAttached(s_pad)) {
        s_pad = 0;
        for (int i = 0; i < SDL_NumJoysticks() && !s_pad; i++)
            if (SDL_IsGameController(i)) s_pad = SDL_GameControllerOpen(i);
    }
    unsigned int b = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
    if (s_pad) {
        static const struct { SDL_GameControllerButton sdl; unsigned int bit; } kMap[] = {
            { SDL_CONTROLLER_BUTTON_A, BTN_CROSS },     { SDL_CONTROLLER_BUTTON_B, BTN_CIRCLE },
            { SDL_CONTROLLER_BUTTON_X, BTN_SQUARE },    { SDL_CONTROLLER_BUTTON_Y, BTN_TRIANGLE },
            { SDL_CONTROLLER_BUTTON_START, BTN_START }, { SDL_CONTROLLER_BUTTON_BACK, BTN_SELECT },
            { SDL_CONTROLLER_BUTTON_DPAD_UP, BTN_UP },  { SDL_CONTROLLER_BUTTON_DPAD_DOWN, BTN_DOWN },
            { SDL_CONTROLLER_BUTTON_DPAD_LEFT, BTN_LEFT }, { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, BTN_RIGHT },
            { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, BTN_L1 }, { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, BTN_R1 },
            { SDL_CONTROLLER_BUTTON_LEFTSTICK, BTN_L3 },    { SDL_CONTROLLER_BUTTON_RIGHTSTICK, BTN_R3 },
        };
        for (const auto& m : kMap) if (SDL_GameControllerGetButton(s_pad, m.sdl)) b |= m.bit;

        if (SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 16000) b |= BTN_LTRIGGER;
        if (SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 16000) b |= BTN_RTRIGGER;
        pad->lx = axis(SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTX));
        pad->ly = axis(SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_LEFTY));
        pad->rx = axis(SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_RIGHTX));
        pad->ry = axis(SDL_GameControllerGetAxis(s_pad, SDL_CONTROLLER_AXIS_RIGHTY));

        if (!pad->rx && !pad->ry) pad->rx = 1;
    }
    const Uint8* k = SDL_GetKeyboardState(0);
    static const struct { SDL_Scancode sc; unsigned int bit; } kKeys[] = {
        { SDL_SCANCODE_UP, BTN_UP }, { SDL_SCANCODE_DOWN, BTN_DOWN },
        { SDL_SCANCODE_LEFT, BTN_LEFT }, { SDL_SCANCODE_RIGHT, BTN_RIGHT },
        { SDL_SCANCODE_RETURN, BTN_SELECT },
        { SDL_SCANCODE_C, BTN_SQUARE },
        { SDL_SCANCODE_LSHIFT, BTN_R3 },
        { SDL_SCANCODE_F5, BTN_L3 },
    };
    for (const auto& m : kKeys) if (k[m.sc]) b |= m.bit;

    if (!s_gameplay && k[SDL_SCANCODE_TAB]) b |= BTN_RTRIGGER;

    if (!k[SDL_SCANCODE_ESCAPE]) s_escBit = 0;
    else if (!s_escBit) s_escBit = s_gameplay ? BTN_START : menuFaceSwap(BTN_CIRCLE);
    b |= s_escBit;

    static unsigned int eBit = 0;
    if (!k[SDL_SCANCODE_E]) eBit = 0;
    else if (!eBit) eBit = s_container ? menuFaceSwap(BTN_CIRCLE) : BTN_TRIANGLE;
    b |= eBit;

    static unsigned int spaceBit = 0, qBit = 0;
    if (!k[SDL_SCANCODE_SPACE]) spaceBit = 0;
    else if (!spaceBit) spaceBit = s_gameplay ? BTN_CROSS : menuFaceSwap(BTN_CROSS);
    if (!k[SDL_SCANCODE_Q]) qBit = 0;
    else if (!qBit) qBit = s_gameplay ? BTN_CIRCLE : menuFaceSwap(BTN_CIRCLE);
    b |= spaceBit | qBit;
    const Uint32 mb = SDL_GetMouseState(0, 0);
    if (s_gameplay) {
        if (mb & SDL_BUTTON(SDL_BUTTON_LEFT))  b |= BTN_RTRIGGER;
        if (mb & SDL_BUTTON(SDL_BUTTON_RIGHT)) b |= BTN_LTRIGGER;
    } else if (s_container) {
        if (mb & SDL_BUTTON(SDL_BUTTON_LEFT)) b |= k[SDL_SCANCODE_LSHIFT] ? BTN_TRIANGLE : menuFaceSwap(BTN_CROSS);
        if (mb & SDL_BUTTON(SDL_BUTTON_RIGHT)) b |= BTN_SQUARE;
        b &= ~BTN_R3;
    }
    b |= s_synth;

    extern int g_southpaw;
    const bool right = g_southpaw && s_gameplay;
    unsigned char& wx = right ? pad->rx : pad->lx;
    unsigned char& wy = right ? pad->ry : pad->ly;
    if (k[SDL_SCANCODE_A]) wx = 1;
    if (k[SDL_SCANCODE_D]) wx = 255;
    if (k[SDL_SCANCODE_W]) wy = 1;
    if (k[SDL_SCANCODE_S]) wy = 255;
    pad->buttons = b;
}

void inputPcTake(InputPcExtra* out) {
    s_taken = true;
    const Uint8* k = SDL_GetKeyboardState(0);
    static Uint8 was[SDL_NUM_SCANCODES];
    auto edge = [&](SDL_Scancode sc) { return k[sc] && !was[sc]; };
    out->lookX = out->lookY = 0;
    if (s_gameplay) SDL_GetRelativeMouseState(&out->lookX, &out->lookY);
    out->slotSet = -1;
    for (int i = 0; i < 9; i++) if (edge((SDL_Scancode)(SDL_SCANCODE_1 + i))) out->slotSet = i;
    out->slotStep = -s_wheel;
    s_wheel = 0;
    out->toggleHud = edge(SDL_SCANCODE_F1);
    out->toggleDebug = edge(SDL_SCANCODE_F3);
    for (int i = 0; i < SDL_NUM_SCANCODES; i++) was[i] = k[i];
}

void inputRead(InputPad* pad) {
    SDL_PumpEvents();
    inputPeek(pad);
}

bool inputStripSystem(InputPad*) { return false; }
