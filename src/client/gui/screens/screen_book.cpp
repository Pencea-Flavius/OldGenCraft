
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include <cmath>
#include <cstdio>
#include <cstring>

#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/hud.h"
#include "gpu/font.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#if defined(PLATFORM_ANDROID)
#include "platform/android/android.h"
#endif
#include "platform/audio/sound.h"
#include "platform/dialog.h"
#include "platform/input.h"
#include "platform/sys.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/tile/tile_gui_hooks.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#include "render/c3d/ctr_screens.h"
#endif

extern Level g_level;

static const float BOOK = 192.0f, TEXT_W = 116.0f, TEXT_H = 118.0f, LINE_H = 9.0f;
static Book    s_book;
PLAYER_STATE_TEXT(s_book)
static bool    s_editable, s_signing;
PLAYER_STATE(s_editable) PLAYER_STATE(s_signing)
static int     s_page;
PLAYER_STATE(s_page)
static Texture s_tex;
static bool    s_haveTex = false;

static void drawCaret(float x, float y) { lceFill(x, y - 1, 1, 9, 0xFF000000u); }

struct Line { short at, n; };
static Line s_lines[Book::MAX_PAGE + 2];
PLAYER_STATE(s_lines)
static int  s_nLines;
PLAYER_STATE(s_nLines)
static float lineWidth(const Font* font, const char* text, int at, int n) {
    char line[Book::MAX_PAGE + 1];
    memcpy(line, text + at, n);
    line[n] = 0;
    return fontTextWidth(font, line);
}
static int wrapText(const Font* font, const char* text) {
    s_nLines = 0;
    const char* p = text;
    bool open = true;
    while (*p) {
        int n = 0, lastSpace = -1;
        while (p[n] && p[n] != '\n') {
            if (lineWidth(font, p, 0, n + 1) > TEXT_W) break;
            if (p[n] == ' ') lastSpace = n;
            n++;
        }
        if (p[n] && p[n] != '\n' && lastSpace > 0) n = lastSpace;
        if (n == 0 && p[0] != '\n') n = 1;
        s_lines[s_nLines++] = (Line){ (short)(p - text), (short)n };
        p += n;
        open = *p == '\n';
        if (*p == '\n' || (*p == ' ' && lastSpace == n)) p++;
    }
    if (open) s_lines[s_nLines++] = (Line){ (short)(p - text), 0 };
    return s_nLines;
}
static int lineOf(int caret) {
    int i = 0;
    while (i + 1 < s_nLines && caret > s_lines[i].at + s_lines[i].n) i++;
    return i;
}
static void drawWrapped(const Font* font, const char* text, float x, float y, int caret = -1) {
    wrapText(font, text);
    char line[Book::MAX_PAGE + 1];
    for (int i = 0; i < s_nLines; i++) {
        memcpy(line, text + s_lines[i].at, s_lines[i].n);
        line[s_lines[i].n] = 0;
        fontDrawText(font, x, y + i * LINE_H, line, 0xFF000000u);
    }
    if (caret < 0) return;
    const int i = lineOf(caret);
    drawCaret(x + lineWidth(font, text, s_lines[i].at, caret - s_lines[i].at), y + i * LINE_H);
}

static int s_caret;
PLAYER_STATE(s_caret)
static unsigned int s_blinkUs;
PLAYER_STATE(s_blinkUs)
static std::string s_rest;
PLAYER_STATE_TEXT(s_rest)
static void caretTo(int at) { s_caret = at; s_blinkUs = sysTimeUs(); }
static int nearestLetter(const Font* font, const std::string& page, int line, float x) {
    float best = 1e9f;
    int at = s_lines[line].at;
    for (int n = 0; n <= s_lines[line].n; n++) {
        const float d = fabsf(lineWidth(font, page.c_str(), s_lines[line].at, n) - x);
        if (d < best) { best = d; at = s_lines[line].at + n; }
    }
    return at;
}
#if defined(PLATFORM_3DS)
static float bookY() { return 26; }

static const float KEY_X = CTR_X0 + 10, KEY_W = 300, KEY_H = 42, KEY_STEP = 48, KEY_Y = CTR_Y0 + 12, TURN_W = 56;
#else
static float bookY() {
#if defined(PLATFORM_PC)
    if (keyboardOnPad()) return 45.0f;
#endif
    return UI_BIG ? 32.0f : fminf(30.0f, keyboardTop() - BOOK - 4.0f);
}
#endif
static float bookX() {
#if defined(PLATFORM_PC)
    if (keyboardOnPad()) return -12.0f;
#endif
    return floorf((480.0f - BOOK) / 2.0f);
}
static void moveCaret(const Font* font, const std::string& page, int dx, int dy) {
    int at = s_caret + dx;
    if (dy) {
        wrapText(font, page.c_str());
        const int i = lineOf(s_caret), to = i + dy;
        if (to < 0) at = 0;
        else if (to >= s_nLines) at = (int)page.size();
        else at = nearestLetter(font, page, to, lineWidth(font, page.c_str(), s_lines[i].at, s_caret - s_lines[i].at));
    }
    if (at < 0 || at > (int)page.size()) return;
    if (at != s_caret) uiSound(UI_SFX_FOCUS);
    caretTo(at);
}

static ItemInstance* heldBook() {
    ItemInstance* it = g_level.player ? g_level.player->inventory->getSelected() : 0;
    return it && (it->id == ITEM_WRITABLE_BOOK || it->id == ITEM_WRITTEN_BOOK) ? it : 0;
}

const char* pausePlayerName();

static void save(bool sign) {
    ItemInstance* it = heldBook();
    if (!it || !s_editable) return;
    while (s_book.pages.size() > 1 && s_book.pages.back().empty()) s_book.pages.pop_back();
    if (sign) {
        char name[32] = "";
        snprintf(name, sizeof name, "%s", pausePlayerName());
        s_book.author = name[0] ? name : "Player";
        it->id = ITEM_WRITTEN_BOOK;
    } else {
        s_book.title.clear();
        if (s_book.pages.size() == 1 && s_book.pages[0].empty()) { it->extra.clear(); return; }
    }
    bookSet(it, s_book);
}

#if defined(PLATFORM_ANDROID)
static bool touched() { return inputTouchActive(); }

int bookTouchAt(float px, float py) {
    const float x = px - bookX(), y = py - bookY();
    if (!g_uiFont || x < 16 || x >= BOOK - 16 || y < 0 || y >= BOOK) return -1;
    const std::string& page = s_book.pages[s_page];
    wrapText(g_uiFont, page.c_str());
    int line = (int)floorf((y - 32) / LINE_H);
    if (line < 0) line = 0;
    if (line >= s_nLines) return (int)page.size();
    return nearestLetter(g_uiFont, page, line, x - 36);
}

void bookTouchField(float* top, float* bottom, float* caret) {
    *top = bookY() + 14;
    *bottom = bookY() + 32 + TEXT_H;
    if (g_uiFont) wrapText(g_uiFont, s_book.pages[s_page].c_str());
    *caret = bookY() + 32 + (lineOf(keyboardCaret()) + 1) * LINE_H;
}
#else
static bool touched() { return false; }
#endif

struct BookScreen : LceContainerScreen {
    BookScreen() : LceContainerScreen(BOOK, BOOK, 0, 0, 0, 0, 0) {}
    void initMenu(ContainerMenu& m) { m.count = 0; }
    int  sectionInDirection(int g, Tap, int*, int*) { return g; }
    void setClosed() {
        if (s_haveTex) { g_renderer.ListSync(); textureFree(&s_tex); s_haveTex = false; }
    }

    void shut() { uiSound(UI_SFX_BACK); setClosed(); s_open = 0; }

    void write() {
        char title[32];
        snprintf(title, sizeof title, "Page %d:", s_page + 1);

        const std::string& page = s_book.pages[s_page];
        s_rest = keyboardLive() ? "" : page.substr(s_caret);
        startOsk(OSK_TARGET_BOOK, title, page.substr(0, page.size() - s_rest.size()).c_str(),
                 Book::MAX_PAGE - (int)s_rest.size(), s_caret);
    }
    void turnTo(int page) { s_page = page; caretTo((int)s_book.pages[page].size()); uiSound(UI_SFX_FOCUS); }
    void turnNext() {
        const int n = (int)s_book.pages.size();
        if (s_page + 1 == n && s_editable && n < Book::MAX_PAGES) s_book.pages.push_back("");
        if (s_page + 1 < (int)s_book.pages.size()) turnTo(s_page + 1);
    }

#if defined(PLATFORM_3DS)

    struct Key { const char* label; unsigned int btn; };
    int keys(Key* k) {
        int n = 0;
        if (s_signing) {
            k[n++] = (Key){ "Title", BTN_SQUARE };
            if (!s_book.title.empty()) k[n++] = (Key){ "Sign and Close", BTN_CROSS };
            k[n++] = (Key){ "Cancel", BTN_CIRCLE };
            return n;
        }
        if (s_editable) { k[n++] = (Key){ "Write", BTN_CROSS }; k[n++] = (Key){ "Sign", BTN_SQUARE }; }
        k[n++] = (Key){ "Done", BTN_CIRCLE };
        return n;
    }
    unsigned int keyAt(float x, float y) {
        const int row = (int)floorf((y - KEY_Y) / KEY_STEP);
        if (row == 0 && !s_signing) return x < KEY_X + TURN_W + 4 ? BTN_LTRIGGER : x >= KEY_X + KEY_W - TURN_W - 4 ? BTN_RTRIGGER : 0;
        Key k[4];
        return row > 0 && row <= keys(k) ? k[row - 1].btn : 0;
    }
    void drawKeys(MenuState& s) {
        ctrItemsScreen();
        guiFill(CTR_X0, CTR_Y0, 320, 240, 0xFFC6C6C6u);
        char at[32];
        snprintf(at, sizeof at, "Page %d of %d", s_page + 1, (int)s_book.pages.size());
        ctrText(s, KEY_X + KEY_W / 2, KEY_Y + 14, s_signing ? "Sign the Book" : at, 0xFF303030u, KEY_W - 2 * TURN_W - 8, LCE_ALIGN_CENTRE);
        const int n = (int)s_book.pages.size();
        if (!s_signing && s_page > 0) ctrButton(s, KEY_X, KEY_Y, TURN_W, KEY_H, "<");
        if (!s_signing && (s_page + 1 < n || (s_editable && n < Book::MAX_PAGES)))
            ctrButton(s, KEY_X + KEY_W - TURN_W, KEY_Y, TURN_W, KEY_H, s_page + 1 < n ? ">" : "+");
        Key k[4];
        for (int i = 0, all = keys(k); i < all; i++) ctrButton(s, KEY_X, KEY_Y + (i + 1) * KEY_STEP, KEY_W, KEY_H, k[i].label);
    }
    enum { CURSOR = 0 };
#else
    enum { CURSOR = 1 };
#endif

    void handleInput(MenuState& s, unsigned int pressed, unsigned int) {
        if (!heldBook()) { setClosed(); s_open = 0; return; }
        bool confirm = (pressed & BTN_CROSS) != 0;
#if defined(PLATFORM_3DS)
        float px, py;
        inputPcPointer(&px, &py);
        if (ctrTapped()) { pressed = confirm ? keyAt(px, py) : 0; confirm = (pressed & BTN_CROSS) != 0; }
#endif
#if defined(PLATFORM_ANDROID)
        if (touched()) {
            float px, py;
            inputPcPointer(&px, &py);
            const int at = confirm ? bookTouchAt(px, py) : -1;
            if (at >= 0 && s_signing) pressed |= BTN_SQUARE;
            else if (at >= 0 && s_editable) { caretTo(at); write(); return; }
            confirm = (pressed & BTN_SELECT) != 0;
        }
#endif
        if (s_signing) {
            if (pressed & BTN_SQUARE) startOsk(OSK_TARGET_BOOK, "Enter Book Title:", s_book.title.c_str(), Book::MAX_TITLE);
            if (pressed & BTN_CIRCLE) { s_signing = false; uiSound(UI_SFX_BACK); }
            if (confirm && !s_book.title.empty()) { save(true); shut(); }
            return;
        }

        if ((pressed & (BTN_LTRIGGER | (s_editable && CURSOR ? 0 : BTN_LEFT))) && s_page > 0) turnTo(s_page - 1);
        if (pressed & (BTN_RTRIGGER | (s_editable && CURSOR ? 0 : BTN_RIGHT))) {
            turnNext();
        }
        if (s_editable && CURSOR && s.haveFont) {
            const std::string& page = s_book.pages[s_page];
            if (pressed & BTN_LEFT)  moveCaret(&s.font, page, -1, 0);
            if (pressed & BTN_RIGHT) moveCaret(&s.font, page, 1, 0);
            if (pressed & BTN_UP)    moveCaret(&s.font, page, 0, -1);
            if (pressed & BTN_DOWN)  moveCaret(&s.font, page, 0, 1);
        }
        if (s_editable && confirm) write();
        if (s_editable && (pressed & BTN_SQUARE)) {
            s_signing = true;
            uiSound(UI_SFX_PRESS);
            startOsk(OSK_TARGET_BOOK, "Enter Book Title:", s_book.title.c_str(), Book::MAX_TITLE);
        }
        if (pressed & (BTN_CIRCLE | BTN_START)) { save(false); shut(); }
    }

    int hints(ButtonHint* h) {
        int n = 0;
        if (menuOskUp()) return 0;
        if (s_signing) {
            if (!s_book.title.empty()) { h[n++] = menuFaceHint(true, "Sign and Close"); if (touched()) h[n - 1].btn = BTN_SELECT; }
            h[n++] = menuFaceHint(false, "Cancel");
            h[n++] = (ButtonHint){ BTN_ICON_SQUARE, BTN_SQUARE, "Title" };
            return n;
        }
        if (s_editable) { h[n++] = menuFaceHint(true, "Write"); if (touched()) h[n - 1].btn = BTN_SELECT; }
        h[n++] = menuFaceHint(false, "Done");
        if (s_editable) h[n++] = (ButtonHint){ BTN_ICON_SQUARE, BTN_SQUARE, "Sign" };
        if (s_editable && CURSOR) h[n++] = (ButtonHint){ BTN_ICON_DPAD, BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT, "Cursor" };
        h[n++] = (ButtonHint){ menuShoulderIcon(false), BTN_LTRIGGER, "" };
        h[n++] = (ButtonHint){ menuShoulderIcon(true),  BTN_RTRIGGER, "Turn Page" };
        return n;
    }

    void renderBackground(MenuState&) { g_renderer.StateSetDepthTestEnable(false); }

    void renderContent(MenuState& s) {
        const float x = bookX(), y = bookY();
#if defined(PLATFORM_ANDROID)
        glesUiFocus(BOOK, y + BOOK / 2, BOOK + 4);
#endif
#if defined(PLATFORM_3DS)
        drawKeys(s);
        const CtrTop top;
#endif
        if (s_haveTex) {
            textureBind(&s_tex);
            spriteDraw(&s_tex, x, y, BOOK, BOOK, 0, 0, BOOK, BOOK, 0xFFFFFFFFu);
        }
        if (s.haveFont) {
            const Font* f = &s.font;
            char buf[96];
            if (s_signing) {
                const char* t = "Enter Book Title:";
                fontDrawText(f, x + 36 + floorf((TEXT_W - fontTextWidth(f, t)) / 2), y + 32, t, 0xFF000000u);
                snprintf(buf, sizeof buf, "%s%s", s_book.title.c_str(), menuOskUp() && keyboardLive() ? "" : "_");
                const float tx = x + 36 + floorf((TEXT_W - fontTextWidth(f, buf)) / 2);
                fontDrawText(f, tx, y + 48, buf, 0xFF000000u);
                const int caret = keyboardCaret();
                if (menuOskUp() && keyboardCaretShown() && caret <= (int)s_book.title.size()) drawCaret(tx + fontTextWidth(f, s_book.title.substr(0, caret).c_str()), y + 48);
                char name[32] = "";
                snprintf(name, sizeof name, "%s", pausePlayerName());
                snprintf(buf, sizeof buf, "by %s", name[0] ? name : "Player");
                fontDrawText(f, x + 36 + floorf((TEXT_W - fontTextWidth(f, buf)) / 2), y + 58, buf, 0xFFAA0000u);
                drawWrapped(f, "Note! When you sign the book, it will no longer be editable.", x + 36, y + 80);
            } else {
                snprintf(buf, sizeof buf, "Page %d of %d", s_page + 1, (int)s_book.pages.size());
                fontDrawText(f, x + BOOK - 44 - fontTextWidth(f, buf), y + 16, buf, 0xFF000000u);
                const std::string& page = s_book.pages[s_page];
                const bool shown = menuOskUp() ? keyboardCaretShown() : !(((sysTimeUs() - s_blinkUs) / 500000) & 1);
                drawWrapped(f, page.c_str(), x + 36, y + 32, s_editable && shown ? s_caret : -1);
            }
        }
        g_renderer.StateSetDepthTestEnable(true);
    }
};
static BookScreen s_screen;
PLAYER_STATE(s_screen)

static bool pageFits(const Font* font, const char* text) { return wrapText(font, text) * LINE_H <= TEXT_H; }

void bookOskDone(const char* text, const Font* font) {
    if (LceContainerScreen::s_open != &s_screen) return;
    if (s_signing) {
        while (*text == ' ') text++;
        s_book.title = text;
        while (!s_book.title.empty() && s_book.title[s_book.title.size() - 1] == ' ') s_book.title.erase(s_book.title.size() - 1);
        return;
    }
    std::string& p = s_book.pages[s_page];
    int at = keyboardLive() ? keyboardCaret() : (int)strlen(text);
    p = text + s_rest;

    while (font && !p.empty() && ((int)p.size() > Book::MAX_PAGE || !pageFits(font, p.c_str()))) {
        if (at > (int)p.size()) at = (int)p.size();
        p.erase(at > 0 ? --at : (int)p.size() - 1, 1);
    }
    s_caret = at < (int)p.size() ? at : (int)p.size();
    s_blinkUs = sysTimeUs();
}

bool bookOskFits(const unsigned short* text) {
    if (s_signing || !g_uiFont) return true;
    char page[Book::MAX_PAGE + 1];
    fontBytesFromUtf16(text, page, sizeof page, true);
    return pageFits(g_uiFont, page);
}

#if defined(PLATFORM_PC)
void bookPcTypingEnded(int by) {
    if (LceContainerScreen::s_open != &s_screen || s_signing || by == KEYBOARD_END_ESC || by == KEYBOARD_END_PAD) return;
    if (by == KEYBOARD_END_UP || by == KEYBOARD_END_DOWN)
        moveCaret(g_uiFont, s_book.pages[s_page], 0, by == KEYBOARD_END_UP ? -1 : 1);
    else if (by == KEYBOARD_END_PAGEUP) { if (s_page > 0) s_screen.turnTo(s_page - 1); }
    else s_screen.turnNext();
    s_screen.write();
}
#endif

void guiOpenBook() {
    ItemInstance* it = heldBook();
    if (!it) return;
    bookGet(*it, &s_book);
    s_editable = it->id == ITEM_WRITABLE_BOOK;
    s_signing = false;
    s_page = 0;
    if (s_book.pages.empty()) s_book.pages.push_back("");
    caretTo((int)s_book.pages[0].size());
    s_haveTex = textureLoad16("data/images/gui/book.png", &s_tex, TEX_FMT_5551);
    s_screen.openAsBlockScreen();
#if defined(PLATFORM_PC)
    if (s_editable && !touched() && !g_level.currentPlayerIdx()) s_screen.write();
#elif defined(PLATFORM_3DS)
    if (s_editable && s_book.pages.size() == 1 && s_book.pages[0].empty()) s_screen.write();
#endif
}
