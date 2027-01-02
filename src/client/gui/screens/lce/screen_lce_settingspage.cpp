
#include <cmath>
#include "platform/platform.h"
#include "gpu/gui_atlas.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/menu.h"

#include <cstdio>

#include "platform/dialog.h"
#include "platform/input.h"

namespace {

struct Row {
    unsigned char page;
    const char* label;
    const char* option;
    bool invert;
};

const Row kRows[] = {
    { LCE_SET_OPTIONS,  "View Bobbing",          "View Bobbing" },
    { LCE_SET_OPTIONS,  "Hints",                 "Hints" },
    { LCE_SET_OPTIONS,  "In-Game Tooltips",      "In-Game Tooltips" },
    { LCE_SET_OPTIONS,  "Auto Jump",             "Auto Jump" },
    { LCE_SET_OPTIONS,  "Autosave Interval",     "Autosave Interval" },
    { LCE_SET_OPTIONS,  "Difficulty",            "Difficulty" },
    { LCE_SET_OPTIONS,  "Camera",                "Third Person" },

    { LCE_SET_AUDIO,    "Music",                 "Music" },
    { LCE_SET_AUDIO,    "Sound",                 "Master" },
    { LCE_SET_AUDIO,    "Blocks",                "Blocks" },
    { LCE_SET_AUDIO,    "Hostile Mobs",          "Hostile Mobs" },
    { LCE_SET_AUDIO,    "Friendly Mobs",         "Friendly Mobs" },
    { LCE_SET_AUDIO,    "Players",               "Players" },
    { LCE_SET_AUDIO,    "Ambient",               "Ambient" },
    { LCE_SET_AUDIO,    "Weather",               "Weather" },
    { LCE_SET_AUDIO,    "Interface",             "UI" },

#if defined(PLATFORM_ANDROID)
    { LCE_SET_CONTROL,  "Split Controls",        "Split Controls" },
    { LCE_SET_CONTROL,  "Swap Jump and Sneak",   "Swap Jump and Sneak" },
    { LCE_SET_CONTROL,  "Vibrate",               "Vibrate" },
#endif
    { LCE_SET_CONTROL,  "Auto Swim",             "Auto Swim" },
    { LCE_SET_CONTROL,  "Japanese Layout",       "Japanese Layout" },
#if defined(PLATFORM_ANDROID)
    { LCE_SET_CONTROL,  "Sword Block",           "Sword Block" },
    { LCE_SET_CONTROL,  "Button Opacity",        "Button Opacity" },
    { LCE_SET_CONTROL,  "Button Size",           "Button Size" },
#endif
    { LCE_SET_CONTROL,  "Game Sensitivity",      "Sensitivity" },
    { LCE_SET_CONTROL,  "Dead Zone",             "Dead Zone" },

#if defined(PLATFORM_TV)

    { LCE_SET_GRAPHICS, "Widescreen",            "Widescreen" },
#endif
#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    { LCE_SET_GRAPHICS, "Deflicker",             "Deflicker" },
    { LCE_SET_GRAPHICS, "Fit HUD to TV",         "Fit HUD to TV" },
#endif
#if defined(PLATFORM_PS2)
    { LCE_SET_GRAPHICS, "Progressive Scan",      "Progressive Scan" },
#endif
    { LCE_SET_GRAPHICS, "Bedrock Fog",           "Bedrock Fog" },
    { LCE_SET_GRAPHICS, "Custom Skin Animation", "Custom Skin Animation" },
    { LCE_SET_GRAPHICS, "Smooth Lighting",       "Smooth Lighting" },
    { LCE_SET_GRAPHICS, "Animate Textures",      "Animate Textures" },
    { LCE_SET_GRAPHICS, "Particles",             "Particles" },
    { LCE_SET_GRAPHICS, "60 FPS",                "60 FPS" },
    { LCE_SET_GRAPHICS, "Mipmapping",            "Mipmapping" },
    { LCE_SET_GRAPHICS, "Render Clouds",         "Clouds" },
#if defined(PLATFORM_PC) || defined(PLATFORM_XBOX) || defined(PLATFORM_WII) && !defined(PLATFORM_GC)
    { LCE_SET_GRAPHICS, "Gamma",                 "Gamma" },
#endif
    { LCE_SET_GRAPHICS, "Interface Opacity",     "Interface Opacity" },
    { LCE_SET_GRAPHICS, "View Distance",         "View Distance" },
    { LCE_SET_GRAPHICS, "Leaves",                "Leaves" },
#if !(defined(PLATFORM_PC) || defined(PLATFORM_XBOX) || defined(PLATFORM_WII) && !defined(PLATFORM_GC))
    { LCE_SET_GRAPHICS, "Brightness",            "Brightness" },
#endif
    { LCE_SET_GRAPHICS, "Fog",                   "Distance Fog" },

#if defined(PLATFORM_ASKS_NAME)

    { LCE_SET_UI,       "Player Name",           0 },
#endif
    { LCE_SET_UI,       "Display HUD",           "Hide GUI", true },
    { LCE_SET_UI,       "Display Hand",          "Display Hand" },
    { LCE_SET_UI,       "Animated Character",    "Animated Character" },
    { LCE_SET_UI,       "Show FPS",              "Show FPS" },
#if !defined(PLATFORM_3DS)
    { LCE_SET_UI,       "Show Coordinates",      "Show Coordinates" },
#endif
    { LCE_SET_UI,       "Block Outline",         "Block Outline" },
#if defined(PLATFORM_3DS)
    { LCE_SET_UI,       "Mirror Touch Screen",   "Mirror Touch Screen" },
#endif
#if defined(PLATFORM_ANDROID)
    { LCE_SET_UI,       "Pocket HUD",            "Pocket HUD" },
#endif
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_TV)
    { LCE_SET_UI,       "GUI Size",              "GUI Size" },
#endif
#if SPLIT_SCREEN
    { LCE_SET_UI,       "Large Crosshair",       "Large Crosshair" },
    { LCE_SET_UI,       "Large Split Screen Crosshair", "Large Split Crosshair" },
    { LCE_SET_UI,       "Vertical Split Screen", "Vertical Split Screen" },
#endif
#if !defined(PLATFORM_3DS)
    { LCE_SET_UI,       "HUD Size",              "HUD Size" },
#endif
};
const int kRowCount = (int)(sizeof(kRows) / sizeof(kRows[0]));

UI_DIM(BAND_TOP, MENU_BIG ? 74.0f : 58.0f);
UI_DIM(BAND_BOT, MENU_BIG ? 230.0f : 248.0f);

struct Opt { int cat, row; };

Opt optFor(const Row& r) {
    Opt o = { -1, -1 };
    if (r.option) optionFind(r.option, &o.cat, &o.row);
    return o;
}

bool isToggle(const Row& r) {
    Opt o = optFor(r);
    return o.cat >= 0 && optionIsToggle(o.cat, o.row);
}

const float NAME_BOX_H = 18.0f;

float rowH(const Row& r) {
    if (!r.option) return LCE_LINE_H + NAME_BOX_H + 5.0f;
    return isToggle(r) ? LCE_SETP_ROW_H : LCE_SETP_SLIDER_H;
}

int pageFirst(int page) {
    for (int i = 0; i < kRowCount; i++)
        if (kRows[i].page == page) return i;
    return 0;
}

int pageCount(int page) {
    int n = 0;
    for (int i = 0; i < kRowCount; i++)
        if (kRows[i].page == page) n++;
    return n;
}

float rowsHeight(int first, int from, int count) {
    float h = 2.0f * LCE_SETP_PAD;
    for (int i = from; i < from + count; i++) h += rowH(kRows[first + i]);
    return h;
}

const float ARROW_STRIP = 13.0f;

bool overflows(int first, int n) { return rowsHeight(first, 0, n) > BAND_BOT - BAND_TOP; }

int rowsFitting(int first, int n, int from) {
    const float room = BAND_BOT - BAND_TOP - 2.0f * LCE_SETP_PAD
                     - (overflows(first, n) ? ARROW_STRIP : 0.0f);
    float h = 0.0f;
    int k = 0;
    for (int i = from; i < n; i++) {
        h += rowH(kRows[first + i]);
        if (h > room) break;
        k++;
    }
    return k;
}

float panelH(int first, int n) {
    if (!overflows(first, n)) return rowsHeight(first, 0, n);
    float h = 0.0f;
    for (int from = 0; from < n; from++) {
        const float w = rowsHeight(first, from, rowsFitting(first, n, from));
        if (w > h) h = w;
    }
    return h + ARROW_STRIP;
}

const char* const kDifficultyText[LCE_DIFFICULTIES] = {
    "In this mode, the player regains health over time, and there are no "
    "enemies in the environment.",
    "In this mode, enemies spawn in the environment, but will do less damage "
    "to the player than in the Normal mode.",
    "In this mode, enemies spawn in the environment and will do a standard "
    "amount of damage to the player.",
    "In this mode, enemies will spawn in the environment, and will do a great "
    "deal of damage to the player. Watch out for the Creepers too, since they "
    "are unlikely to cancel their exploding attack when you move away from "
    "them!",
};

class SettingsPageScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void SettingsPageScreen::renderContent(LceState& s) {
    if (!MENU_BIG || s.settingsPage != LCE_SET_OPTIONS) lceLogo();

    const int first = pageFirst(s.settingsPage);
    const int n = pageCount(s.settingsPage);
    const int shown = rowsFitting(first, n, s.settingsScroll);
    const bool scrolls = overflows(first, n);
    float h = panelH(first, n);
#if defined(MENU_SLIDE)

    if (inputTouchActive() && scrolls) h = rowsHeight(first, 0, rowsFitting(first, n, 0)) + ARROW_STRIP;
#endif

    const float y0 = s.settingsPage == LCE_SET_OPTIONS
                   ? LCE_SETP_OPTIONS_Y
                   : BAND_TOP + (BAND_BOT - BAND_TOP - h) * 0.5f;
    lcePanel(LCE_SETP_X, y0, LCE_SETP_W, h);

    float y = y0 + LCE_SETP_PAD;

    const float room = h - 2.0f * LCE_SETP_PAD - (scrolls ? ARROW_STRIP : 0.0f);
    const float used = rowsHeight(first, s.settingsScroll, shown) - 2.0f * LCE_SETP_PAD;
    const float spread = shown > 1 ? (room - used) / (float)(shown - 1) : 0.0f;
    const float rowX = LCE_SETP_X + LCE_SETP_INSET;
    const float rowW = LCE_SETP_W - 2.0f * LCE_SETP_INSET;
    int from = s.settingsScroll, to = s.settingsScroll + shown;
    float gap = spread;
#if defined(MENU_SLIDE)
    static float s_pos = 0.0f;
    static int s_at = -1;
    const bool slid = inputTouchActive();
    if (slid) {
        if (s_at != s.settingsScroll) s_pos = rowsHeight(first, 0, s.settingsScroll) - 2.0f * LCE_SETP_PAD;
        if (!inputTouchLast()) {
            const float top = rowsHeight(first, 0, s.settingsPageSel) - 2.0f * LCE_SETP_PAD;
            const float bot = top + rowH(kRows[first + s.settingsPageSel]);
            s_pos = fmaxf(fminf(s_pos, fmaxf(top, 0.0f)), bot - room);
        }
        inputTouchSlide(false, &s_pos, rowsHeight(first, 0, n) - 2.0f * LCE_SETP_PAD - room);
        for (s_at = 0; s_at < n - 1 && rowsHeight(first, 0, s_at + 1) - 2.0f * LCE_SETP_PAD <= s_pos + 0.5f; ) s_at++;
        s.settingsScroll = s_at;
        inputTouchClip(LCE_SETP_X, y, LCE_SETP_W, room, s_pos);
        from = 0; to = n; gap = 0.0f;
    }
#endif
    for (int i = from; i < to; i++) {
        const Row& row = kRows[first + i];
        const Opt o = optFor(row);
        const bool focused = (s.settingsPageSel == i);
#if defined(PLATFORM_ASKS_NAME)
        if (!row.option) {
            lceEditBox(rowX, y, rowW, NAME_BOX_H, row.label, g_playerName, "", focused);
            y += rowH(row) + gap;
            continue;
        }
#endif
        if (o.cat < 0) continue;
        const int v = optionIndex(o.cat, o.row);
        if (optionIsToggle(o.cat, o.row)) {
            lceCheckRow(rowX, y, row.label, row.invert ? !v : v != 0, focused);
            y += LCE_SETP_ROW_H + gap;
        } else {
            char val[24], buf[48];
            optionValueText(o.cat, o.row, val, sizeof(val));
            snprintf(buf, sizeof(buf), "%s: %s", row.label, val);
            const int steps = optionSteps(o.cat, o.row);
            lceSliderButton(rowX, y + (LCE_SETP_SLIDER_H - LA_SLIDER_TRACK_H) * 0.5f,
                            rowW, buf, steps > 1 ? (float)v / (float)(steps - 1) : 0.0f,
                            focused, true);
            y += LCE_SETP_SLIDER_H + gap;
        }
    }
#if defined(MENU_SLIDE)
    if (slid) {
        inputTouchClipEnd();
        lceScrollArrows(LCE_SETP_X + LCE_SETP_W - LCE_SETP_PAD, y0 + h - LCE_SETP_PAD - LA_SCROLL_DOWN_H,
                        s_pos > 1.0f, s_pos < rowsHeight(first, 0, n) - 2.0f * LCE_SETP_PAD - room - 1.0f);
    } else
#endif

    if (scrolls)
        lceScrollArrows(LCE_SETP_X + LCE_SETP_W - LCE_SETP_PAD,
                        y0 + h - LCE_SETP_PAD - LA_SCROLL_DOWN_H,
                        s.settingsScroll > 0, s.settingsScroll + shown < n);

    if (s.settingsPage == LCE_SET_OPTIONS) {
        const char* text = kDifficultyText[lceDifficulty() & 3];
        const float textW = LCE_SETP_DESC_W - 2.0f * LCE_SETP_DESC_PAD;
        const float bh = lceWrapCount(text, textW) * LCE_LINE_H
                       + 2.0f * LCE_SETP_DESC_PAD;

        const float top = y0 + h + 4.0f;
        lceTextPanel(LCE_SETP_DESC_X, top, LCE_SETP_DESC_W, bh);
        lceTextWrapped(LCE_SETP_DESC_X + LCE_SETP_DESC_PAD,
                       top + LCE_SETP_DESC_PAD, textW, LCE_LINE_H, text,
                       LCE_TEXT_COL);
    }

    lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
}

void SettingsPageScreen::handleInput(LceState& s, unsigned int pressed, unsigned int held) {
    (void)held;
    if (pressed & BTN_CIRCLE) { optionsCommit(); lceGoBack(s); return; }

    const int first = pageFirst(s.settingsPage);
    const int n = pageCount(s.settingsPage);
    if (pressed & BTN_UP)   s.settingsPageSel = (s.settingsPageSel + n - 1) % n;
    if (pressed & BTN_DOWN) s.settingsPageSel = (s.settingsPageSel + 1) % n;

#if defined(MENU_SLIDE)
    if (!inputTouchActive())
#endif
    {
    if (s.settingsPageSel < s.settingsScroll) s.settingsScroll = s.settingsPageSel;
    while (s.settingsPageSel >= s.settingsScroll + rowsFitting(first, n, s.settingsScroll))
        s.settingsScroll++;
    }

    const Row& row = kRows[first + s.settingsPageSel];
#if defined(PLATFORM_ASKS_NAME)
    if (!row.option && (pressed & BTN_CROSS))
        startOsk(OSK_TARGET_PLAYER, "Player Name:", g_playerName, PLAYER_NAME_MAX);
#endif
    const Opt o = optFor(row);
    if (o.cat < 0) return;
    const int v = optionIndex(o.cat, o.row);
    const int dir = (pressed & BTN_RIGHT) ? 1 : (pressed & BTN_LEFT) ? -1 : 0;
    if (optionIsToggle(o.cat, o.row)) {

        if (dir || (pressed & BTN_CROSS)) optionSetIndex(o.cat, o.row, !v);
    } else if (dir) {
        optionSetIndex(o.cat, o.row, v + dir);
    }
}

SettingsPageScreen s_screen;

}

LceScreen& lceSettingsPageScreen() { return s_screen; }
