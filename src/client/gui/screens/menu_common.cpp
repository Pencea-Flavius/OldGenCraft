
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif
#include "render/render_manager.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "net/net_game.h"
#include "world/level/level.h"
#include "platform/sys.h"
#include "world/item/item_instance.h"
#include "platform/audio/sound.h"
#include "client/gui/ui_large.h"
#include "client/gui/screens/skin_page.h"
#include "platform/input.h"
#include "platform/dialog.h"
#include "net/socket.h"
#if defined(PLATFORM_PSP)
#include "client/gui/screens/lce/lce_widgets.h"
#endif
#include "client/player/player.h"
#include <cstdio>
#include <cstring>
#include <cmath>

#include "client/gui/screens/menu.h"
#include "client/gui/screens/control_scheme.h"
#include "client/gui/screens/panorama.h"
#include "client/gui/hud.h"
#include "client/gui/screens/screen.h"
#include "client/renderer/render.h"
#include "gpu/button_icons.h"
#include "world/level/tile/entity/sign_tile_entity.h"

unsigned int g_heldButtons = 0;
PLAYER_STATE(g_heldButtons)

unsigned int menuSelectionSig(const MenuState& s) {
    unsigned int h = 2166136261u;
    const int fields[] = {
        (int)s.screen, s.worldSelected,
    };
    for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
        h = (h ^ (unsigned int)fields[i]) * 16777619u;
    h = (h ^ optionsValueSig()) * 16777619u;
    h = (h ^ lceSelectionSig()) * 16777619u;
    return (h ^ skinPageSig()) * 16777619u;
}

void drawRect(float x, float y, float w, float h, unsigned int color) {
    guiFill(x, y, w, h, color);
}

void drawDirtBackground(MenuState& s, float y, float h, float uOffset, unsigned int tint) {
    if (!s.haveBg) return;
    if (h < 0.0f) h = VH * UI_SCALE - y;
    textureBind(&s.dirtBg);
    g_renderer.StateSetTextureWrap(false);
    float tileScale = (float)s.dirtBg.realW / (32.0f * UI_SCALE);
    spriteDraw(&s.dirtBg, 0.0f, y, VW * UI_SCALE, h,
               uOffset * tileScale, 0.0f, (VW * UI_SCALE) * tileScale, h * tileScale, tint);
    g_renderer.StateSetTextureWrap(true);
}

int holdChargeUpdate(HoldCharge& c, int slotKey, int count, bool crossHeld) {
    const int MIN_CHARGE_MS = 200;
    if (crossHeld && count > 0) {
        unsigned int now = sysTimeUs();
        if (c.key != slotKey) { c.key = slotKey; c.start = now; }
        int heldMs = (int)((now - c.start) / 1000);
        float share = (heldMs - MIN_CHARGE_MS) / (700.0f + 10.0f * count);
        c.share = share < 0.0f ? 0.0f : (share > 1.0f ? 1.0f : share);
        if (count > 1 && c.share >= 1.0f) { c.reset(); return count; }
        return 0;
    }
    if (c.key == slotKey && count > 0) {
        int heldMs = (int)((sysTimeUs() - c.start) / 1000);
        int want = (int)(count * c.share);
        if (want < 1 || heldMs < MIN_CHARGE_MS) want = 1;
        c.reset();
        return want;
    }
    c.reset();
    return 0;
}

#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#if defined(PLATFORM_ANDROID)
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#endif

void drawNinePatch(MenuState& s, float sx, float sy, float sw, float sh, float corner,
                   float gx, float gy, float gw, float gh, float destCorner,
                   unsigned int tint, Texture* tex) {
    if (!tex) tex = s.haveGui ? &s.guiAtlas : nullptr;
    if (!tex) {
        drawRect(gx * UI_SCALE, gy * UI_SCALE, gw * UI_SCALE, gh * UI_SCALE, 0xFF444444u);
        return;
    }

    const float c = corner, S = UI_SCALE;
    const float dc = (destCorner < 0.0f) ? corner : destCorner;
    const float X0 = floorf(gx * S + 0.5f),        Y0 = floorf(gy * S + 0.5f);
    const float X1 = floorf((gx + gw) * S + 0.5f), Y1 = floorf((gy + gh) * S + 0.5f);
    const float dcp = floorf(dc * S + 0.5f);
    const float xs[4] = { X0, X0 + dcp, X1 - dcp, X1 };
    const float ys[4] = { Y0, Y0 + dcp, Y1 - dcp, Y1 };
    const float us[4] = { 0, c, sw - c, sw };
    const float vs[4] = { 0, c, sh - c, sh };
    textureBind(tex);
    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i) {
            float dw = xs[i + 1] - xs[i], dh = ys[j + 1] - ys[j];
            if (dw <= 0 || dh <= 0) continue;
            spriteDraw(tex, xs[i], ys[j], dw, dh,
                       sx + us[i], sy + vs[j], us[i + 1] - us[i], vs[j + 1] - vs[j], tint);
        }
}

void fontDrawTextClipped(const Font* font, float x, float y, const char* text,
                         unsigned int color, float scale, float maxWidthRaw) {
    if (fontTextWidth(font, text) <= maxWidthRaw) {
        fontDrawTextShadow(font, x, y, text, color, scale);
        return;
    }
    char base[68];
    int len = (int)strlen(text);
    if (len > 64) len = 64;
    memcpy(base, text, len);
    base[len] = '\0';

    char out[72];
    while (len > 0) {
        base[len] = '\0';
        snprintf(out, sizeof(out), "%s...", base);
        if (fontTextWidth(font, out) <= maxWidthRaw) {
            fontDrawTextShadow(font, x, y, out, color, scale);
            return;
        }
        len--;
    }
    fontDrawTextShadow(font, x, y, "...", color, scale);
}

void fontDrawTextWrapped(const Font* font, float x, float y, const char* text,
                         unsigned int color, float scale, float maxWidthRaw, bool shadow) {
    float lineH = font->lineHeight * scale;
    char line[96]; line[0] = '\0';
    char word[64];
    const char* p = text;
    while (*p) {
        while (*p == ' ') p++;
        int wl = 0;
        while (*p && *p != ' ' && wl < 63) word[wl++] = *p++;
        word[wl] = '\0';
        if (wl == 0) break;

        char trial[96];
        if (line[0]) snprintf(trial, sizeof(trial), "%s %s", line, word);
        else         snprintf(trial, sizeof(trial), "%s", word);

        if (!line[0] || fontTextWidth(font, trial) <= maxWidthRaw) {
            snprintf(line, sizeof(line), "%s", trial);
        } else {
            if (shadow) fontDrawTextShadow(font, x, y, line, color, scale);
            else        fontDrawText(font, x, y, line, color, scale);
            y += lineH;
            snprintf(line, sizeof(line), "%s", word);
        }
    }
    if (line[0]) {
        if (shadow) fontDrawTextShadow(font, x, y, line, color, scale);
        else        fontDrawText(font, x, y, line, color, scale);
    }
}

static const unsigned short kFontExtra[48] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF,
    0x00EE, 0x00EC, 0x00C4, 0x00C5, 0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9,
    0x00FF, 0x00D6, 0x00DC, 0x00F8, 0x00A3, 0x00D8, 0x00D7, 0x0192, 0x00E1, 0x00ED, 0x00F3, 0x00FA,
    0x00F1, 0x00D1, 0x00AA, 0x00BA, 0x00BF, 0x00AE, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB,
};
static int fontByteFor(unsigned short c) {
    if (c >= 0x20 && c < 0x7F) return c;
    for (int i = 0; i < 48; i++) if (kFontExtra[i] == c) return 0x80 + i;
    return 0;
}

void fontBytesFromUtf16(const unsigned short* in, char* out, int cap, bool lines) {
    int n = 0;
    for (; *in && n < cap - 1; in++)
        if (*in == '\n' && lines) out[n++] = '\n';
        else if (int b = fontByteFor(*in)) out[n++] = (char)b;
    out[n] = 0;
}
static void utf16FromFontBytes(const char* in, unsigned short* out, int cap) {
    int n = 0;
    for (; *in && n < cap - 1; in++) {
        const unsigned char b = (unsigned char)*in;
        out[n++] = (b >= 0x80 && b < 0xB0) ? kFontExtra[b - 0x80] : b;
    }
    out[n] = 0;
}

extern Level g_level;
static bool oskActive = false;
static int s_oskPlayer = 0;
static int oskTarget = 0;

static SignTileEntity* g_oskSign = 0;
static int g_oskSignLine = 0;

static bool renameWindow() { return oskTarget == OSK_TARGET_GUEST || (oskTarget == OSK_TARGET_ANVIL && g_level.localCount() > 1); }
bool (*keyboardFits)(const unsigned short* text) = 0;
void startOsk(int target, const char* desc, const char* intext, int maxLen, int caret) {
    if (oskActive) return;
    oskTarget = target;

    unsigned short title[128], text[KEYBOARD_MAX + 1];
    memset(title, 0, sizeof(title));
    memset(text, 0, sizeof(text));
    ItemInstance::utf8ToUtf16(desc, title, 127);

    if (target == OSK_TARGET_ANVIL) ItemInstance::utf8ToUtf16(intext, text, 127);
    else                            utf16FromFontBytes(intext, text, KEYBOARD_MAX + 1);

#if defined(PLATFORM_PC)
    const bool inPlace = !renameWindow();
    g_pcKeyboardKind = target == OSK_TARGET_SIGN ? KEYBOARD_LINES
                     : target == OSK_TARGET_BOOK && maxLen > 64 ? KEYBOARD_PAGE : KEYBOARD_FIELD;
#else
    const bool inPlace = target == OSK_TARGET_SIGN || target == OSK_TARGET_BOOK
#if defined(PLATFORM_3DS)
                         || target == OSK_TARGET_RENAME
#endif
                         ;
#endif
    keyboardFits = target == OSK_TARGET_BOOK ? bookOskFits : 0;
#if defined(PLATFORM_3DS)
    g_keyboardMore = target == OSK_TARGET_SIGN && g_oskSignLine < SignTileEntity::NUM_LINES - 1;
#endif
    if (!keyboardOpen(title, text, maxLen, inPlace, caret)) return;
    oskActive = true;
    s_oskPlayer = g_level.currentPlayerIdx();

    g_renderer.SuspendForDialog();
}

void signStartEdit(SignTileEntity* ste) {
    if (!ste) return;
    g_signEditing = ste;
    signEditRemember(ste->x, ste->y, ste->z);
    ste->selectedLine = 0;
#if defined(PLATFORM_PC) || defined(PLATFORM_3DS)
    signEditLine(0);
#endif
}

void signOskForget() { g_oskSign = 0; }

void signEditLine(int line) {
    SignTileEntity* ste = signEditLive();
    if (!ste || line < 0 || line >= SignTileEntity::NUM_LINES) return;
    g_oskSign = ste;
    g_oskSignLine = line;
    char desc[16];
    snprintf(desc, sizeof(desc), "Sign line %d:", line + 1);
    startOsk(OSK_TARGET_SIGN, desc, g_oskSign->messages[line].c_str(),
             SignTileEntity::MAX_LINE_LENGTH);
}

extern bool g_worldBuilt;
bool menuOskUp() { return oskActive && g_level.currentPlayerIdx() == s_oskPlayer; }
int  menuOskPlayer() { return oskActive ? s_oskPlayer : -1; }

static void oskTextOut(MenuState& s, const unsigned short* typed) {
    char text[KEYBOARD_MAX + 1];
    switch (oskTarget) {
        case OSK_TARGET_SIGN:
            fontBytesFromUtf16(typed, text, SignTileEntity::MAX_LINE_LENGTH + 1);

            if (SignTileEntity* ste = signEditLive()) ste->messages[g_oskSignLine] = text;
            break;
        case OSK_TARGET_BOOK:
            fontBytesFromUtf16(typed, text, sizeof text, true);
            bookOskDone(text, s.haveFont ? &s.font : 0);
            break;
        case OSK_TARGET_ANVIL: {
            unsigned short name[ItemInstance::MAX_NAME + 1];
            int n = 0;
            for (; n < ItemInstance::MAX_NAME && typed[n]; n++) name[n] = typed[n];
            name[n] = 0;
            anvilOskDone(name);
            break;
        }
#if defined(PLATFORM_ASKS_NAME)
        case OSK_TARGET_PLAYER:
            fontBytesFromUtf16(typed, text, PLAYER_NAME_MAX + 1);
            playerNameSet(text);
            break;
#endif
#if MAX_LOCAL_PLAYERS > 1
        case OSK_TARGET_GUEST:
            fontBytesFromUtf16(typed, text, PLAYER_NAME_MAX + 1);
            guestNameSet(text);
            break;
#endif

        case OSK_TARGET_RENAME:
        case OSK_TARGET_WORLD_NAME: fontBytesFromUtf16(typed, s.newWorldName, sizeof s.newWorldName); break;
        case OSK_TARGET_WORLD_SEED: fontBytesFromUtf16(typed, s.newWorldSeed, sizeof s.newWorldSeed); break;
    }
}

static void drawGameBehindOsk(MenuState& s) {
    if (keyboardLive()) oskTextOut(s, keyboardLive());

    extern bool g_photoPending;
    const bool photo = g_photoPending;
    g_photoPending = false;
#if MAX_LOCAL_PLAYERS > 1

    extern bool splitDrawAll(MenuState& s);
    if (!splitDrawAll(s))
#endif
    gameRender(s);
    g_photoPending = photo;
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);
    if (renameWindow()) return;
    guiLargeUpdate();
    if (Screen* over = overlayScreen()) over->render(s);
}

#if defined(PLATFORM_PSP)

bool menuWifiUpdate(MenuState& s, unsigned int pressed) {
    enum { ALL = 10, SHOWN = 4 };
    static bool up = false, again = false;
    static char names[ALL][40];
    static int ids[ALL], n, sel, last = 0;
    if (!net::sockAsks()) { if (net::sockState()) again = false; return false; }
    if (!up) {
        if (s.screen == SCREEN_GAME && (!g_worldBuilt || gameSettling() || gameProgressScreenUp())) return false;
        up = true;
        n = sel = 0;
        for (int id = 1; id <= ALL; id++) if (net::sockConnection(id, names[n], sizeof names[n])) { if (id == last) sel = n; ids[n++] = id; }
        g_renderer.SuspendForDialog();
        pressed = 0;
    }
    if (pressed & BTN_UP)   sel = (sel + n) % (n + 1);
    if (pressed & BTN_DOWN) sel = (sel + 1) % (n + 1);
    const bool done = (pressed & (BTN_CROSS | BTN_CIRCLE)) != 0;
    if (pressed & (BTN_UP | BTN_DOWN)) uiSound(UI_SFX_FOCUS);
    if (done) uiSound(UI_SFX_PRESS);

    const bool inGame = s.screen == SCREEN_GAME && g_worldBuilt;
    g_renderer.DialogBegin(inGame ? g_clearColorNow : 0xFF000000u);
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);
    textureBindLastBoundReset();
    if (inGame) drawGameBehindOsk(s);
    else if (Screen* cur = menuScreen(s.screen)) cur->render(s);
    const int rows = n < SHOWN ? n : SHOWN;
    int top = sel - rows + 1;
    if (top < 0) top = 0;
    if (top > n - rows) top = n - rows;
    const char* row[SHOWN + 1];
    for (int i = 0; i < rows; i++) row[i] = names[top + i];
    row[rows] = "Cancel";
    char ask[64];
    int o = snprintf(ask, sizeof ask, again ? "Could not connect. Try again" : "Choose a connection");
    if (n > SHOWN && sel < n) snprintf(ask + o, sizeof ask - o, " (%d/%d):", sel + 1, n);
    else                      snprintf(ask + o, sizeof ask - o, ":");
    lceMessageBox("Wi-Fi", net::sockSwitchOff() ? net::sockOff()
                         : !n ? "No connection is saved on this PSP. Add one in Settings > Network Settings."
                         : ask,
                  row, rows + 1, sel == n ? rows : sel - top);

    lceScrollArrows(LCE_BTN_X + LCE_BTN_W, (LCE_SCREEN_H - 2.0f * (LCE_MSG_PAD + LCE_LINE_H) - 12.0f - (rows + 1) * LCE_BTN_STEP) * 0.5f + LCE_MSG_PAD,
                    top > 0, top + rows < n);
    g_renderer.DialogEnd();
    g_renderer.DialogPresent();
    if (done) {
        up = false;
        g_renderer.ResumeFromDialog();
        textureBindLastBoundReset();
        const int id = (pressed & BTN_CIRCLE) || sel == n ? 0 : ids[sel];
        if (id) last = id;
        again = id != 0;
        net::sockChoose(id);
    }
    return true;
}
#endif

bool menuOskUpdate(MenuState& s) {
    if (!oskActive || g_level.currentPlayerIdx() != s_oskPlayer) return false;

    int status = keyboardStatus();

    if (status == KEYBOARD_CLOSED) {
        const unsigned short* oskOutText = keyboardResult();

        oskActive = false;
        g_renderer.ResumeFromDialog();

        textureBindLastBoundReset();

        oskTextOut(s, oskOutText);
        g_oskSign = 0;
#if SPLIT_SCREEN
        if (oskTarget == OSK_TARGET_GUEST) {
            if (keyboardGaveUp()) playerJoinCancel();
            else { optionsSaveLater(); playerJoinSay(true); }
        }
#endif
#if defined(PLATFORM_PC)
        const int by = keyboardEndedBy();
        if (by == KEYBOARD_END_CLICK) return false;
        if (oskTarget == OSK_TARGET_BOOK) bookPcTypingEnded(by);
        if (oskTarget == OSK_TARGET_SIGN)
            if (SignTileEntity* ste = by == KEYBOARD_END_PAD ? 0 : signEditLive()) {
                if (by == KEYBOARD_END_ESC) { ste->selectedLine = -1; signStopEdit(); }
                else {
                    ste->selectedLine = by >= KEYBOARD_END_LINE0 ? by - KEYBOARD_END_LINE0 : (g_oskSignLine + (by == KEYBOARD_END_UP ? 3 : 1)) & 3;
                    signEditLine(ste->selectedLine);
                }
            }
#elif defined(PLATFORM_3DS)
        if (oskTarget == OSK_TARGET_SIGN && g_keyboardMore)
            if (SignTileEntity* ste = signEditLive()) signEditLine(ste->selectedLine = g_oskSignLine + 1);
#endif
        return true;
    }

    const bool inGame = s.screen == SCREEN_GAME && g_worldBuilt;
    g_renderer.DialogBegin(inGame ? g_clearColorNow : 0xFF000000u);
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);

    textureBindLastBoundReset();
    if (inGame) drawGameBehindOsk(s);
#if defined(PLATFORM_PC) || defined(PLATFORM_3DS)
    else if (Screen* cur = menuScreen(s.screen)) { if (keyboardLive()) oskTextOut(s, keyboardLive()); cur->render(s); }
#endif
    else if (!panoramaRender()) drawDirtBackground(s);
    g_renderer.DialogEnd();
#if !defined(PLATFORM_3DS)
    keyboardStep(status);
#endif
#if !defined(PLATFORM_PSP) && !defined(PLATFORM_ANDROID) && !defined(PLATFORM_3DS)
    extern ButtonHint keyboardCancelHint();
#if defined(PLATFORM_PC)
    if (keyboardOnPad())
#endif
    {
    const ButtonHint keys[] = { menuFaceHint(true, "Type"), keyboardCancelHint() };
    buttonHintsDraw(s, keys, 2);
    }
#endif
    g_renderer.DialogPresent();
#if defined(PLATFORM_3DS)

    keyboardStep(status);
#endif
    return true;
}

Texture g_btnIcons;
bool    g_btnIconsHave = false;

void drawNameTag(MenuState& s, float centreX, float y, const char* name, float scale) {
    if (!s.haveFont || !name || !name[0]) return;

    const float half = (float)(fontTextWidth(&s.font, name) / 2) * scale;
    drawRect(centreX - half - scale, y - scale, (half + scale) * 2.0f, 9.0f * scale,
             0x40000000u);
    fontDrawText(&s.font, centreX - half, y, name, 0xFFFFFFFFu, scale);
}

#if defined(PLATFORM_ANDROID)

static void touchHintsDraw(MenuState& s, const ButtonHint* hints, int n) {
    int spareX, spareY;
    g_renderer.UiSpare(&spareX, &spareY);
    g_renderer.UiShift(spareX > 10 ? -(spareX - 10) : 0, spareY);
    for (int i = 0; i < n; i++) {
        const char* t = hints[i].label;
        const unsigned int b = hints[i].btn;
        if (!b || hints[i].icon == BTN_ICON_DPAD || (b & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT))) continue;
        if (!strcmp(t, "Select") || (g_craftOpen && b != menuFaceSwap(BTN_CIRCLE))) continue;
        if (inputTouchPointer() && (!strncmp(t, "Take", 4) || !strncmp(t, "Place", 5) || !strcmp(t, "Swap") || !strncmp(t, "Drop", 4) ||
                                    (b == BTN_TRIANGLE && (!strncmp(t, "Quick", 5) || !strcmp(t, "Move Fuel"))))) continue;
        if (!strcmp(t, "Save Options")) continue;
        if (skinPageIsOpen() && (b & (BTN_LTRIGGER | BTN_RTRIGGER))) continue;

        const bool second = i > 0 && !hints[i - 1].label[0] && (hints[i - 1].btn & BTN_LTRIGGER);
        static const struct { const char* label; int art; } kArt[] = {
            { "Back", 0 }, { "Exit", 0 }, { "Cancel", 0 }, { "Previous Page", 1 }, { "Next Page", 2 }, { "Continue", 2 },
            { "Done", 3 }, { "Sign and Close", 3 }, { "What's This?", 4 }, { "Show Description", 4 }, { "Hide Description", 4 },
            { "Write", 5 }, { "Type", 5 }, { "Sign", 6 }, { "Title", 6 }, { "Clear Quick Select", 7 },
            { "Favourite", 12 }, { "Unfavourite", 13 }, { "Sneak", 14 }, { "Attack", 14 }, { "Walk", 14 },
            { "Equip", 15 }, { "Dye", 16 }, { "Repair", 17 } };
        int art = second ? 2 : (b & BTN_LTRIGGER) ? 1 : 3;
        for (const auto& k : kArt) if (!strcmp(k.label, t)) art = k.art;
        inputTouchIcon(art, b);
    }
    (void)s;
    g_renderer.UiShift(0, 0);
}
#endif

void buttonHintsDraw(MenuState& s, const ButtonHint* hints, int n, float y, float scale) {
    if (!g_btnIconsHave || !s.haveFont) return;
    const MenuBig small(false);
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) { touchHintsDraw(s, hints, n); return; }
#endif

#if defined(PLATFORM_3DS)

    static float up = 0;
    if (up == 0 && ctrItemsOn()) {
        int cut = 0, words = 0;
        while (cut < n && words < 2) if (hints[cut++].label[0]) words++;
        up = 18; buttonHintsDraw(s, hints, cut, y, scale);
        up = 0.01f; if (cut < n) buttonHintsDraw(s, hints + cut, n - cut, y, scale);
        up = 0;
        return;
    }

    float rowW = 0;
    for (int i = 0; i < n; i++)
        rowW += buttonIconRect(hints[i].icon, false).w + 3 + (hints[i].label[0] ? fontTextWidth(&s.font, hints[i].label) + (i + 1 < n ? 10 : 0) : 0);
    const float k = rowW > 396 ? 396 / rowW : 1;
    y = 0; scale = 1;
    struct Row { CtrPlace was; ~Row() { ctrUi(was.screen, was.x, was.y, was.k); } }
        row = { ctrUi(CTR_TOP, floorf((400 - rowW * k) / 2) - 6 * k, floorf(240 - 17 * k - up), k) };
    if (ctrMenuOn()) drawRect(-400, -3, 1200, 40, 0x60000000u);
#endif
    const float BASE_H = 15.0f;
    const float MID    = (BASE_H - 1.0f) * 0.5f;

    const float TEXT_TOP = floorf(MID - 3.0f + 0.5f);

    int spareX, spareY;
    g_renderer.UiSpare(&spareX, &spareY);
    float gap = 10.0f;
#if MAX_LOCAL_PLAYERS > 1

    if (spareX < 0) {
        const float right = 472.0f + spareX + g_renderer.UiEdge(spareX, 10);
        float w = 6.0f, words = 0.0f;
        for (int i = 0; i < n; i++) {
            w += (buttonIconRect(hints[i].icon, false).w + 3.0f) * scale;
            if (hints[i].label[0]) { w += (fontTextWidth(&s.font, hints[i].label) + 10.0f) * scale; words++; }
        }
        w -= 10.0f * scale;
        if (w > right) { gap = 5.0f; w -= 5.0f * scale * (words - 1.0f); }
        if (w > right) {
            int cut = 0, k = 0;
            while (cut < n && k < 3) if (hints[cut++].label[0]) k++;
            if (cut < n) {
                buttonHintsDraw(s, hints, cut, y - 18.0f * scale, scale);
                buttonHintsDraw(s, hints + cut, n - cut, y, scale);
                return;
            }
        }
    }
#endif
    g_renderer.UiShift(-g_renderer.UiEdge(spareX, 10), g_renderer.UiEdge(spareY, 8));
    float x = 6.0f;
    for (int i = 0; i < n; i++) {

        const bool held = (g_heldButtons & hints[i].btn) != 0;
        const ButtonIconRect r = buttonIconRect(hints[i].icon, held);
        const float iconTop = floorf(MID - (r.h - 1.0f) * 0.5f + 0.5f);
        buttonIconDraw(hints[i].icon, x, y + iconTop * scale, held, scale,
                       0xC8FFFFFFu);
#if defined(PLATFORM_ANDROID)

        inputTouchHint(x, y - 3.0f, r.w * scale + (hints[i].label[0] ? 3.0f + fontTextWidth(&s.font, hints[i].label) : 0.0f) * scale,
                       (BASE_H + 6.0f) * scale, hints[i].btn);
#endif
        x += r.w * scale + 3.0f * scale;
        if (hints[i].label[0]) {
            fontDrawTextShadow(&s.font, x, y + TEXT_TOP * scale,
                               hints[i].label, 0xFFE0E0E0u, scale);
            x += fontTextWidth(&s.font, hints[i].label) * scale + gap * scale;
        }
    }
    g_renderer.UiShift(0, 0);
}

ButtonHint menuFaceHint(bool confirm, const char* label) {

    const bool circle = confirm ? (g_japaneseLayout != 0) : (g_japaneseLayout == 0);
    return (ButtonHint){ circle ? BTN_ICON_CIRCLE : BTN_ICON_CROSS,
                         circle ? BTN_CIRCLE : BTN_CROSS, label };
}

ButtonIcon menuShoulderIcon(bool right) {
    if (controlSchemeIsPadLayout()) return right ? BTN_ICON_R1 : BTN_ICON_L1;
    return right ? BTN_ICON_R : BTN_ICON_L;
}

void menuHintsDraw(MenuState& s) {
    ButtonHint hints[8];
    int n = 0;

#if defined(PLATFORM_ANDROID)
    if (g_touchEdit) return;
#endif
    if (controlsPageIsOpen()) {
        if (controlsPageEditing()) {
            hints[n++] = (ButtonHint){ BTN_ICON_UP,    BTN_UP,       "" };
            hints[n++] = (ButtonHint){ BTN_ICON_DOWN,  BTN_DOWN,     "Place" };
            hints[n++] = (ButtonHint){ menuShoulderIcon(false), BTN_LTRIGGER, "" };
            hints[n++] = (ButtonHint){ menuShoulderIcon(true),  BTN_RTRIGGER, "Anchor" };
            hints[n++] = menuFaceHint(true, "Step");
            buttonHintsDraw(s, hints, n);
            return;
        }
        hints[n++] = (ButtonHint){ BTN_ICON_UP,     BTN_UP,     "" };
        hints[n++] = (ButtonHint){ BTN_ICON_DOWN,   BTN_DOWN,   "Move" };
        hints[n++] = (ButtonHint){ BTN_ICON_LEFT,   BTN_LEFT,   "" };
        hints[n++] = (ButtonHint){ BTN_ICON_RIGHT,  BTN_RIGHT,  "Change" };
        hints[n++] = menuFaceHint(true, "Select");
        hints[n++] = menuFaceHint(false, "Back");
        buttonHintsDraw(s, hints, n);
        return;
    }
    if (skinPageIsOpen()) {
        hints[n++] = (ButtonHint){ menuShoulderIcon(false), BTN_LTRIGGER, "" };
        hints[n++] = (ButtonHint){ menuShoulderIcon(true),  BTN_RTRIGGER, "Pack" };
#if !defined(PLATFORM_3DS)
        hints[n++] = (ButtonHint){ BTN_ICON_LEFT,  BTN_LEFT,  "" };
        hints[n++] = (ButtonHint){ BTN_ICON_RIGHT, BTN_RIGHT, "Navigate" };
#endif
        hints[n++] = menuFaceHint(true, "Select");
        hints[n++] = menuFaceHint(false, "Back");
        if (const char* fav = skinPageTriangleLabel())
            hints[n++] = (ButtonHint){ BTN_ICON_TRIANGLE, BTN_TRIANGLE, fav };

        hints[n++] = (ButtonHint){ BTN_ICON_SQUARE, BTN_SQUARE, skinPagePoseLabel() };
        buttonHintsDraw(s, hints, n);
        return;
    }

}

#include "world/level/tile/tile_gui_hooks.h"
#include "world/item/crafting/recipe.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
extern Level g_level;
#include "client/gui/hud.h"
#include "world/item/record_item.h"

void guiOpenSignEditor(SignTileEntity* te) { if (te) { signStartEdit(te); uiSound(UI_SFX_PRESS); } }
void guiOpenFurnace(FurnaceTileEntity* te) { if (te) { lceFurnaceOpen(te); if (g_netClient) netOpened(te); uiSound(UI_SFX_PRESS); } }
void guiOpenContainer(Container* c)        { if (c) { lceChestOpen(c); if (g_netClient) netOpened(c); uiSound(UI_SFX_PRESS); } }
void guiOpenCrafting(int x, int y, int z) { craftOpen(Recipe::SIZE_3X3); craftAtTable(x, y, z); uiSound(UI_SFX_PRESS); }
void guiChatMessage(const char* msg) { hudChatMessage(msg); }

void guiPlayRecord(int disc, int x, int y, int z) {
    soundPlayRecord(disc, (float)x, (float)y, (float)z);
    if (g_netHost) {
        char name[16];
        snprintf(name, sizeof name, "records.%d", disc);
        netSound((float)x, (float)y, (float)z, name, disc < 0 ? 15 : 4, 1);
    }
    if (disc >= 0) hudSetNowPlaying(recordName((short)(ITEM_RECORD_13 + disc)));
}
