
#ifndef MCPSP_GPU_BUTTON_ICONS_H
#define MCPSP_GPU_BUTTON_ICONS_H

#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/platform.h"
#if defined(PLATFORM_WII)
extern int g_wiiPad;
extern bool g_wiiPlaying, g_wiiNunchuk;
extern int g_japaneseLayout;
#endif

extern Texture g_btnIcons;
extern bool    g_btnIconsHave;

enum ButtonIcon {
    BTN_ICON_L, BTN_ICON_R,
    BTN_ICON_UP, BTN_ICON_DOWN, BTN_ICON_LEFT, BTN_ICON_RIGHT,
    BTN_ICON_TRIANGLE, BTN_ICON_CIRCLE, BTN_ICON_SQUARE, BTN_ICON_CROSS,
    BTN_ICON_START, BTN_ICON_SELECT,
    BTN_ICON_L1, BTN_ICON_R1, BTN_ICON_L2, BTN_ICON_R2,
    BTN_ICON_L3, BTN_ICON_R3,

    BTN_ICON_PS_START, BTN_ICON_PS_SELECT,
    BTN_ICON_DPAD,

    BTN_ICON_ANALOG, BTN_ICON_LSTICK, BTN_ICON_RSTICK,

    BTN_ICON_ANALOG_TILT,
    BTN_ICON_COUNT
};

struct ButtonIconRect { float x, y, w, h, pressedDx, pressedDy; };

inline ButtonIconRect buttonIconRect(ButtonIcon i, bool pressed = false) {
#if defined(PLATFORM_WII)

    static_assert(BTN_ICON_COUNT == 25, "tools/mkicons_wii.py lists 25 icons");
    int c = i;
    if (g_wiiPad == 0 && g_wiiPlaying) c = i == BTN_ICON_L1 ? BTN_ICON_LEFT : i == BTN_ICON_R1 ? BTN_ICON_RIGHT : i;
    if (g_wiiPad == 3) {
        if (g_japaneseLayout) c = i == BTN_ICON_CROSS ? BTN_ICON_CIRCLE : i == BTN_ICON_CIRCLE ? BTN_ICON_CROSS : i;
        if (!g_wiiNunchuk) c = i == BTN_ICON_TRIANGLE ? 25 : i == BTN_ICON_SQUARE ? 26 : c;
    }
    return ButtonIconRect{ (float)(c % 16 * 16), (float)((g_wiiPad * 4 + (pressed ? 2 : 0) + c / 16) * 16), 16.0f, 16.0f, 0.0f, 32.0f };
#endif

    static const ButtonIconRect kRects[] = {
        {  0.0f,  80.0f, 29.0f, 13.0f, 0.0f, 16.0f },
        { 32.0f,  80.0f, 29.0f, 13.0f, 0.0f, 16.0f },

        { 32.0f,  64.0f, 15.0f, 15.0f,  0.0f, 0.0f },
        {  0.0f,  64.0f, 15.0f, 15.0f,  0.0f, 0.0f },
        { 16.0f,  64.0f, 15.0f, 15.0f,  0.0f, 0.0f },
        { 48.0f,  64.0f, 15.0f, 15.0f,  0.0f, 0.0f },
        { 16.0f,  32.0f, 15.0f, 15.0f, 0.0f, 16.0f },
        { 16.0f,   0.0f, 15.0f, 15.0f, 0.0f, 16.0f },
        {  0.0f,  32.0f, 15.0f, 15.0f, 0.0f, 16.0f },
        {  0.0f,   0.0f, 15.0f, 15.0f, 0.0f, 16.0f },
        { 32.0f,  33.0f, 31.0f, 13.0f, 0.0f, 16.0f },
        { 32.0f,   1.0f, 31.0f, 13.0f, 0.0f, 16.0f },
        { 64.0f,  96.0f, 29.0f, 13.0f, 0.0f, 16.0f },
        { 96.0f,  96.0f, 29.0f, 13.0f, 0.0f, 16.0f },
        { 64.0f,  64.0f, 29.0f, 15.0f, 0.0f, 16.0f },
        { 96.0f,  64.0f, 29.0f, 15.0f, 0.0f, 16.0f },
        { 98.0f,  33.0f, 13.0f, 15.0f,  0.0f, 0.0f },
        { 114.0f, 33.0f, 13.0f, 15.0f,  0.0f, 0.0f },

        {  2.0f, 116.0f, 12.0f,  8.0f, 32.0f, 0.0f },
        { 18.0f, 116.0f, 12.0f,  8.0f, 32.0f, 0.0f },
        { 96.0f,  48.0f, 15.0f, 15.0f,  0.0f, 0.0f },
        { 82.0f,  50.0f, 13.0f, 13.0f,  0.0f, 0.0f },
        { 82.0f,  34.0f, 13.0f, 13.0f,  0.0f, 0.0f },
        { 66.0f,  34.0f, 13.0f, 13.0f,  0.0f, 0.0f },
        { 66.0f,  48.0f, 13.0f, 15.0f,  0.0f, 0.0f },
    };

    static_assert(sizeof(kRects) / sizeof(kRects[0]) == BTN_ICON_COUNT, "kRects out of step with ButtonIcon");
    ButtonIconRect r = kRects[i];
    if (pressed) { r.x += r.pressedDx; r.y += r.pressedDy; }
    return r;
}

inline void buttonIconDraw(ButtonIcon i, float x, float y, bool pressed = false,
                           float scale = 1.0f, unsigned int color = 0xFFFFFFFF) {
    if (!g_btnIconsHave) return;
    const ButtonIconRect r = buttonIconRect(i, pressed);
    textureBind(&g_btnIcons);
    spriteDraw(&g_btnIcons, x, y, r.w * scale, r.h * scale, r.x, r.y, r.w, r.h, color);
}

#endif
