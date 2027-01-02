
#include "world/level/local_players.h"
#include <algorithm>
#include "render/render_manager.h"
#include "platform/input.h"
#include "platform/time.h"

#include "client/player/player.h"
#include "client/gui/screens/screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/lce/lce_assets.h"
#include "gpu/gui_atlas.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "client/gui/hud.h"
#include "platform/audio/sound.h"
#include "world/level/level.h"
#include "net/net_game.h"
#include "world/level/game_options.h"
#include "world/level/dimension.h"
#include "world/level/weather.h"
#include "world/level/world.h"
#include "client/gamemode/gamemode.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"

extern Level g_level;
const char* playerShownName(int slot);

bool g_gameInfoOpen = false;
PLAYER_STATE(g_gameInfoOpen)

namespace {

enum Page { PAGE_INFO, PAGE_PLAYER, PAGE_HOST };

const float PANEL_X = 112.0f, PANEL_W = 255.0f;
const float BUTTON_Y = 50.0f;
const float PANEL_Y = 74.0f;
const float PANEL_H = 154.0f;

#if defined(PLATFORM_3DS)
const float PANEL_CLEAR = 0.7f;
#else
const float PANEL_CLEAR = 0.5f;
#endif
const float PANEL_FADE_S = 20.0f / 30.0f;
float s_panelA = PANEL_CLEAR, s_panelAt = 0.0f;
PLAYER_STATE(s_panelA) PLAYER_STATE(s_panelAt)

unsigned int panelTint(bool solid) {
    const float now = nowSeconds(), step = (now - s_panelAt) * (1.0f - PANEL_CLEAR) / PANEL_FADE_S;
    s_panelAt = now;
    s_panelA = solid ? fminf(s_panelA + step, 1.0f) : fmaxf(s_panelA - step, PANEL_CLEAR);
    return ((unsigned int)(s_panelA * 255.0f) << 24) | 0x00FFFFFFu;
}

Page s_page = PAGE_INFO;
PLAYER_STATE(s_page)
int  s_sel = 0;

PLAYER_STATE(s_sel)
int  s_who = 0;
PLAYER_STATE(s_who)
bool guest() { return g_netClient || g_level.currentPlayerIdx() > 0; }

enum HostKind { H_OPTION, H_RULE, H_RULE_OFF, H_DAY, H_NIGHT, H_DIFFICULTY, H_MODE, H_SPAWN, H_WEATHER };
struct HostRow { const char* label; HostKind kind; int bit; };
const HostRow kHost[] = {
    { "Fire Spreads",          H_OPTION, HOST_FIRE_SPREADS },
    { "TNT Explodes",          H_OPTION, HOST_TNT },
    { "Daylight Cycle",        H_RULE, RULE_DAYLIGHT_CYCLE },
    { "Keep Inventory",        H_RULE, RULE_KEEP_INVENTORY },
    { "Mob Spawning",          H_RULE, RULE_MOB_SPAWNING },
    { "Mob Griefing",          H_RULE, RULE_MOB_GRIEFING },
    { "Set Day",               H_DAY, 0 },
    { "Set Night",             H_NIGHT, 0 },
    { "Difficulty",            H_DIFFICULTY, 0 },
    { "Game Mode",             H_MODE, 0 },
    { "Set World Spawn Point", H_SPAWN, 0 },
    { "Weather",               H_WEATHER, 0 },
    { "Weather Cycle",         H_RULE_OFF, RULE_WEATHER_FIXED },
    { "Mob Loot",              H_RULE, RULE_MOB_LOOT },
    { "Tile Drops",            H_RULE, RULE_TILE_DROPS },
    { "Natural Regeneration",  H_RULE, RULE_NATURAL_REGEN },
};
const int HOST_ROWS = (int)(sizeof(kHost) / sizeof(kHost[0]));
int   s_host[HOST_ROWS];
float s_hostPos = 0.0f;
PLAYER_STATE(s_hostPos)

const float HOST_W = 200.0f, HOST_H = 200.0f, HOST_Y = 28.0f, HOST_PAD = 8.0f;
const float HOST_ARROWS = 13.0f;
const float HOST_ROOM = HOST_H - 2.0f * HOST_PAD - HOST_ARROWS;
const float HOST_CAPTION = 12.0f;

bool hostIsTick(int i) { return kHost[i].kind <= H_RULE_OFF; }
bool hostIsButton(int i) { return kHost[i].kind == H_DAY || kHost[i].kind == H_NIGHT || kHost[i].kind == H_SPAWN; }
int hostSteps(int i) { return kHost[i].kind == H_DIFFICULTY ? 4 : kHost[i].kind == H_WEATHER ? 3 : 2; }
float hostRowH(int i) {
    return hostIsTick(i) ? LCE_CHECK_H : hostIsButton(i) ? LCE_BTN_H
         : LA_SLIDER_TRACK_H + 3.0f + (kHost[i].kind == H_WEATHER ? HOST_CAPTION : 0.0f);
}
float hostTop(int i) {
    float y = 0.0f;
    while (i-- > 0) y += hostRowH(i);
    return y;
}

bool hostEnabled(int i) {
    if (hostIsTick(i) || kHost[i].kind == H_DIFFICULTY) return true;
    return gameOption(HOST_PRIVILEGES);
}

enum PlayerRow { ROW_BUILD, ROW_DOORS, ROW_CONTAINERS, ROW_ATTACK_PLAYERS, ROW_ATTACK_ANIMALS, ROW_INVISIBLE, ROW_FLY, ROW_HUNGER, ROW_KICK, ROWS };
bool s_tick[ROW_KICK];
PLAYER_STATE(s_tick)
bool remote() { return g_netHost && s_who > 0; }
typedef Player Pl;

int rowBit(int row, bool* off) {
    *off = row == ROW_BUILD || row == ROW_ATTACK_PLAYERS || row == ROW_ATTACK_ANIMALS;
    switch (row) {
        case ROW_BUILD:          return Pl::ePlayerGamePrivilege_CannotMine;
        case ROW_DOORS:          return Pl::ePlayerGamePrivilege_CanUseDoorsAndSwitches;
        case ROW_CONTAINERS:     return Pl::ePlayerGamePrivilege_CanUseContainers;
        case ROW_ATTACK_PLAYERS: return Pl::ePlayerGamePrivilege_CannotAttackPlayers;
        case ROW_ATTACK_ANIMALS: return Pl::ePlayerGamePrivilege_CannotAttackAnimals;
        case ROW_INVISIBLE:      return remote() ? Pl::ePlayerGamePrivilege_CanToggleInvisible : Pl::ePlayerGamePrivilege_Invisible;
        case ROW_FLY:            return remote() ? Pl::ePlayerGamePrivilege_CanToggleFly : Pl::ePlayerGamePrivilege_CanFly;
        default:                 return remote() ? Pl::ePlayerGamePrivilege_CanToggleClassicHunger : Pl::ePlayerGamePrivilege_ClassicHunger;
    }
}
int playerRows(int* out) {
    int n = 0;
    if (remote() && gameOption(HOST_NO_TRUST)) for (int r = ROW_BUILD; r <= ROW_ATTACK_ANIMALS; r++) out[n++] = r;
    if (gameOption(HOST_PRIVILEGES)) {
        out[n++] = ROW_INVISIBLE;
        if (!(g_gameMode && g_gameMode->isCreative())) {
            out[n++] = ROW_FLY;
            out[n++] = ROW_HUNGER;
        }
    }
    if (remote()) out[n++] = ROW_KICK;
    return n;
}

bool rowEnabled(int row) {
    if (s_who) return true;
    const int need = row == ROW_INVISIBLE ? Pl::ePlayerGamePrivilege_CanToggleInvisible : row == ROW_FLY ? Pl::ePlayerGamePrivilege_CanToggleFly
                                          : Pl::ePlayerGamePrivilege_CanToggleClassicHunger;
    return g_level.player->getPlayerGamePrivilege(need) != 0;
}
const char* rowLabel(int row) {
    static const char* const kMine[] = { "Can Build and Mine", "Can Use Doors and Switches", "Can Open Containers", "Can Attack Players",
                                         "Can Attack Animals", "Invisible", "Can Fly", "Disable Exhaustion", "Kick player" };
    return remote() && row == ROW_INVISIBLE ? "Can Become Invisible" : remote() && row == ROW_HUNGER ? "Can Disable Exhaustion" : kMine[row];
}

bool hasOptions(int who) { return g_level.currentPlayerIdx() == 0 && (gameOption(HOST_PRIVILEGES) || (g_netHost && who > 0)); }

void openPlayerOptions(int who) {
    s_who = who;
    const LocalPlayer* p = g_level.players[who];
    for (int r = 0; r < ROW_KICK; r++) {
        bool off;
        const int bit = rowBit(r, &off);
        s_tick[r] = rowEnabled(r) && (p->getPlayerGamePrivilege(bit) != 0) != off;
    }
    s_page = PAGE_PLAYER;
    s_sel = 0;
}

void closePlayerOptions() {
    LocalPlayer* p = g_level.players[s_who];
    const unsigned int before = p->m_uiGamePrivileges;
    int rows[ROWS];
    const int n = playerRows(rows);
    for (int i = 0; i < n; i++) {
        if (rows[i] == ROW_KICK || !rowEnabled(rows[i])) continue;
        bool off;
        const int bit = rowBit(rows[i], &off);
        p->setPlayerGamePrivilege(bit, s_tick[rows[i]] != off);
        if (rows[i] == ROW_BUILD) p->setPlayerGamePrivilege(Pl::ePlayerGamePrivilege_CannotBuild, s_tick[ROW_BUILD] != off);
        if (rows[i] == ROW_INVISIBLE && !remote()) p->setPlayerGamePrivilege(Pl::ePlayerGamePrivilege_Invulnerable, s_tick[ROW_INVISIBLE]);
    }
    if (!s_who) gamePrivilegesSay(before, p->m_uiGamePrivileges);
    s_page = PAGE_INFO;
    s_sel = 1 + s_who;
}

int hostRead(int i) {
    switch (kHost[i].kind) {
        case H_OPTION:     return gameOption(kHost[i].bit);
        case H_RULE:       return gameRule(kHost[i].bit);
        case H_RULE_OFF:   return !gameRule(kHost[i].bit);
        case H_DIFFICULTY: return lceDifficulty();
        case H_MODE:       return g_level.player->inventory->isCreative();
        case H_WEATHER:    return !g_level.w->raining ? 0 : g_level.w->thundering ? 2 : 1;
        default:           return 0;
    }
}

void openHostOptions() {
    for (int i = 0; i < HOST_ROWS; i++) s_host[i] = hostRead(i);
    s_page = PAGE_HOST;
    s_sel = 0;
    s_hostPos = 0.0f;
}

void closeHostOptions() {
    char msg[64];
    for (int i = 0; i < HOST_ROWS; i++) {
        const int v = s_host[i];
        if (!hostEnabled(i) || v == hostRead(i)) continue;
        switch (kHost[i].kind) {
            case H_OPTION:   gameOptionSet(kHost[i].bit, v != 0); break;
            case H_RULE:     gameRuleSet(kHost[i].bit, v != 0); break;
            case H_RULE_OFF: gameRuleSet(kHost[i].bit, !v); break;
            case H_MODE:
                gameModeSwitch(v);
                snprintf(msg, sizeof(msg), "Set own game mode to %s", lceGameModeName(v));
                hudChatMessage(msg);
                break;
            case H_WEATHER:
                weatherSet(g_level.w, v > 0, v == 2);
                hudChatMessage(v == 0 ? "Changing to clear weather" : v == 1 ? "Changing to rainy weather"
                                      : "Changing to rain and thunder");
                break;
            case H_DIFFICULTY: {
                int cat, row;
                if (optionFind("Difficulty", &cat, &row)) { optionSetIndex(cat, row, v); optionsSaveLater(); }
                snprintf(msg, sizeof(msg), "Set game difficulty to %s", lceDifficultyName(v));
                hudChatMessage(msg);
                break;
            }
            default: break;
        }
    }
    s_page = PAGE_INFO;
    s_sel = 0;
}

void hostPress(int i) {
    World* w = g_level.w;
    if (kHost[i].kind == H_SPAWN) {
        if (!dimIsNatural()) {
            hudChatMessage("Failed to set the world spawn point. You must be in the Overworld to perform this action.");
            return;
        }
        const LocalPlayer* p = g_level.player;
        const int x = (int)floorf(p->x), y = (int)floorf(p->bb.y0 + 0.001f), z = (int)floorf(p->z);
        g_level.setSpawnPos(x, y + 1, z);
        char msg[80];
        snprintf(msg, sizeof(msg), "Set the world spawn point to (%d, %d, %d)", x, y, z);
        hudChatMessage(msg);
        return;
    }
    const long at = kHost[i].kind == H_NIGHT ? 12500 : 0;
    long t = w->dayTime - w->dayTime % TICKS_PER_DAY + at;
    if (t <= w->dayTime) t += TICKS_PER_DAY;
    w->dayTime = t;
    hudChatMessage(at ? "Set the time to night" : "Set the time to day");
}

void moveSel(unsigned int pressed, int n) {
    if (n <= 0) return;
    const int before = s_sel;
    if (pressed & BTN_UP)   s_sel = (s_sel + n - 1) % n;
    if (pressed & BTN_DOWN) s_sel = (s_sel + 1) % n;
    if (s_sel != before) uiSound(UI_SFX_FOCUS);
}

struct GameInfoScreen : Screen {
    void renderBackground(MenuState&) {}
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

void GameInfoScreen::handleInput(MenuState&, unsigned int pressed, unsigned int) {
    if (!g_level.player) { g_gameInfoOpen = false; return; }
    if (s_page == PAGE_PLAYER && s_who >= g_level.playerCount) s_page = PAGE_INFO;
    if (s_page == PAGE_INFO) {
        const int first = guest();
        s_sel = std::min(s_sel, g_level.playerCount) - first;
        moveSel(pressed, 1 + g_level.playerCount - first);
        s_sel += first;
        if (pressed & (BTN_CIRCLE | BTN_SELECT)) {
            uiSound(UI_SFX_BACK);
            g_gameInfoOpen = false;
            return;
        }
        if (pressed & BTN_CROSS) {
            if (s_sel == 0) { uiSound(UI_SFX_PRESS); openHostOptions(); }
            else if (hasOptions(s_sel - 1)) { uiSound(UI_SFX_PRESS); openPlayerOptions(s_sel - 1); }
        }
        return;
    }
    if (s_page == PAGE_PLAYER) {
        int rows[ROWS];
        const int n = playerRows(rows);
        moveSel(pressed, n);
        if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); closePlayerOptions(); return; }

        if ((pressed & (BTN_CROSS | BTN_LEFT | BTN_RIGHT)) && n > 0 && rowEnabled(rows[s_sel])) {
            uiSound(UI_SFX_PRESS);
            if (rows[s_sel] != ROW_KICK) s_tick[rows[s_sel]] = !s_tick[rows[s_sel]];
            else if (pressed & BTN_CROSS) { LocalPlayer* p = g_level.players[s_who]; s_page = PAGE_INFO; s_sel = 1; netKick(p); return; }
        }
        return;
    }
    if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); closeHostOptions(); return; }
    moveSel(pressed, HOST_ROWS);
    if (!hostEnabled(s_sel)) return;
    if (hostIsButton(s_sel)) {
        if (pressed & BTN_CROSS) { uiSound(UI_SFX_PRESS); hostPress(s_sel); }
    } else if (hostIsTick(s_sel)) {
        if (pressed & (BTN_CROSS | BTN_LEFT | BTN_RIGHT)) { uiSound(UI_SFX_PRESS); s_host[s_sel] = !s_host[s_sel]; }
    } else {
        const int v = s_host[s_sel] + ((pressed & BTN_RIGHT) ? 1 : (pressed & BTN_LEFT) ? -1 : 0);
        if (v != s_host[s_sel] && v >= 0 && v < hostSteps(s_sel)) { uiSound(UI_SFX_FOCUS); s_host[s_sel] = v; }
    }
}

void drawButton(const char* label, float x, float y, float w, bool on, bool sel) {
    const bool lit = on && menuFocusShown(sel);
    const unsigned int art = on ? LCE_WHITE : 0xFF787878u;
    if (lit) lceBlitTiledX(LA_BTN_OVER, x, y, w, 4.0f, art);
    else     lceBlitTiledX(LA_BTN_NORM, x, y, w, 4.0f, art);
#if defined(MENU_POINTER)
    if (on) inputPcWidget(x, y, w, LCE_BTN_H, sel, PC_WIDGET_BUTTON);
#endif
    lceTextFlatCentered(x + w * 0.5f, y + (LCE_BTN_H - LCE_TEXT_H) * 0.5f, label,
                        !on ? LCE_DISABLED : lit ? LCE_ACCENT : LCE_TEXT_COL, LCE_TEXT_1);
}
void drawHostRow(int i, float x, float y, float w) {
    const bool on = hostEnabled(i), sel = s_sel == i;
    if (hostIsTick(i)) { lceCheckRow(x, y, kHost[i].label, s_host[i] != 0, sel); return; }
    if (hostIsButton(i)) {
        drawButton(kHost[i].label, x, y, w, on, sel);
        return;
    }
    static const char* const kWeather[] = { "Clear", "Rain", "Thunder" };
    const int v = s_host[i];
    char buf[48];
    if (kHost[i].kind == H_WEATHER) {
        lceTextFlat(x, y + 2.0f, kHost[i].label, LCE_PANEL_TEXT, LCE_TEXT_1);
        y += HOST_CAPTION;
        snprintf(buf, sizeof(buf), "%s", kWeather[v]);
    } else {
        snprintf(buf, sizeof(buf), "%s: %s", kHost[i].label,
                 kHost[i].kind == H_MODE ? lceGameModeName(v) : lceDifficultyName(v));
    }
    lceSliderButton(x, y + 1.5f, w, buf, (float)v / (float)(hostSteps(i) - 1), sel, on);
}

void drawHostList() {
    const float x0 = (480.0f - HOST_W) * 0.5f, x = x0 + HOST_PAD, y0 = HOST_Y + HOST_PAD, w = HOST_W - 2.0f * HOST_PAD;
    const float most = hostTop(HOST_ROWS) - HOST_ROOM;
    lcePanel(x0, HOST_Y, HOST_W, HOST_H);

#if defined(MENU_SLIDE)
    if (!inputTouchLast())
#endif
    {
        int from = 0;
        while (hostTop(from) < s_hostPos - 0.5f) from++;
        if (s_sel < from) from = s_sel;
        while (hostTop(s_sel + 1) - hostTop(from) > HOST_ROOM) from++;
        s_hostPos = hostTop(from);
    }
#if defined(MENU_SLIDE)
    const bool slid = inputTouchActive();
    if (slid) {
        inputTouchSlide(false, &s_hostPos, most);
        inputTouchClip(x0, y0, HOST_W, HOST_ROOM, s_hostPos);
    }
#else
    const bool slid = false;
#endif
    for (int i = 0; i < HOST_ROWS; i++) {
        const float y = hostTop(i) - (slid ? 0.0f : s_hostPos);
        if (!slid && (y < -0.5f || y + hostRowH(i) > HOST_ROOM + 0.5f)) continue;
        drawHostRow(i, x, y0 + y, w);
    }
#if defined(MENU_SLIDE)
    if (slid) inputTouchClipEnd();
#endif
    lceScrollArrows(x + w, HOST_Y + HOST_H - HOST_PAD - LA_SCROLL_DOWN_H, s_hostPos > 1.0f, s_hostPos < most - 1.0f);
}

void drawPlayerIcon(float x, float y, float size, int slot) {
    const Texture* icon = lcePlayerIcon();
    if (!icon) return;
    textureBind(icon);
    spriteDraw(icon, lceSnap(x), lceSnap(y), size, size, 0.0f, 0.0f,
               (float)icon->realW, (float)icon->realH, slot ? 0xFF40D040u : LCE_WHITE);
}

const float OPT_PAD = 8.0f, OPT_HEAD_H = 22.0f, ICON = 16.0f;
float optionsPanel(int rows, const char* head, float more) {
    const float h = OPT_PAD + OPT_HEAD_H + rows * LCE_CHECK_H + more + OPT_PAD;
    lcePanel(PANEL_X, PANEL_Y, PANEL_W, h);
    drawPlayerIcon(PANEL_X + OPT_PAD, PANEL_Y + OPT_PAD + (OPT_HEAD_H - ICON) * 0.5f - 2.0f, ICON, s_who);
    lceTextFlat(PANEL_X + OPT_PAD + ICON + 6.0f, PANEL_Y + OPT_PAD + (OPT_HEAD_H - LCE_TEXT_H) * 0.5f - 2.0f, head, LCE_PANEL_TEXT, LCE_TEXT_1);
    return PANEL_Y + OPT_PAD + OPT_HEAD_H;
}

void GameInfoScreen::renderContent(MenuState& s) {
    const MenuBig big;
    if (!g_level.player || (s_page == PAGE_PLAYER && s_who >= g_level.playerCount)) return;
    g_renderer.StateSetDepthTestEnable(false);

    if (s_page == PAGE_INFO) {
        if (!guest()) {

            if (menuFocusShown(s_sel == 0)) lceBlitTiledX(LA_BTN_OVER, PANEL_X, BUTTON_Y, PANEL_W, 4.0f, LCE_WHITE);
            else            lceBlitTiledX(LA_BTN_NORM, PANEL_X, BUTTON_Y, PANEL_W, 4.0f, LCE_WHITE);
            lceTextFlatCentered(PANEL_X + PANEL_W * 0.5f, BUTTON_Y + (LCE_BTN_H - LCE_TEXT_H) * 0.5f, "Host Options",
                                menuFocusShown(s_sel == 0) ? LCE_ACCENT : LCE_TEXT_COL, LCE_TEXT_1);
#if defined(MENU_POINTER)

            inputPcWidget(PANEL_X, BUTTON_Y, PANEL_W, LCE_BTN_H, s_sel == 0, PC_WIDGET_BUTTON);
#endif
        }

        lceNinePatch(LA_PANEL_X, LA_PANEL_Y, LA_PANEL_CELL, PANEL_X, PANEL_Y, PANEL_W, PANEL_H, panelTint(menuFocusShown(s_sel > 0)));
        lceTextFlat(PANEL_X + OPT_PAD, PANEL_Y + 6.0f, "Players/Invite", LCE_PANEL_TEXT, LCE_TEXT_1);

        const float rx = PANEL_X + OPT_PAD, rw = PANEL_W - 2.0f * OPT_PAD;
        const int fit = (int)((PANEL_H - 20.0f) / LCE_ROW_H), top = std::max(0, std::min(s_sel - 1, g_level.playerCount - 1) - fit + 1);
        for (int p = top; p < g_level.playerCount && p < top + fit; p++) {
            const float ry = PANEL_Y + 20.0f + (p - top) * LCE_ROW_H;
            const bool lit = menuFocusShown(s_sel == 1 + p);
            if (lit) lceBlitTiledX(LA_ROW_OVER, rx, ry, rw, 4.0f, LCE_WHITE);
            else     lceBlitTiledX(LA_ROW_NORM, rx, ry, rw, 4.0f, LCE_WHITE);
#if defined(MENU_POINTER)
            inputPcWidget(rx, ry, rw, LCE_ROW_H, s_sel == 1 + p, PC_WIDGET_BUTTON);
#endif
            drawPlayerIcon(rx + 6.0f, ry + (LCE_ROW_H - 20.0f) * 0.5f, 20.0f, p);
            lceTextFlatCentered(rx + rw * 0.5f, ry + (LCE_ROW_H - LCE_TEXT_H) * 0.5f, playerShownName(p),
                                lit ? LCE_ACCENT : LCE_TEXT_COL, LCE_TEXT_1);
        }
    } else if (s_page == PAGE_PLAYER) {
        int rows[ROWS];
        const int n = playerRows(rows);
        const float y0 = optionsPanel(n, playerShownName(s_who), remote() ? LCE_BTN_H - LCE_CHECK_H : 0.0f);
        for (int i = 0; i < n; i++)
            if (rows[i] == ROW_KICK) drawButton(rowLabel(ROW_KICK), PANEL_X + OPT_PAD, y0 + i * LCE_CHECK_H, PANEL_W - 2.0f * OPT_PAD, true, s_sel == i);
            else lceCheckRow(PANEL_X + OPT_PAD, y0 + i * LCE_CHECK_H, rowLabel(rows[i]), s_tick[rows[i]], s_sel == i);
    } else {
        drawHostList();
    }

    {
        ButtonHint h[2];
        int n = 0;
        if (!guest()) h[n++] = menuFaceHint(true, "Select");
        h[n++] = menuFaceHint(false, "Back");
        buttonHintsDraw(s, h, n);
    }
    g_renderer.StateSetDepthTestEnable(true);
}

GameInfoScreen s_screen;

}

void gamePrivilegesSay(unsigned int oldPrivs, unsigned int newPrivs) {
    static const struct { unsigned char bit; bool cheat; const char *on, *off; } kSay[] = {
        { Player::ePlayerGamePrivilege_CannotMine, false, "You can no longer mine or use items", "You can now mine and use items" },
        { Player::ePlayerGamePrivilege_CannotBuild, false, "You can no longer place blocks", "You can now place blocks" },
        { Player::ePlayerGamePrivilege_CannotAttackPlayers, false, "You can no longer attack players", "You can now attack players" },
        { Player::ePlayerGamePrivilege_CanFly, true, "You can now fly", "You can no longer fly" },
        { Player::ePlayerGamePrivilege_ClassicHunger, true, "You will no longer get exhausted", "You will now get exhausted" },
        { Player::ePlayerGamePrivilege_Invisible, true, "You are now invisible", "You are no longer invisible" },
        { Player::ePlayerGamePrivilege_Invulnerable, true, "You are now invulnerable", "You are no longer invulnerable" },
        { Player::ePlayerGamePrivilege_CannotAttackAnimals, false, "You can no longer attack animals", "You can now attack animals" },
        { Player::ePlayerGamePrivilege_CanUseDoorsAndSwitches, false, "You can now use doors and switches", "You can no longer use doors and switches" },
        { Player::ePlayerGamePrivilege_CanUseContainers, false, "You can now use containers (e.g. chests)", "You can no longer use containers (e.g. chests)" },
        { Player::ePlayerGamePrivilege_CanToggleInvisible, true, "You can now enable invisibility", "You can no longer enable invisibility" },
        { Player::ePlayerGamePrivilege_CanToggleFly, true, "You can now enable flying", "You can no longer enable flying" },
        { Player::ePlayerGamePrivilege_CanToggleClassicHunger, true, "You can now disable exhaustion", "You can no longer disable exhaustion" },
    };
    for (const auto& s : kSay)
        if (((oldPrivs ^ newPrivs) >> s.bit & 1) && (s.cheat ? gameOption(HOST_PRIVILEGES) : gameOption(HOST_NO_TRUST)))
            hudChatMessage(newPrivs >> s.bit & 1 ? s.on : s.off);
}

void gameInfoOpen() {
    g_gameInfoOpen = true;
    s_page = PAGE_INFO;
    s_sel = guest();
    s_panelA = PANEL_CLEAR;
    s_panelAt = nowSeconds();
}

Screen& gameInfoScreen() { return s_screen; }
