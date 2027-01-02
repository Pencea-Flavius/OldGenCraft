#include "render/render_manager.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include "client/gui/screens/lce/lce_assets.h"
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_layout.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "gpu/font.h"
#include "platform/dialog.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "world/level/level.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "platform/input.h"

#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif

float lceSnap(float v) { return lceSnapF(v); }

#if defined(MENU_POINTER)
#define PC_WIDGET(...) inputPcWidget(__VA_ARGS__)
#else
#define PC_WIDGET(...) ((void)0)
#endif

namespace {

struct ColVertex {
    unsigned int color;
    float x, y, z;
};

float clampScale(float scale) {

    float s = floorf(scale);
    return s < 1.0f ? 1.0f : s;
}

}

void lceFill(float x, float y, float w, float h, unsigned int color) {
    x = lceSnap(x); y = lceSnap(y);
    w = lceSnap(w); h = lceSnap(h);
    ColVertex* v = (ColVertex*)g_renderer.ListAlloc(2 * sizeof(ColVertex));
    v[0].color = color; v[0].x = x;     v[0].y = y;     v[0].z = 0.0f;
    v[1].color = color; v[1].x = x + w; v[1].y = y + h; v[1].z = 0.0f;
    g_renderer.StateSetTextureEnable(false);
    g_renderer.DrawVerticesScreen(Renderer::PRIMITIVE_TYPE_SPRITES, 2, v, Renderer::VERTEX_TYPE_PC_2D);
    g_renderer.StateSetTextureEnable(true);
}

void lceBlit(float x, float y, float sx, float sy, float sw, float sh,
             unsigned int tint) {
    const Texture* gui = lceGui();
    if (!gui) return;
    textureBind(gui);

    spriteDraw(gui, lceSnap(x), lceSnap(y), sw, sh, sx, sy, sw, sh, tint);
}

#if defined(REMOTE_POINTER)

void lcePointerDraw() {
    extern int g_hideGui;
    float x, y;
    bool playing;
    if (!inputPointerShown(&x, &y, &playing) || (playing && g_hideGui)) return;
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);
    const struct { float x, y, w, h; } p = { LA_POINTER };
    lceBlit(x - p.w / 2.0f, y - p.h / 2.0f, p.x, p.y, p.w, p.h, playing ? 0x90FFFFFFu : 0xFFFFFFFFu);
}
#endif

void lceBlitStretchX(float sx, float sy, float sw, float sh,
                     float x, float y, float w, float cap, unsigned int tint) {
    const Texture* gui = lceGui();
    if (!gui) return;
    if (w < 2.0f * cap) cap = w * 0.5f;
    textureBind(gui);
    spriteDraw(gui, lceSnap(x), lceSnap(y), cap, sh, sx, sy, cap, sh, tint);
    spriteDraw(gui, lceSnap(x + cap), lceSnap(y), w - 2.0f * cap, sh,
               sx + cap, sy, sw - 2.0f * cap, sh, tint);
    spriteDraw(gui, lceSnap(x + w - cap), lceSnap(y), cap, sh,
               sx + sw - cap, sy, cap, sh, tint);
}

void lceBlitStretchXY(float sx, float sy, float sw, float sh,
                      float x, float y, float w, float h,
                      float capX, float capY) {
    const Texture* gui = lceGui();
    if (!gui) return;
    if (w < 2.0f * capX) capX = w * 0.5f;
    if (h < 2.0f * capY) capY = h * 0.5f;
    const float dx[4] = { x, x + capX, x + w - capX, x + w };
    const float dy[4] = { y, y + capY, y + h - capY, y + h };
    const float ux[4] = { sx, sx + capX, sx + sw - capX, sx + sw };
    const float uy[4] = { sy, sy + capY, sy + sh - capY, sy + sh };
    textureBind(gui);
    for (int j = 0; j < 3; j++) {
        for (int i = 0; i < 3; i++) {
            const float dw = dx[i + 1] - dx[i];
            const float dh = dy[j + 1] - dy[j];
            if (dw <= 0.0f || dh <= 0.0f) continue;
            spriteDraw(gui, lceSnap(dx[i]), lceSnap(dy[j]), dw, dh,
                       ux[i], uy[j], ux[i + 1] - ux[i], uy[j + 1] - uy[j],
                       LCE_WHITE);
        }
    }
}

void lceBlitTiledX(float sx, float sy, float sw, float sh,
                   float x, float y, float w, float cap, unsigned int tint) {
    const Texture* gui = lceGui();
    if (!gui) return;
    textureBind(gui);
    x = lceSnap(x); y = lceSnap(y);
    spriteDraw(gui, x, y, cap, sh, sx, sy, cap, sh, tint);

    const float run = sw - 2.0f * cap;
    for (float at = cap; at < w - cap; at += run) {
        const float n = (w - cap - at) < run ? (w - cap - at) : run;
        spriteDraw(gui, x + at, y, n, sh, sx + cap, sy, n, sh, tint);
    }
    spriteDraw(gui, x + w - cap, y, cap, sh, sx + sw - cap, sy, cap, sh, tint);
}

void lceLogo(void) {
    MenuState* m = g_lce.menu;
    if (!m || !m->haveLogo) return;
#if MAX_LOCAL_PLAYERS > 1
    if (g_level.localCount() > 1) return;
#endif
#if defined(PLATFORM_3DS)
    const CtrTop top(ctrMenuOn() ? 70.0f : 0.0f);
#endif
    textureBind(&m->logo);
    float x, y, w, h;
    lceLogoRect(&x, &y, &w, &h);
    spriteDraw(&m->logo, x, y, w, h, 0.0f, 0.0f, (float)m->logo.realW, (float)m->logo.realH, LCE_WHITE);
}

void lceLogoRect(float* x, float* y, float* w, float* h) {
#if defined(PLATFORM_3DS)
    *x = 80.0f; *y = 22.0f; *w = 320.0f; *h = 60.0f;
    return;
#endif
    int spareX, spareY;
    g_renderer.UiSpare(&spareX, &spareY);
    *x = LCE_TITLE_X; *y = LCE_TITLE_Y; *w = LCE_TITLE_W; *h = LCE_TITLE_H;
    if (MENU_BIG_NOW) { *x = 144.0f; *y = 34.0f; *w = 192.0f; *h = 35.5f; return; }

    if (spareY < LCE_LOGO_TV_SPARE) { *y -= (float)(spareY / 2); return; }

    *w = 384.0f; *h = 71.0f;
    *x = 240.0f - *w * 0.5f;
    *y = 45.0f - spareY;
}

void lceSplashSpot(float* cx, float* cy, float* box) {
#if defined(PLATFORM_3DS)
    *cx = 350.0f; *cy = 80.0f; *box = LCE_SPLASH_BOX;
    return;
#endif
    int spareX, spareY;
    g_renderer.UiSpare(&spareX, &spareY);
    *cx = LCE_SPLASH_X; *cy = LCE_SPLASH_Y; *box = LCE_SPLASH_BOX;
    if (MENU_BIG_NOW) { *cx = 318.0f; *cy = 62.0f; *box = LCE_SPLASH_BOX * 0.75f; return; }
    if (spareY < LCE_LOGO_TV_SPARE) { *cy -= (float)(spareY / 2); return; }

    *cx = 240.0f + (476.0f - 320.0f);
    *cy = 100.0f - spareY;
    *box = LCE_SPLASH_BOX * 1.5f;
}

void lceNinePatch(float sx, float sy, float cell,
                  float x, float y, float w, float h, unsigned int tint) {
    const Texture* gui = lceGui();
    if (!gui) return;

    float dx[4], dy[4], c;
    lceNineSpans(cell, x, y, w, h, dx, dy, &c);
    if (c <= 0.0f) return;

    const float ux[4] = { sx, sx + cell, sx + 2.0f * cell, sx + 3.0f * cell };
    const float uy[4] = { sy, sy + cell, sy + 2.0f * cell, sy + 3.0f * cell };

    textureBind(gui);
    for (int j = 0; j < 3; j++) {
        for (int i = 0; i < 3; i++) {
            const float dw = dx[i + 1] - dx[i];
            const float dh = dy[j + 1] - dy[j];
            if (dw <= 0.0f || dh <= 0.0f) continue;
            spriteDraw(gui, dx[i], dy[j], dw, dh,
                       ux[i], uy[j], cell, cell, tint);
        }
    }
}

void lceText(float x, float y, const char* s, unsigned int color, float scale) {
    const Font* f = lceFont();
    if (!f || !s) return;
    fontDrawTextShadow(f, lceSnap(x), lceSnap(y), s, color, clampScale(scale));
}

int lceTextWidth(const char* s, float scale) {
    const Font* f = lceFont();
    if (!f || !s) return 0;
    return (int)(fontTextWidth(f, s) * clampScale(scale));
}

void lceTextCentered(float cx, float y, const char* s, unsigned int color, float scale) {

    int w = lceTextWidth(s, scale);
    if (w > 0) w -= (int)clampScale(scale);
    lceText(cx - w * 0.5f, y, s, color, scale);
}

void lceTextFlat(float x, float y, const char* s, unsigned int color, float scale) {
    const Font* f = lceFont();
    if (!f || !s) return;
    fontDrawText(f, lceSnap(x), lceSnap(y), s, color, clampScale(scale));
}

void lceTextFlatCentered(float cx, float y, const char* s, unsigned int color, float scale) {
    int w = lceTextWidth(s, scale);
    if (w > 0) w -= (int)clampScale(scale);
    lceTextFlat(cx - w * 0.5f, y, s, color, scale);
}

void lceTextRight(float rx, float y, const char* s, unsigned int color, float scale) {
    lceTextFlat(rx - lceTextWidth(s, scale), y, s, color, scale);
}

void lceSplash(float cx, float cy, const char* text, float timeSec, float box) {
    const Font* f = lceFont();
    if (!f || !text) return;
#if defined(PLATFORM_3DS)
    const CtrTop top(70.0f);
#endif

    const float phase = fmodf(timeSec, 1.0f) * 6.2831853f;
    const float pulse = 1.8f - fabsf(sinf(phase)) * 0.1f;
    const float wRaw = (float)fontTextWidth(f, text);

    const float peak = lceSplashScaleMax(wRaw, box);
    const float sss = peak * (pulse / 1.8f);

    fontDrawTransformed(f, lceSnap(cx), lceSnap(cy), text,
                        LCE_SPLASH_COL, -17.0f, sss, true);
}

void lceTextClipped(float x, float y, const char* s, unsigned int color,
                    float scale, float maxW, bool shadow) {
    if (!s) return;
    void (*draw)(float, float, const char*, unsigned int, float) =
        shadow ? lceText : lceTextFlat;
    if (lceTextWidth(s, scale) <= (int)maxW) {
        draw(x, y, s, color, scale);
        return;
    }
    char buf[80];
    int len = (int)strlen(s);
    if (len > 72) len = 72;
    while (len > 0) {
        snprintf(buf, sizeof(buf), "%.*s...", len, s);
        if (lceTextWidth(buf, scale) <= (int)maxW) {
            draw(x, y, buf, color, scale);
            return;
        }
        len--;
    }
    draw(x, y, "...", color, scale);
}

namespace {

int measureRun(const char* s, int n) {
    char buf[128];
    if (n > (int)sizeof(buf) - 1) n = (int)sizeof(buf) - 1;
    memcpy(buf, s, n);
    buf[n] = '\0';
    return lceTextWidth(buf, LCE_TEXT_1);
}

}

namespace {

bool nextWrappedLine(const char** p, float maxW, char* buf, int cap, bool* blank) {
    const char* s = *p;
    if (!s || !*s) return false;
    if (*s == '\n') { *p = s + 1; buf[0] = '\0'; *blank = true; return true; }

    int para = 0;
    while (s[para] && s[para] != '\n') para++;

    int n = lceWrapLine(s, (int)maxW, measureRun);
    if (n <= 0 || n > para) n = para;
    int len = n < cap - 1 ? n : cap - 1;
    memcpy(buf, s, len);
    buf[len] = '\0';
    *blank = false;

    s += n;
    while (*s == ' ') s++;
    if (*s == '\n') s++;
    *p = s;
    return true;
}

}

int lceWrapCount(const char* s, float maxW) {
    int lines = 0;
    char buf[128];
    bool blank;
    for (const char* p = s; nextWrappedLine(&p, maxW, buf, sizeof(buf), &blank); )
        lines++;
    return lines;
}

int lceWrapLines(const char* s, float maxW, LceTextLine* out, int maxLines) {
    int n = 0;
    char buf[128];
    bool blank;
    for (const char* p = s; n < maxLines; ) {
        const char* was = p;
        if (!nextWrappedLine(&p, maxW, buf, sizeof(buf), &blank)) break;
        out[n].p = was;
        out[n].n = (short)strlen(buf);
        n++;
    }
    return n;
}

float lceDrawLine(float x, float y, const LceTextLine& line, unsigned int color,
                  bool shadow) {
    if (line.n <= 0) return 0.0f;
    char buf[128];
    int len = line.n < (int)sizeof(buf) - 1 ? line.n : (int)sizeof(buf) - 1;
    memcpy(buf, line.p, len);
    buf[len] = '\0';
    if (shadow) lceText(x, y, buf, color, LCE_TEXT_1);
    else        lceTextFlat(x, y, buf, color, LCE_TEXT_1);
    return (float)lceTextWidth(buf, LCE_TEXT_1);
}

void lceTextWrapped(float x, float y, float maxW, float lineH, const char* s,
                    unsigned int color, bool centred, bool shadow) {
    void (*draw)(float, float, const char*, unsigned int, float) =
        shadow ? lceText : lceTextFlat;
    void (*drawMid)(float, float, const char*, unsigned int, float) =
        shadow ? lceTextCentered : lceTextFlatCentered;
    char buf[128];
    bool blank;
    for (const char* p = s; nextWrappedLine(&p, maxW, buf, sizeof(buf), &blank); ) {
        if (!blank) {
            if (centred) drawMid(x + maxW * 0.5f, y, buf, color, LCE_TEXT_1);
            else         draw(x, y, buf, color, LCE_TEXT_1);
        }
        y += lineH;
    }
}

static float textY(float y, float boxH, float scale) {
    return lceSnap(y + (boxH - LCE_TEXT_H * clampScale(scale)) * 0.5f);
}

void lceButton(float x, float y, const char* label, bool focused, bool enabled) {
    if (enabled) PC_WIDGET(x, y, LCE_BTN_W, LCE_BTN_H, focused, PC_WIDGET_BUTTON);
    focused = menuFocusShown(focused);

    if (!enabled)     lceBlitTiledX(LA_BTN_NORM, x, y, LCE_BTN_W, 4.0f, 0xFF787878u);
    else if (focused) lceBlitTiledX(LA_BTN_OVER, x, y, LCE_BTN_W, 4.0f, LCE_WHITE);
    else              lceBlitTiledX(LA_BTN_NORM, x, y, LCE_BTN_W, 4.0f, LCE_WHITE);

    unsigned int col = !enabled ? LCE_DISABLED : focused ? LCE_ACCENT : LCE_TEXT_COL;
    lceTextFlatCentered(x + LCE_BTN_W * 0.5f, textY(y, LCE_BTN_H, LCE_TEXT_1),
                        label, col, LCE_TEXT_1);
}

void lceRow(float x, float y, const char* label, bool focused, bool enabled,
            bool icon) {
    if (enabled) PC_WIDGET(x, y, LCE_ROW_W, LCE_ROW_H, focused, PC_WIDGET_BUTTON);
    focused = menuFocusShown(focused);
    if (focused && enabled) lceBlitTiledX(LA_ROW_OVER, x, y, LCE_ROW_W, 4.0f, LCE_WHITE);
    else                    lceBlitTiledX(LA_ROW_NORM, x, y, LCE_ROW_W, 4.0f, LCE_WHITE);

    (void)icon;
    const float tx = x + LCE_ROW_ICON_X0 + LCE_WORLD_ICON + LCE_ROW_ICON_GAP;

    unsigned int col = !enabled ? LCE_DISABLED : focused ? LCE_ACCENT : LCE_TEXT_COL;

    lceTextClipped(tx, textY(y, LCE_ROW_H, LCE_TEXT_1), label, col,
                   LCE_TEXT_1, x + LCE_ROW_W - 8.0f - tx, true);
}

void lcePanel(float x, float y, float w, float h) {
    lceNinePatch(LA_PANEL_X, LA_PANEL_Y, LA_PANEL_CELL, x, y, w, h, LCE_WHITE);
}

void lcePanelRecess(float x, float y, float w, float h, unsigned int tint) {
    lceNinePatch(LA_PANEL_RECESS_X, LA_PANEL_RECESS_Y, LA_PANEL_RECESS_CELL,
                 x, y, w, h, tint);
}

void lceTextPanel(float x, float y, float w, float h) {
    lceNinePatch(LA_TIP_X, LA_TIP_Y, LA_TIP_CELL, x, y, w, h, LCE_WHITE);
}
void lceEditBox(float x, float y, float w, float boxH, const char* label,
                const char* value, const char* placeholder, bool focused) {
    PC_WIDGET(x, y + LCE_LINE_H, w, boxH, focused, PC_WIDGET_BUTTON);
    focused = menuFocusShown(focused) || (focused && menuOskUp());

    lceTextFlat(x, textY(y, LCE_LINE_H, LCE_TEXT_1), label, LCE_PANEL_DIM,
                LCE_TEXT_1);

    const float by = y + LCE_LINE_H;
    lceFill(x, by, w, boxH, LCE_FIELD_BORDER);
    lceFill(x + 1.0f, by + 1.0f, w - 2.0f, boxH - 2.0f, LCE_FIELD_BG);

    if (focused) {
        lceFill(x - 1.0f, by - 1.0f, w + 2.0f, 1.0f, LCE_ACCENT);
        lceFill(x - 1.0f, by + boxH, w + 2.0f, 1.0f, LCE_ACCENT);
        lceFill(x - 1.0f, by, 1.0f, boxH, LCE_ACCENT);
        lceFill(x + w, by, 1.0f, boxH, LCE_ACCENT);
    }

#if defined(PLATFORM_PC)
    if (focused && value && menuOskUp() && g_uiFont) {
        std::string before(value);
        if (keyboardCaret() < (int)before.size()) before.resize(keyboardCaret());
        const char* from = before.c_str();
        while (fontTextWidth(g_uiFont, from) > w - 14.0f) from++;
        const float cx = x + 6.0f + fontTextWidth(g_uiFont, from), ty = textY(by, boxH, LCE_TEXT_1);
        lceTextClipped(x + 6.0f, ty, value + (from - before.c_str()), LCE_TEXT_COL, LCE_TEXT_1, w - 12.0f);
        if (keyboardCaretShown()) lceFill(cx, ty - 1.0f, 1.0f, 10.0f, LCE_TEXT_COL);
        return;
    }
#endif
    const bool empty = (!value || !value[0]);
    lceTextClipped(x + 6.0f, textY(by, boxH, LCE_TEXT_1),
                   empty ? placeholder : value,
                   empty ? LCE_DISABLED : LCE_TEXT_COL, LCE_TEXT_1, w - 12.0f);
}

void lceLabelRow(float x, float y, float w, const char* label, const char* value,
                 bool focused) {
    PC_WIDGET(x, y, w, LCE_LABEL_H, focused, PC_WIDGET_BUTTON);
    focused = menuFocusShown(focused);
    if (focused) lceFill(x, y, w, LCE_LABEL_H, 0x40FFFFFFu);
    const float ty = textY(y, LCE_LABEL_H, LCE_TEXT_1);

    unsigned int col = focused ? LCE_ACCENT : LCE_PANEL_TEXT;

    const float valW = value ? (float)lceTextWidth(value, LCE_TEXT_1) : 0.0f;
    lceTextClipped(x + 4.0f, ty, label, col, LCE_TEXT_1, w - valW - 12.0f);
    if (value) lceTextRight(x + w - 4.0f, ty, value,
                            focused ? LCE_ACCENT : LCE_PANEL_DIM, LCE_TEXT_1);
}

void lceSliderButton(float x, float y, float w, const char* label,
                     float value, bool focused, bool enabled) {

    lceSlider(x, y, w, value, focused && enabled);
    focused = menuFocusShown(focused);
    unsigned int col = !enabled ? LCE_DISABLED : focused ? LCE_ACCENT : LCE_TEXT_COL;
    lceTextFlatCentered(x + w * 0.5f,
                        textY(y, LA_SLIDER_TRACK_H, LCE_TEXT_1),
                        label, col, LCE_TEXT_1);
}

void lceSlider(float x, float y, float w, float value, bool focused) {
    if (value < 0.0f) value = 0.0f;
    if (value > 1.0f) value = 1.0f;
    PC_WIDGET(x, y, w, LA_SLIDER_TRACK_H, focused, PC_WIDGET_SLIDER, value);
    focused = menuFocusShown(focused);

    lceBlitTiledX(LA_SLIDER_TRACK, x, y, w, 6.0f, LCE_WHITE);

    if (focused)
        lceFill(x + 1.0f, y + 1.0f, w - 2.0f, LA_SLIDER_TRACK_H - 2.0f,
                LCE_TRACK_FOCUS);
    const float knobX = x + value * (w - LA_SLIDER_KNOB_W);
    lceBlit(knobX, y, LA_SLIDER_KNOB);

    const float h = LA_SLIDER_TRACK_H;
    if (focused) {
        lceFill(x - 1.0f, y - 1.0f, w + 2.0f, 1.0f, LCE_ACCENT);
        lceFill(x - 1.0f, y + h, w + 2.0f, 1.0f, LCE_ACCENT);
        lceFill(x - 1.0f, y, 1.0f, h, LCE_ACCENT);
        lceFill(x + w, y, 1.0f, h, LCE_ACCENT);
    }
}

void lceTickbox(float x, float y, bool on, bool focused, bool enabled) {
    const unsigned int tint = enabled ? LCE_WHITE : 0xFF787878u;
    if (!enabled) focused = false;
    if (enabled) PC_WIDGET(x, y, LA_TICKBOX_W, LA_TICKBOX_H, focused, PC_WIDGET_CHECK);
    focused = menuFocusShown(focused);

    if (focused) lceBlit(x, y, LA_TICKBOX_OVER, tint);
    else         lceBlit(x, y, LA_TICKBOX, tint);
    if (!on) return;

    const Texture* gui = lceGui();
    if (!gui) return;
    const float tw = LA_TICK_W * LCE_TICK_SCALE;
    const float th = LA_TICK_H * LCE_TICK_SCALE;
    textureBind(gui);
    spriteDraw(gui, lceSnap(x + (LA_TICKBOX_W - tw) * 0.5f),
               lceSnap(y + (LA_TICKBOX_H - th) * 0.5f + LCE_TICK_DY),
               tw, th, LA_TICK_X, LA_TICK_Y, LA_TICK_W, LA_TICK_H, tint);
}

void lceCheckRow(float x, float y, const char* label, bool on, bool focused, bool enabled) {

    const float by = lceSnap(y + (LCE_CHECK_H - LA_TICKBOX_H) * 0.5f);
    if (enabled) PC_WIDGET(x, y, LA_TICKBOX_W + LCE_CHECK_GAP + lceTextWidth(label, LCE_TEXT_1), LCE_CHECK_H,
                           focused, PC_WIDGET_CHECK);
    lceTickbox(x, by, on, focused, enabled);
    focused = menuFocusShown(focused);
    lceTextFlat(x + LA_TICKBOX_W + LCE_CHECK_GAP,
                textY(y, LCE_CHECK_H, LCE_TEXT_1), label,
                !enabled ? LCE_DISABLED : focused ? LCE_ACCENT : LCE_PANEL_TEXT, LCE_TEXT_1);
}

void lceListCursor(unsigned int pressed, int count, int rows, int* sel,
                   int* scroll, LceScrollFlash* flash, float timeSec) {
    if (count <= 0 || rows <= 0) return;
    if (pressed & BTN_UP)   *sel = (*sel + count - 1) % count;
    if (pressed & BTN_DOWN) *sel = (*sel + 1) % count;
#if defined(MENU_SLIDE)
    if (inputTouchLast()) return;
#endif
    const int was = *scroll;
    if (*sel < *scroll) *scroll = *sel;
    if (*sel >= *scroll + rows) *scroll = *sel - rows + 1;
    if (*scroll != was && flash) lceScrollFlashBump(*flash, *scroll > was, timeSec);
}

#if defined(MENU_SLIDE)
bool lceTouchList(float x, float y, float w, float step, int rows, int count,
                  int* scroll, int* sel, bool live, float boxX, float boxW) {
    static struct { int* owner; int last; float pos; } lists[2];
    static int used = 0;
    if (lists[used].owner != scroll) used ^= 1;
    int*& owner = lists[used].owner;
    int& last = lists[used].last;
    float& pos = lists[used].pos;
    if (owner != scroll || *scroll != last) pos = *scroll * step;
    owner = scroll;
    last = *scroll;
    if (!inputTouchActive()) return false;
    if (!inputTouchLast()) pos = *scroll * step;
    if (live) inputTouchSlide(false, &pos, count > rows ? (count - rows) * step : 0.0f, 0.0f, boxX, -1e4f, boxW, 2e4f);
    *scroll = last = (int)floorf(pos / step + 0.001f);
    const float up = pos - *scroll * step;
    if (sel && live && inputTouchLast()) {
        const int end = *scroll + rows - (up < 1.0f ? 1 : 0);
        if (*sel > end) *sel = end;
        if (*sel < *scroll) *sel = *scroll;
    }
    inputTouchClip(x, y, w, rows * step, up);
    return true;
}
#endif

void lceScrollFlashInit(LceScrollFlash& f) { f.upAt = f.downAt = -1.0f; }

void lceScrollFlashBump(LceScrollFlash& f, bool down, float timeSec) {
    (down ? f.downAt : f.upAt) = timeSec;
}

namespace {

unsigned int flashTint(float at, float timeSec) {
    if (at < 0.0f) return LCE_WHITE;
    const float f = (timeSec - at) / LCE_ARROW_FLASH;
    float a = f < 0.5f ? 1.0f - f * 2.0f : (f - 0.5f) * 2.0f;
    if (a > 1.0f) a = 1.0f;
    if (a < 0.0f) a = 0.0f;
    return (LCE_WHITE & 0x00FFFFFFu) | ((unsigned int)(a * 255.0f + 0.5f) << 24);
}

}

void lceScrollArrows(float rx, float y, bool up, bool down,
                     const LceScrollFlash* flash, float timeSec) {

    const float dx = rx - LA_SCROLL_DOWN_W;
    const unsigned int dTint = flash ? flashTint(flash->downAt, timeSec) : LCE_WHITE;
    const unsigned int uTint = flash ? flashTint(flash->upAt,   timeSec) : LCE_WHITE;
    if (down) lceBlit(dx, y, LA_SCROLL_DOWN, dTint);
    if (up)   lceBlit(dx - LCE_ARROW_GAP - LA_SCROLL_UP_W, y, LA_SCROLL_UP, uTint);
}

void lceSpinner(float cx, float cy, float timeSec) {

    static const signed char kRing[LCE_SPIN_STEPS][2] = {
        { 0, 0 }, { 1, 0 }, { 2, 0 }, { 2, 1 },
        { 2, 2 }, { 1, 2 }, { 0, 2 }, { 0, 1 },
    };
    const float span = 2.0f * LCE_SPIN_PITCH + LCE_SPIN_SQ;
    const float x0 = lceSnap(cx - span * 0.5f);
    const float y0 = lceSnap(cy - span * 0.5f);

    const float phase = timeSec - LCE_SPIN_LAP * floorf(timeSec / LCE_SPIN_LAP);
    const float gap = LCE_SPIN_LAP / LCE_SPIN_STEPS;

    for (int i = 0; i < LCE_SPIN_STEPS; i++) {
        float t = phase - (float)i * gap;
        if (t < 0.0f) t += LCE_SPIN_LAP;
        if (t >= LCE_SPIN_HOLD) continue;

        const unsigned int ch = (unsigned int)(LCE_SPIN_HEAD
            - (t / LCE_SPIN_HOLD) * (float)(LCE_SPIN_HEAD - LCE_SPIN_TAIL));
        lceFill(x0 + kRing[i][0] * LCE_SPIN_PITCH,
                y0 + kRing[i][1] * LCE_SPIN_PITCH,
                LCE_SPIN_SQ, LCE_SPIN_SQ,
                0xFF000000u | (ch << 16) | (ch << 8) | ch);
    }
}

void lceTooltips(const char* a, const char* b, const char* sq, const char* tri,
                 const char* l, const char* r, const char* start,
                 const char* select, const char* dpad, unsigned int held) {
    (void)held;
    MenuState* m = g_lce.menu;
    if (!m) return;
    ButtonHint h[LCE_TIP_SLOTS];
    int n = 0;
    if (a)      h[n++] = menuFaceHint(true, a);
    if (b)      h[n++] = menuFaceHint(false, b);
    if (sq)     h[n++] = (ButtonHint){ BTN_ICON_SQUARE,   BTN_SQUARE,   sq };
    if (tri)    h[n++] = (ButtonHint){ BTN_ICON_TRIANGLE, BTN_TRIANGLE, tri };
    if (l)      h[n++] = (ButtonHint){ BTN_ICON_L,        BTN_LTRIGGER, l };
    if (r)      h[n++] = (ButtonHint){ BTN_ICON_R,        BTN_RTRIGGER, r };
    if (start)  h[n++] = (ButtonHint){ BTN_ICON_START,    BTN_START,    start };
    if (select) h[n++] = (ButtonHint){ BTN_ICON_SELECT,   BTN_SELECT,   select };
    if (dpad)   h[n++] = (ButtonHint){ BTN_ICON_DPAD,     0,                 dpad };
    buttonHintsDraw(*m, h, n);
}

void lceRenameBox(const char* name, int world, int sel) {
#if defined(PLATFORM_3DS)

    const CtrTop top;
    const float w = 300.0f, x = 90.0f, y = 155.0f, pic = 48.0f;
    lcePanel(x, y, w, 72.0f);
    lceWorldIcon(x + 12.0f, y + 12.0f, pic, world);
    lceTextFlat(x + pic + 24.0f, y + 14.0f, "Rename Your World", LCE_PANEL_TEXT, LCE_TEXT_1);
    lceTextFlat(x + pic + 24.0f, y + 28.0f, "Enter the new name for your world", LCE_PANEL_TEXT, LCE_TEXT_1);
    const float nx = x + pic + 24.0f, nw = w - pic - 36.0f;
    lceFill(nx, y + 41.0f, nw, 19.0f, 0xFF000000u);
    lceFill(nx + 1.0f, y + 42.0f, nw - 2.0f, 17.0f, 0xFF606060u);
    lceTextClipped(nx + 6.0f, y + 47.0f, name, 0xFFFFFFFFu, LCE_TEXT_1, nw - 12.0f);
    (void)sel;
#else
    (void)world;
    lceFill(0.0f, 0.0f, LCE_SCREEN_W, LCE_SCREEN_H, LCE_SHADE);
#if defined(MENU_POINTER)
    inputPcModal();
#endif
    const float h = 2.0f * LCE_MSG_PAD + 2.0f * LCE_LINE_H + 38.0f + 2.0f * LCE_BTN_STEP, y = (LCE_SCREEN_H - h) * 0.5f;
    lcePanel(LCE_MSG_X, y, LCE_MSG_W, h);
    float ty = y + LCE_MSG_PAD;
    lceTextFlat(LCE_MSG_X + LCE_MSG_PAD, ty, "Rename Your World", LCE_PANEL_TEXT, LCE_TEXT_1);
    ty += LCE_LINE_H + 4.0f;
    lceEditBox(LCE_BTN_X, ty, LCE_BTN_W, 20.0f, "Enter the new name for your world", name, "", sel == 0);
    ty += LCE_LINE_H + 30.0f;
    lceButton(LCE_BTN_X, ty, "OK", sel == 1, true);
    lceButton(LCE_BTN_X, ty + LCE_BTN_STEP, "Cancel", sel == 2, true);
#endif
}

void lceMessageBox(const char* title, const char* text, const char* const* buttons,
                       int n, int sel) {
    lceFill(0.0f, 0.0f, LCE_SCREEN_W, LCE_SCREEN_H, LCE_SHADE);
#if defined(MENU_POINTER)
    inputPcModal();
#endif
    const float textW = LCE_MSG_W - 2.0f * LCE_MSG_PAD;
    const float textH = lceWrapCount(text, textW) * LCE_LINE_H;
    const float h = LCE_MSG_PAD + LCE_LINE_H + 6.0f + textH + 6.0f
                  + n * LCE_BTN_STEP + LCE_MSG_PAD;
    const float y = (LCE_SCREEN_H - h) * 0.5f;
    lcePanel(LCE_MSG_X, y, LCE_MSG_W, h);
    lceTextFlat(LCE_MSG_X + LCE_MSG_PAD, y + LCE_MSG_PAD, title, LCE_PANEL_TEXT, LCE_TEXT_1);
    const float ty = y + LCE_MSG_PAD + LCE_LINE_H + 6.0f;
    lceTextWrapped(LCE_MSG_X + LCE_MSG_PAD, ty, textW, LCE_LINE_H, text,
                   LCE_PANEL_TEXT, false, false);
    for (int i = 0; i < n; i++)
        lceButton(LCE_BTN_X, ty + textH + 6.0f + i * LCE_BTN_STEP, buttons[i], sel == i, true);
}
