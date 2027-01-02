
#include "platform/input.h"
#include "world/level/level.h"
#include <SDL.h>
#include <windows.h>
#include <cstdio>

namespace {
SDL_GameController* s_pads[4];
const struct { SDL_GameControllerButton sdl; unsigned int btn; } kButtons[] = {
    { SDL_CONTROLLER_BUTTON_A, BTN_CROSS }, { SDL_CONTROLLER_BUTTON_B, BTN_CIRCLE },
    { SDL_CONTROLLER_BUTTON_X, BTN_SQUARE }, { SDL_CONTROLLER_BUTTON_Y, BTN_TRIANGLE },
    { SDL_CONTROLLER_BUTTON_BACK, BTN_SELECT }, { SDL_CONTROLLER_BUTTON_START, BTN_START },
    { SDL_CONTROLLER_BUTTON_LEFTSTICK, BTN_L3 }, { SDL_CONTROLLER_BUTTON_RIGHTSTICK, BTN_R3 },
    { SDL_CONTROLLER_BUTTON_LEFTSHOULDER, BTN_L1 }, { SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, BTN_R1 },
    { SDL_CONTROLLER_BUTTON_DPAD_UP, BTN_UP }, { SDL_CONTROLLER_BUTTON_DPAD_DOWN, BTN_DOWN },
    { SDL_CONTROLLER_BUTTON_DPAD_LEFT, BTN_LEFT }, { SDL_CONTROLLER_BUTTON_DPAD_RIGHT, BTN_RIGHT },
};

void stick(SDL_GameController* p, SDL_GameControllerAxis x, SDL_GameControllerAxis y, unsigned char* ox, unsigned char* oy) {
    const int a = (SDL_GameControllerGetAxis(p, x) + 32768) >> 8, b = (SDL_GameControllerGetAxis(p, y) + 32768) >> 8;
    if ((a - 128) * (a - 128) + (b - 128) * (b - 128) <= (*ox - 128) * (*ox - 128) + (*oy - 128) * (*oy - 128)) return;
    *ox = (unsigned char)a; *oy = (unsigned char)b;
}
}

void inputInit() {
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)) printf("input: %s\n", SDL_GetError());
}

static void refresh() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {}
    for (SDL_GameController*& p : s_pads) if (p && !SDL_GameControllerGetAttached(p)) { SDL_GameControllerClose(p); p = 0; }
    const int n = SDL_NumJoysticks();
    for (int i = 0; i < n; i++) {
        const SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        if (!SDL_IsGameController(i) || SDL_GameControllerFromInstanceID(id)) continue;
        for (SDL_GameController*& p : s_pads) if (!p) { p = SDL_GameControllerOpen(i); break; }
    }
}
void inputPeekPlayer(int slot, InputPad* pad) {
    refresh();
    pad->buttons = 0;
    pad->lx = pad->ly = pad->rx = pad->ry = 128;
    const bool only = !slot && !s_pads[0] && g_level.localCount() < 2;
    for (SDL_GameController*& at : s_pads) {
        SDL_GameController* const p = at;
        if (!p || (!only && slot != (&at != s_pads))) continue;
        for (const auto& b : kButtons) if (SDL_GameControllerGetButton(p, b.sdl)) pad->buttons |= b.btn;
        if (SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_TRIGGERLEFT) > 8000) pad->buttons |= BTN_LTRIGGER;
        if (SDL_GameControllerGetAxis(p, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) > 8000) pad->buttons |= BTN_RTRIGGER;
        stick(p, SDL_CONTROLLER_AXIS_LEFTX, SDL_CONTROLLER_AXIS_LEFTY, &pad->lx, &pad->ly);
        stick(p, SDL_CONTROLLER_AXIS_RIGHTX, SDL_CONTROLLER_AXIS_RIGHTY, &pad->rx, &pad->ry);
    }
    if (!pad->rx && !pad->ry) pad->rx = 1;
}
void inputPeek(InputPad* pad) { inputPeekPlayer(g_level.currentPlayerIdx(), pad); }
bool inputSecondPad() { return s_pads[1] || s_pads[2] || s_pads[3]; }
void inputRead(InputPad* pad) { Sleep(16); inputPeek(pad); }
bool inputStripSystem(InputPad*) { return false; }
