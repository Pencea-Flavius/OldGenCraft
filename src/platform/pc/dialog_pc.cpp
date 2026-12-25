
#include "platform/dialog.h"
#include "platform/pc/pc_window.h"
#include "render/render_manager.h"
#include "gpu/font.h"
#include <SDL2/SDL.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

int g_pcKeyboardKind = KEYBOARD_FIELD;
extern bool g_worldBuilt;

#if defined(PLATFORM_ANDROID)
int  androidVisibleHeight();
void androidPaste();
void glesToCanvas(float px, float py, float* x, float* y);
int  bookTouchAt(float px, float py);
int  signTouchLine(float x, float y);
#endif

namespace {
int s_endedBy = 0;
unsigned short s_old[KEYBOARD_MAX + 1], s_text[KEYBOARD_MAX + 1];
int s_len = 0, s_cur = 0, s_max = 0, s_status = KEYBOARD_CLOSED;
unsigned int s_blinkMs = 0;

void erase(int at) {
    if (at < 0 || at >= s_len) return;
    memmove(s_text + at, s_text + at + 1, (s_len - at) * sizeof s_text[0]);
    s_len--;
    s_cur = at;
}
void put(unsigned short c) {
    if (s_len >= s_max) return;
    memmove(s_text + s_cur + 1, s_text + s_cur, (s_len - s_cur + 1) * sizeof s_text[0]);
    s_text[s_cur++] = c;
    s_len++;
    if (keyboardFits && !keyboardFits(s_text)) erase(s_cur - 1);
}

void finish(int by) {
    s_endedBy = by;
    if (by == KEYBOARD_END_ESC && g_pcKeyboardKind == KEYBOARD_FIELD) {
        memcpy(s_text, s_old, sizeof s_text);
        for (s_len = 0; s_text[s_len]; s_len++) {}
        if (s_cur > s_len) s_cur = s_len;
    }
    SDL_StopTextInput();
    s_status = KEYBOARD_CLOSED;
}

void box(float x0, float y0, float x1, float y1, unsigned int abgr) {
    struct V { unsigned int c; float x, y, z; };
    V* v = (V*)g_renderer.FrameAlloc(2 * sizeof(V));
    if (!v) return;
    v[0] = { abgr, x0, y0, 0 };
    v[1] = { abgr, x1, y1, 0 };
    g_renderer.StateSetTextureEnable(false);
    g_renderer.DrawVerticesScreen(Renderer::PRIMITIVE_TYPE_SPRITES, 2, v, Renderer::VERTEX_TYPE_PC_2D);
    g_renderer.StateSetTextureEnable(true);
}

bool mayPaste() { return g_pcKeyboardKind == KEYBOARD_FIELD && !g_worldBuilt; }
void typeUtf8(const char* text) {

    for (const unsigned char* p = (const unsigned char*)text; *p && s_len < s_max;) {
        unsigned int c = *p++;
        if (c >= 0xC0 && c < 0xE0 && (*p & 0xC0) == 0x80) c = ((c & 0x1F) << 6) | (*p++ & 0x3F);
        else if (c >= 0x80) { while ((*p & 0xC0) == 0x80) p++; continue; }
        if (c >= 32 && c < 256) put((unsigned short)c);
    }
}
#if defined(PLATFORM_ANDROID)
const float PASTE_X = 428, PASTE_W = 44, PASTE_H = 18;
float pasteY() { float x, y; glesToCanvas(0, (float)androidVisibleHeight(), &x, &y); return floorf(y) - PASTE_H - 3; }
#endif
}

bool keyboardOpen(const unsigned short*, const unsigned short* text, int maxLen, bool, int caret) {
    memset(s_text, 0, sizeof s_text);
    s_max = maxLen < 1 ? 1 : maxLen > KEYBOARD_MAX ? KEYBOARD_MAX : maxLen;
    for (s_len = 0; s_len < s_max && text[s_len]; s_len++) s_text[s_len] = text[s_len];
    s_cur = caret >= 0 && caret < s_len ? caret : s_len;
    s_blinkMs = SDL_GetTicks();
    memcpy(s_old, s_text, sizeof s_old);
    s_status = KEYBOARD_VISIBLE;
    SDL_StartTextInput();
    return true;
}
int  keyboardStatus() { return s_status; }
const unsigned short* keyboardResult() { return s_text; }
const unsigned short* keyboardLive() { return s_text; }
int  keyboardEndedBy() { return s_endedBy; }
int  keyboardTop() { return 248; }
int  keyboardCaret() { return s_cur; }
bool keyboardCaretShown() { return !(((SDL_GetTicks() - s_blinkMs) / 500) & 1); }

void keyboardStep(int) {
    if (s_status != KEYBOARD_VISIBLE || !g_uiFont) return;
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);
    const char* keys = g_pcKeyboardKind == KEYBOARD_PAGE ? "Esc: Done    Page Up / Page Down: Turn Page"
                     : g_pcKeyboardKind == KEYBOARD_LINES ? "Enter: Next Line    Esc: Done" : "Enter: OK    Esc: Cancel";
#if defined(PLATFORM_ANDROID)
    keys = "Back: Done";
#endif
    {
#if defined(PLATFORM_ANDROID)
        if (mayPaste()) {
            const float y = pasteY();
            box(PASTE_X, y, PASTE_X + PASTE_W, y + PASTE_H, 0xFF000000u);
            box(PASTE_X + 1, y + 1, PASTE_X + PASTE_W - 1, y + PASTE_H - 1, 0xFFB5B5B5u);
            box(PASTE_X + 2, y + 2, PASTE_X + PASTE_W - 1, y + PASTE_H - 1, 0xFF6E6E6Eu);
            fontDrawTextShadow(g_uiFont, PASTE_X + floorf((PASTE_W - fontTextWidth(g_uiFont, "Paste")) / 2), y + 5, "Paste", 0xFFFFFFFFu);
        }
#endif
        if (g_pcKeyboardKind == KEYBOARD_FIELD) return;
#if defined(PLATFORM_ANDROID)
        if (g_pcKeyboardKind == KEYBOARD_PAGE) return;
#endif
        const float w = (float)fontTextWidth(g_uiFont, keys);
        box(234 - w / 2, keyboardTop(), 246 + w / 2, 264, 0xC0000000u);
        fontDrawText(g_uiFont, 240 - w / 2, 252, keys, 0xFFFFFFFFu);
        return;
    }
}

bool pcKeyboardEvent(const SDL_Event& e) {
    if (s_status != KEYBOARD_VISIBLE) return false;
    if (e.type == SDL_TEXTINPUT) {
        typeUtf8(e.text.text);
        s_blinkMs = SDL_GetTicks();
        return true;
    }
    if (e.type == SDL_KEYDOWN) {
        const SDL_Keycode k = e.key.keysym.sym;
        s_blinkMs = SDL_GetTicks();
        const bool page = g_pcKeyboardKind == KEYBOARD_PAGE, lines = page || g_pcKeyboardKind == KEYBOARD_LINES;
        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) { if (page) put('\n'); else finish(KEYBOARD_END_ENTER); }
        else if (k == SDLK_ESCAPE) finish(KEYBOARD_END_ESC);
        else if (k == SDLK_UP && lines)      finish(KEYBOARD_END_UP);
        else if (k == SDLK_DOWN && lines)    finish(KEYBOARD_END_DOWN);
        else if (k == SDLK_PAGEUP && page)   finish(KEYBOARD_END_PAGEUP);
        else if (k == SDLK_PAGEDOWN && page) finish(KEYBOARD_END_PAGEDOWN);
        else if (k == SDLK_BACKSPACE) erase(s_cur - 1);
        else if (k == SDLK_DELETE) erase(s_cur);
        else if (k == SDLK_LEFT)  { if (s_cur > 0) s_cur--; }
        else if (k == SDLK_RIGHT) { if (s_cur < s_len) s_cur++; }
#if !defined(PLATFORM_ANDROID)
        else if (((k == SDLK_v && (e.key.keysym.mod & KMOD_CTRL)) || (k == SDLK_INSERT && (e.key.keysym.mod & KMOD_SHIFT))) && mayPaste()) {
            if (char* t = SDL_GetClipboardText()) { typeUtf8(t); SDL_free(t); }
        }
#endif
        else if (k == SDLK_HOME) s_cur = 0;
        else if (k == SDLK_END)  s_cur = s_len;
        return true;
    }
#if defined(PLATFORM_ANDROID)
    if (e.type == SDL_MOUSEBUTTONDOWN && mayPaste()) {
        float x, y;
        glesToCanvas((float)e.button.x, (float)e.button.y, &x, &y);
        if (x >= PASTE_X - 6 && x < PASTE_X + PASTE_W + 6 && y >= pasteY() - 6 && y < pasteY() + PASTE_H + 6) { androidPaste(); return true; }
    }
    if (e.type == SDL_MOUSEBUTTONDOWN && g_pcKeyboardKind == KEYBOARD_PAGE) {
        float x, y;
        glesToCanvas((float)e.button.x, (float)e.button.y, &x, &y);
        const int at = bookTouchAt(x, y);
        if (at < 0) finish(KEYBOARD_END_ESC); else s_cur = at < s_len ? at : s_len;
        s_blinkMs = SDL_GetTicks();
        return true;
    }
    if (e.type == SDL_MOUSEBUTTONDOWN && g_pcKeyboardKind == KEYBOARD_LINES) {
        float x, y;
        glesToCanvas((float)e.button.x, (float)e.button.y, &x, &y);
        const int line = signTouchLine(x, y);
        finish(line < 0 ? KEYBOARD_END_ESC : KEYBOARD_END_LINE0 + line);
        return true;
    }
#endif
    if (e.type == SDL_MOUSEBUTTONDOWN && g_pcKeyboardKind != KEYBOARD_LINES) finish(KEYBOARD_END_CLICK);
    return e.type == SDL_KEYUP;
}

#if defined(PLATFORM_ANDROID)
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
#else
void systemNickname(char* out, int cap) {
    const char* u = getenv("USER");
    snprintf(out, cap, "%s", u ? u : "");
}
#endif
