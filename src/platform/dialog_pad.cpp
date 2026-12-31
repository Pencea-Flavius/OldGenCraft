
#include "platform/dialog.h"
#if defined(PLATFORM_PC)
#define keyboardOpen       padKeyboardOpen
#define keyboardStatus     padKeyboardStatus
#define keyboardStep       padKeyboardStep
#define keyboardTop        padKeyboardTop
#define keyboardCaret      padKeyboardCaret
#define keyboardCaretShown padKeyboardCaretShown
#define keyboardLive       padKeyboardText
#endif
#include "platform/audio/sound.h"
#include "platform/input.h"
#include "platform/sys.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/menu.h"
#include "client/gui/hud.h"
#include "gpu/button_icons.h"
#include "gpu/font.h"
#include "render/render_manager.h"
#include <cstdio>
#include <cstring>

extern int g_japaneseLayout;
extern unsigned int g_heldButtons;

ButtonHint keyboardCancelHint();

namespace {
enum { K_SHIFT = 1, K_DELETE, K_SPACE, K_ENTER, K_TAB, K_LEFT, K_RIGHT, K_DONE };
struct Key { short x, y, w; unsigned short c; };

const float KEY_H = 19;
const int   PITCH = 28, ROW = 20, WIDTH = 10 * PITCH - 1;

unsigned short s_title[128], s_old[KEYBOARD_MAX + 1], s_text[KEYBOARD_MAX + 1];
int  s_len, s_cur, s_max, s_status = KEYBOARD_CLOSED;
Key  s_keys[56];
int  s_nKeys, s_at;
bool s_symbols, s_shift, s_inPlace, s_gaveUp;
int  s_top;
int  s_left = 100;
unsigned int s_last, s_nextUs, s_blinkUs;

unsigned int shortcut(int c, ButtonIcon* icon) {
    struct S { unsigned int btn; ButtonIcon icon; };
    S s = { 0, BTN_ICON_COUNT };
#if defined(PLATFORM_WII)
    const bool cube = g_wiiPad == 0, remote = g_wiiPad >= 2;
#endif
    switch (c) {
#if defined(PLATFORM_WII)

        case K_DELETE: if (remote) { const ButtonHint b = menuFaceHint(false, ""); s = (S){ b.btn, b.icon }; }
                       else s = (S){ BTN_SQUARE, BTN_ICON_SQUARE };
                       break;
        case K_SPACE:  s = remote ? (S){ BTN_SQUARE, BTN_ICON_SQUARE } : (S){ BTN_TRIANGLE, BTN_ICON_TRIANGLE }; break;

        case K_LEFT:   if (!cube) s = (S){ BTN_L1, BTN_ICON_L1 }; break;
        case K_RIGHT:  if (!cube) s = (S){ BTN_R1, BTN_ICON_R1 }; break;
        case K_SHIFT:  if (!remote) s = (S){ cube ? BTN_R1 : BTN_SELECT, BTN_ICON_SELECT }; break;
        case K_TAB:    if (!remote) s = (S){ BTN_LTRIGGER | BTN_RTRIGGER, BTN_ICON_L2 }; break;
        case K_DONE:   s = (S){ BTN_START, BTN_ICON_START }; break;
#else
        case K_DELETE: s = (S){ BTN_SQUARE, BTN_ICON_SQUARE }; break;
        case K_SPACE:  s = (S){ BTN_TRIANGLE, BTN_ICON_TRIANGLE }; break;
        case K_LEFT:   s = (S){ BTN_L1, BTN_ICON_L1 }; break;
        case K_RIGHT:  s = (S){ BTN_R1, BTN_ICON_R1 }; break;
        case K_SHIFT:  s = (S){ BTN_L3 | BTN_SELECT, BTN_ICON_L3 }; break;
        case K_TAB:    s = (S){ BTN_LTRIGGER | BTN_RTRIGGER, BTN_ICON_L2 }; break;
        case K_DONE:   s = (S){ BTN_START, BTN_ICON_PS_START }; break;
#endif
    }
    if (icon) *icon = s.icon;
    return s.btn;
}

void addKey(int row, int x, int w, int c) {
    s_keys[s_nKeys++] = (Key){ (short)(s_left + x), (short)(s_top + row * ROW), (short)w, (unsigned short)c };
}
void addRow(int row, int x, const char* c) {
    for (int i = 0; c[i]; i++) addKey(row, x + i * PITCH, PITCH - 1, (unsigned char)c[i]);
}

void layout() {
    s_nKeys = 0;
    const char* top = s_symbols ? "!\"#$%&()*+" : "1234567890";
    for (int i = 0; i < 10; i++) addKey(0, 53 + i * 35 / 2, i < 9 ? 17 : 16, top[i]);
    if (s_symbols) {

        static const unsigned short kMore[2][7] = { { 0xA3, 0x192, 0xBF, 0xA1, 0xBD, 0xAB, 0xBB },
                                                    { 0xD7, 0xAE, 0xAC, 0xBC, 0xAA, 0xBA, '-' } };
        addRow(1, 0, "/:;<=>@[\\]");
        addRow(2, PITCH / 2, "^_`{|}~-'");
        for (int i = 0; i < 7; i++) addKey(3, 42 + i * PITCH, PITCH - 1, kMore[s_shift][i]);
    } else {
        addRow(1, 0, s_shift ? "QWERTYUIOP" : "qwertyuiop");
        addRow(2, PITCH / 2, s_shift ? "ASDFGHJKL" : "asdfghjkl");
        addRow(3, 42, s_shift ? "ZXCVBNM" : "zxcvbnm");
    }
    const int done = WIDTH - 41, end = s_max > 64 ? done - 24 : done;
    addKey(0, 0, 51, K_LEFT);
    addKey(0, WIDTH - 51, 51, K_RIGHT);
    addKey(3, 0, 41, K_SHIFT);
    addKey(3, done, 41, K_DELETE);
    addKey(4, 0, 55, K_TAB);
    addKey(4, 56, 19, ',');
    addKey(4, 76, end - 117, K_SPACE);
    addKey(4, end - 40, 19, '.');
    addKey(4, end - 20, 19, '?');
    if (s_max > 64) addKey(4, end, 23, K_ENTER);
    addKey(4, done, 41, K_DONE);
}

void moveTo(int dx, int dy) {
    const Key& k = s_keys[s_at];
    const int cx = k.x + k.w / 2, wrap = dy ? 5 * ROW : 1000;
    int best = s_at, bestD = 1 << 30;
    for (int i = 0; i < s_nKeys; i++) {
        const Key& o = s_keys[i];
        if (i == s_at || (dx && o.y != k.y)) continue;
        const int ox = o.x + o.w / 2;
        int along = dx ? (ox - cx) * dx : (o.y - k.y) * dy;
        if (along == 0) continue;
        if (along < 0) along += wrap;
        const int d = dx ? along : along * 1000 + (ox > cx ? ox - cx : cx - ox);
        if (d < bestD) { bestD = d; best = i; }
    }
    s_at = best;
}

void erase() {
    if (s_cur <= 0) return;
    memmove(s_text + s_cur - 1, s_text + s_cur, (s_len - s_cur + 1) * sizeof s_text[0]);
    s_cur--;
    s_len--;
}
void put(unsigned short c) {
    if (s_len >= s_max) return;
    memmove(s_text + s_cur + 1, s_text + s_cur, (s_len - s_cur + 1) * sizeof s_text[0]);
    s_text[s_cur++] = c;
    s_len++;
    if (keyboardFits && !keyboardFits(s_text)) erase();
}
void press(int c) {
    switch (c) {
        case K_SHIFT:  s_shift = !s_shift; layout(); break;
        case K_TAB:    s_symbols = !s_symbols; s_shift = false; layout(); break;
        case K_DELETE: erase(); break;
        case K_LEFT:   if (s_cur > 0) s_cur--; break;
        case K_RIGHT:  if (s_cur < s_len) s_cur++; break;
        case K_DONE:   s_status = KEYBOARD_CLOSED; break;
        case K_SPACE:  put(' '); break;
        case K_ENTER:  put('\n'); break;
        default:       put((unsigned short)c); break;
    }
    uiSound(UI_SFX_PRESS);
}

void input() {
    const unsigned int DIRS = BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | shortcut(K_DELETE, 0) | shortcut(K_SPACE, 0) |
                              shortcut(K_LEFT, 0) | shortcut(K_RIGHT, 0), now = sysTimeUs();
    unsigned int pressed = g_heldButtons & ~s_last;
    if (pressed & DIRS) s_nextUs = now + 350000;
    else if ((g_heldButtons & DIRS) && (int)(now - s_nextUs) >= 0) { pressed |= g_heldButtons & DIRS; s_nextUs = now + 80000; }
    s_last = g_heldButtons;
    if (pressed) s_blinkUs = now;
    const int was = s_at;
    if (pressed & BTN_LEFT)  moveTo(-1, 0);
    if (pressed & BTN_RIGHT) moveTo(1, 0);
    if (pressed & BTN_UP)    moveTo(0, -1);
    if (pressed & BTN_DOWN)  moveTo(0, 1);
    const unsigned int yes = menuFaceHint(true, "").btn, no = keyboardCancelHint().btn;
#if defined(REMOTE_POINTER)
    float px, py;
    if (inputPcPointer(&px, &py)) {
        int on = -1;
        for (int i = 0; i < s_nKeys; i++) {
            const Key& k = s_keys[i];
            if (px >= k.x && px < k.x + k.w + 1 && py >= k.y && py < k.y + ROW) on = i;
        }
        if (on >= 0) s_at = on;
        else pressed &= ~yes;
    }
#endif
    if (was != s_at) uiSound(UI_SFX_FOCUS);
    if (pressed & no) {
        memcpy(s_text, s_old, sizeof s_text);
        for (s_len = 0; s_text[s_len]; s_len++) {}
        if (s_cur > s_len) s_cur = s_len;
        uiSound(UI_SFX_BACK);
        s_gaveUp = true;
        s_status = KEYBOARD_CLOSED;
        return;
    }
    if (pressed & yes) press(s_keys[s_at].c);
    for (int c = K_SHIFT; c <= K_DONE && s_status == KEYBOARD_VISIBLE; c++)
        if (pressed & shortcut(c, 0)) press(c);
}

struct ColV { unsigned int c; float x, y, z; };
ColV s_v[128];
int  s_nv;
void flush() {
    if (!s_nv) return;
    if (ColV* v = (ColV*)g_renderer.ListAlloc(s_nv * sizeof(ColV))) {
        memcpy(v, s_v, s_nv * sizeof(ColV));
        g_renderer.StateSetTextureEnable(false);
        g_renderer.DrawVerticesScreen(Renderer::PRIMITIVE_TYPE_SPRITES, s_nv, v, Renderer::VERTEX_TYPE_PC_2D);
        g_renderer.StateSetTextureEnable(true);
    }
    s_nv = 0;
}
void fill(float x, float y, float w, float h, unsigned int c) {
    if (s_nv == 128) flush();
    s_v[s_nv++] = (ColV){ c, x, y, 0 };
    s_v[s_nv++] = (ColV){ c, x + w, y + h, 0 };
}

struct Style { unsigned int face, lit, light, dark, ink, shadow; };
const Style LETTER  = { 0xFFC6C6C6u, 0xFFEAEAEAu, 0xFFFFFFFFu, 0xFF6E6E6Eu, 0xFF383838u, 0 };
const Style CONTROL = { 0xFF8B8B8Bu, 0xFFA8A8A8u, 0xFFB5B5B5u, 0xFF525252u, 0xFFFFFFFFu, 0xFF383838u };
const Style GREEN   = { 0xFF3A9E54u, 0xFF4DBD6Au, 0xFF6CD48Eu, 0xFF206230u, 0xFFFFFFFFu, 0xFF184422u };

const Style& styleOf(const Key& k) {
    if (k.c == K_DONE || (k.c == K_SHIFT && s_shift)) return GREEN;
    return k.c < 32 ? CONTROL : LETTER;
}
bool down(const Key& k) { return (g_heldButtons & shortcut(k.c, 0)) != 0; }

void drawCap(const Key& k, bool on) {
    const Style& s = styleOf(k);
    const float x = k.x, y = k.y, w = k.w, h = KEY_H;
    fill(x + 1, y, w - 2, h, 0xFF000000u);
    fill(x, y + 1, w, h - 2, 0xFF000000u);
    fill(x + 1, y + 1, w - 2, h - 2, on ? s.lit : s.face);
    fill(x + 1, y + 1, w - 2, 1, s.light);
    fill(x + 1, y + 2, 1, h - 4, s.light);
    fill(x + 1, y + h - 2, w - 2, 1, s.dark);
    fill(x + w - 2, y + 2, 1, h - 4, s.dark);
}

struct Glyph { unsigned char w, h; unsigned short row[7]; };
const Glyph G_UP    = { 7, 7, { 0x1000, 0x3800, 0x7C00, 0xFE00, 0x3800, 0x3800, 0x3800 } },
            G_LEFT  = { 8, 7, { 0x1000, 0x3000, 0x7F00, 0xFF00, 0x7F00, 0x3000, 0x1000 } },
            G_RIGHT = { 8, 7, { 0x0800, 0x0C00, 0xFE00, 0xFF00, 0xFE00, 0x0C00, 0x0800 } },
            G_ENTER = { 8, 7, { 0x0300, 0x2300, 0x6300, 0xFF00, 0xFF00, 0x6000, 0x2000 } },
            G_TICK  = { 9, 7, { 0x0180, 0x0380, 0xC700, 0xEE00, 0x7C00, 0x3800, 0x1000 } },
            G_DEL   = { 10, 7, { 0x3FC0, 0x76C0, 0xF0C0, 0xF9C0, 0xF0C0, 0x76C0, 0x3FC0 } },
            G_SPACE = { 11, 3, { 0x8020, 0x8020, 0xFFE0 } };
const Glyph* glyphOf(int c) {
    switch (c) {
        case K_SHIFT:  return &G_UP;
        case K_LEFT:   return &G_LEFT;
        case K_RIGHT:  return &G_RIGHT;
        case K_ENTER:  return &G_ENTER;
        case K_DONE:   return &G_TICK;
        case K_DELETE: return &G_DEL;
        case K_SPACE:  return &G_SPACE;
    }
    return 0;
}
void drawGlyph(const Glyph& g, float x, float y, unsigned int c) {
    for (int r = 0; r < g.h; r++)
        for (int i = 0, n; i < g.w; i += n + 1) {
            for (n = 0; i + n < g.w && (g.row[r] & (0x8000 >> (i + n))); n++) {}
            if (n) fill(x + i, y + r, n, 1, c);
        }
}

void drawFace(const Key& k) {
    const Style& s = styleOf(k);
    const Glyph* g = glyphOf(k.c);
    char text[4] = "";
    if (k.c == K_TAB) strcpy(text, s_symbols ? "ABC" : "#+=");
    else if (!g) { const unsigned short u[2] = { k.c, 0 }; fontBytesFromUtf16(u, text, 2); }
    ButtonIcon icon = BTN_ICON_COUNT;
    shortcut(k.c, &icon);
    const bool has = icon != BTN_ICON_COUNT && g_btnIconsHave;
    const ButtonIconRect r = has ? buttonIconRect(icon) : (ButtonIconRect){ 0, 0, 0, 0, 0, 0 };
    const int tw = g ? g->w : fontTextWidth(g_uiFont, text), gap = has ? 4 : 0, iw = (int)r.w;
    int x = k.x + (k.w - tw - gap - iw + 1) / 2;
    const bool iconFirst = k.c == K_SHIFT || k.c == K_RIGHT;
    const int ix = iconFirst ? x : x + tw + gap;
    if (iconFirst) x += iw + gap;
    if (has) buttonIconDraw(icon, ix, k.y + (float)(((int)KEY_H - (int)r.h) / 2), down(k));
    if (g) {
        const float y = k.y + (float)(((int)KEY_H - g->h) / 2);
        drawGlyph(*g, x + 1, y + 1, s.shadow);
        drawGlyph(*g, x, y, s.ink);
    } else {
        if (s.shadow) fontDrawText(g_uiFont, x + 1, k.y + 7.0f, text, s.shadow);
        fontDrawText(g_uiFont, x, k.y + 6.0f, text, s.ink);
    }
}

void textBox(int y, int h, const unsigned short* title, const unsigned short* text, int caret, bool full, bool caretOn) {
    lcePanel(84, y, 312, h);
    char line[KEYBOARD_MAX + 2];
    fontBytesFromUtf16(title, line, 100);
    fontDrawText(g_uiFont, 100, y + 11, line, 0xFF404040u);
    lceFill(98, y + 26, 284, 18, 0xFF000000u);
    lceFill(99, y + 27, 282, 16, 0xFF303030u);

    fontBytesFromUtf16(text, line, KEYBOARD_MAX + 1, true);
    for (char* c = line; *c; c++) if (*c == '\n') *c = ' ';
    char* from = line;
    char* cur = line + caret;
    const char keep = *cur;
    *cur = 0;
    while (fontTextWidth(g_uiFont, from) > 268) from++;
    const int cx = 104 + fontTextWidth(g_uiFont, from);
    *cur = keep;
    for (int n = (int)strlen(from); n > 0 && fontTextWidth(g_uiFont, from) > 272; n--) from[n - 1] = 0;
    fontDrawText(g_uiFont, 104, y + 31, from, 0xFFFFFFFFu);
    if (caretOn) lceFill(cx, y + 30, 1, 10, 0xFFFFFFFFu);
    if (full) fontDrawText(g_uiFont, 340, y + 11, "Full", 0xFF2020C0u);
}
}

ButtonHint keyboardCancelHint() {
#if defined(PLATFORM_WII)
    if (g_wiiPad >= 2) return (ButtonHint){ BTN_ICON_TRIANGLE, BTN_TRIANGLE, "Cancel" };
#endif
    return menuFaceHint(false, "Cancel");
}

int  keyboardTop() {
    int x, y;
    g_renderer.UiSpare(&x, &y);
    return (int)UI_HINTS_Y + y - 8 - 5 - 120;
}
bool keyboardOpen(const unsigned short* title, const unsigned short* text, int maxLen, bool inPlace, int caret) {
    s_inPlace = inPlace;
    s_top = inPlace ? keyboardTop() + 10 : 112;
#if defined(PLATFORM_PC)
    s_left = 100;
    if (keyboardFits) { s_left = 178; s_top = 86; }
#endif
    memset(s_title, 0, sizeof s_title);
    memset(s_text, 0, sizeof s_text);
    for (int i = 0; i < 127 && title[i]; i++) s_title[i] = title[i];
    s_max = maxLen < 1 ? 1 : maxLen > KEYBOARD_MAX ? KEYBOARD_MAX : maxLen;
    for (s_len = 0; s_len < s_max && text[s_len]; s_len++) s_text[s_len] = text[s_len];
    s_cur = caret >= 0 && caret < s_len ? caret : s_len;
    s_blinkUs = sysTimeUs();
    memcpy(s_old, s_text, sizeof s_old);
    s_symbols = s_shift = s_gaveUp = false;
    s_at = 10;
    layout();
    s_last = g_heldButtons;
    s_status = KEYBOARD_VISIBLE;
    return true;
}
int  keyboardStatus() { return s_status; }
bool keyboardGaveUp() { return s_gaveUp; }
#if defined(PLATFORM_PC)
void padKeyboardClose() { s_status = KEYBOARD_CLOSED; }
void keyboardBox(const unsigned short* title, const unsigned short* text, int caret, bool full, bool caretOn) {
    textBox(108, 56, title, text, caret, full, caretOn);
}
#else
const unsigned short* keyboardResult() { return s_text; }
#endif
const unsigned short* keyboardLive() { return s_text; }
int  keyboardCaret() { return s_cur; }
bool keyboardCaretShown() { return !(((sysTimeUs() - s_blinkUs) / 500000) & 1); }

void keyboardStep(int) {
    if (s_status != KEYBOARD_VISIBLE || !g_uiFont) return;
    input();
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);
    if (s_inPlace) lcePanel(s_left - 16, s_top - 10, 312, 120);
    else           textBox(54, 172, s_title, s_text, s_cur, s_len >= s_max, keyboardCaretShown());

    for (int i = 0; i < s_nKeys; i++) drawCap(s_keys[i], i == s_at || down(s_keys[i]));
    const Key& k = s_keys[s_at];
    const unsigned int YELLOW = 0xFF00D8FFu;
    fill(k.x - 2, k.y - 2, k.w + 4, 2, YELLOW);
    fill(k.x - 2, k.y + KEY_H, k.w + 4, 2, YELLOW);
    fill(k.x - 2, k.y, 2, KEY_H, YELLOW);
    fill(k.x + k.w, k.y, 2, KEY_H, YELLOW);
    flush();
    for (int i = 0; i < s_nKeys; i++) drawFace(s_keys[i]);
    flush();
#if defined(REMOTE_POINTER)
    lcePointerDraw();
#endif
}

#if !defined(PLATFORM_PC)
char g_playerName[PLAYER_NAME_MAX + 1] = "Player";
void playerNameSet(const char* name) {
    while (*name == ' ') name++;
    int n = 0;
    for (; n < PLAYER_NAME_MAX && name[n] && name[n] != '\n' && name[n] != '\r'; n++) g_playerName[n] = name[n];
    while (n > 0 && g_playerName[n - 1] == ' ') n--;
    g_playerName[n] = 0;
    if (!n) strcpy(g_playerName, "Player");
}
void systemNickname(char* out, int cap) { snprintf(out, cap, "%s", g_playerName); }
#endif
