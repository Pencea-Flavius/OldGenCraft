
#pragma once
#include "world/level/local_players.h"

enum {
    BTN_SELECT   = 0x000001,
    BTN_START    = 0x000008,
    BTN_UP       = 0x000010,
    BTN_RIGHT    = 0x000020,
    BTN_DOWN     = 0x000040,
    BTN_LEFT     = 0x000080,
    BTN_LTRIGGER = 0x000100,
    BTN_RTRIGGER = 0x000200,
    BTN_TRIANGLE = 0x001000,
    BTN_CIRCLE   = 0x002000,
    BTN_CROSS    = 0x004000,
    BTN_SQUARE   = 0x008000,

    BTN_L3       = 0x000002,
    BTN_R3       = 0x000004,
    BTN_L1       = 0x000400,
    BTN_R1       = 0x000800,
    BTN_LESSON   = 0x40000000,
};

struct InputPad {
    unsigned int buttons;
    unsigned char lx, ly, rx, ry;
};

void inputInit();
void inputRead(InputPad* pad);
void inputPeek(InputPad* pad);
#if defined(PLATFORM_PSP) || defined(PLATFORM_3DS)
static inline bool inputSecondPad() { return false; }
static inline void inputPeekPlayer(int slot, InputPad* pad) { if (slot) *pad = InputPad(); else inputPeek(pad); }
#elif MAX_LOCAL_PLAYERS > 1
bool inputSecondPad();
void inputPeekPlayer(int slot, InputPad* pad);
#else
static inline void inputPeekPlayer(int, InputPad* pad) { inputPeek(pad); }
#endif
#if defined(PLATFORM_PS2)
void inputSticks(InputPad* pad);
#else
static inline void inputSticks(InputPad* pad) { inputPeek(pad); }
#endif

bool inputStripSystem(InputPad* pad);

#if defined(PLATFORM_PC)

struct InputPcExtra {
    int lookX, lookY;
    int slotSet;
    int slotStep;
    bool toggleHud;
    bool toggleDebug;
};
void inputPcTake(InputPcExtra* out);

#endif
#if defined(PLATFORM_WII)

void inputPointerLook(float* x, float* y);
#if !defined(PLATFORM_GC)
#define REMOTE_POINTER 1
bool inputPointerShown(float* x, float* y, bool* playing);
#endif
#endif
#if defined(PLATFORM_PC) || defined(PLATFORM_3DS) || defined(REMOTE_POINTER)
#define MENU_POINTER 1

enum { PC_WIDGET_BUTTON, PC_WIDGET_SLIDER, PC_WIDGET_CHECK, PC_WIDGET_TAB };
void inputPcWidget(float x, float y, float w, float h, bool focused, int kind, float value = 0.0f);

bool inputPcPointer(float* x, float* y);

int inputPcWheel();

void inputPcOwnCursor();

void inputPcModal();
#endif
#if defined(PLATFORM_3DS)
inline bool inputTouchActive() { return true; }
bool inputTouchLast();
#endif
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)
#define MENU_SLIDE 1

bool inputTouchSlide(bool sideways, float* pos, float max, float snap = 0.0f,
                     float x = -1e4f, float y = -1e4f, float w = 2e4f, float h = 2e4f);
int  inputTouchSlideList();
void inputTouchSlideBy(float d);
void inputTouchClip(float x, float y, float w, float h, float up);
void inputTouchClipEnd();
#endif
#if defined(PLATFORM_ANDROID)

void inputTouchIcon(int art, unsigned int btn);
const unsigned int TOUCH_LEAVE = 0x20000000u;
int  inputTouchDrag(float* x, float* y);
void inputTouchRowIcon(int art, int row, float x, float y, float h);
int  inputTouchRowTaken();
extern bool g_touchEdit;
void touchLayoutReset();
void touchLayoutGet(char* out, int n);
void touchLayoutSet(const char* s);
void inputTouchHint(float x, float y, float w, float h, unsigned int btn);
void inputTouchHotbar(float x, float y, float w, float h);
bool inputTouchActive();
inline bool inputTouchLast() { return inputTouchActive(); }
bool inputTouchMayBlock();
bool inputTouchCrosshair();
void inputTouchHold(unsigned int btn);
bool inputTouchPointer();
bool inputTouchAiming();
void inputTouchPick(float* yRot, float* xRot);
#endif

#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)

bool inputTouchFocusShown();
inline bool menuFocusShown(bool focused) { return focused && inputTouchFocusShown(); }
#else
inline bool menuFocusShown(bool focused) { return focused; }
#endif
