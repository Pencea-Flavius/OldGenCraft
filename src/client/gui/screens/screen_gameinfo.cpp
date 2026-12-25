
#include "render/render_manager.h"
#include "platform/input.h"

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
#include "world/level/game_options.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"

extern Level g_level;
const char* pausePlayerName();

bool g_gameInfoOpen = false;

namespace {

enum Page { PAGE_INFO, PAGE_PLAYER, PAGE_HOST };

const float PANEL_X = 112.0f, PANEL_W = 255.0f;
const float BUTTON_Y = 50.0f;
const float PANEL_Y = 74.0f;
const float PANEL_H = 154.0f;

const unsigned int PANEL_SEE_THROUGH = 0xB0FFFFFFu;

Page s_page = PAGE_INFO;
int  s_sel = 0;

bool s_invisible, s_fly, s_hunger;
bool s_fire, s_tnt;

enum PlayerRow { ROW_INVISIBLE, ROW_FLY, ROW_HUNGER };
int playerRows(int* out) {
    int n = 0;
    if (!gameOption(HOST_PRIVILEGES)) return 0;
    out[n++] = ROW_INVISIBLE;
    if (!(g_level.player && g_level.player->inventory->isCreative())) {
        out[n++] = ROW_FLY;
        out[n++] = ROW_HUNGER;
    }
    return n;
}

bool rowEnabled(int row) {
    const LocalPlayer* p = g_level.player;
    if (row == ROW_INVISIBLE) return p->getPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanToggleInvisible) != 0;
    if (row == ROW_FLY)       return p->getPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanToggleFly) != 0;
    return p->getPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanToggleClassicHunger) != 0;
}
bool* rowValue(int row) { return row == ROW_INVISIBLE ? &s_invisible : row == ROW_FLY ? &s_fly : &s_hunger; }
const char* rowLabel(int row) { return row == ROW_INVISIBLE ? "Invisible" : row == ROW_FLY ? "Can Fly" : "Disable Exhaustion"; }

void openPlayerOptions() {
    const LocalPlayer* p = g_level.player;

    s_invisible = rowEnabled(ROW_INVISIBLE) &&
                  p->getPlayerGamePrivilege(Player::ePlayerGamePrivilege_Invisible) != 0 &&
                  p->getPlayerGamePrivilege(Player::ePlayerGamePrivilege_Invulnerable) != 0;
    s_fly    = rowEnabled(ROW_FLY) && p->getPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanFly) != 0;
    s_hunger = rowEnabled(ROW_HUNGER) && p->getPlayerGamePrivilege(Player::ePlayerGamePrivilege_ClassicHunger) != 0;
    s_page = PAGE_PLAYER;
    s_sel = 0;
}

void displayPrivilegeChanges(unsigned int oldPrivs, unsigned int newPrivs) {
    if (!gameOption(HOST_PRIVILEGES)) return;
    for (int i = 0; i < Player::ePlayerGamePrivilege_MAX; ++i) {
        const bool was = Player::getPlayerGamePrivilege(oldPrivs, i) != 0;
        const bool on  = Player::getPlayerGamePrivilege(newPrivs, i) != 0;
        if (was == on) continue;
        const char* msg = 0;
        switch (i) {
            case Player::ePlayerGamePrivilege_CanFly:
                msg = on ? "You can now fly" : "You can no longer fly"; break;
            case Player::ePlayerGamePrivilege_ClassicHunger:
                msg = on ? "You will no longer get exhausted" : "You will now get exhausted"; break;
            case Player::ePlayerGamePrivilege_Invisible:
                msg = on ? "You are now invisible" : "You are no longer invisible"; break;
            case Player::ePlayerGamePrivilege_Invulnerable:
                msg = on ? "You are now invulnerable" : "You are no longer invulnerable"; break;
        }
        if (msg) hudChatMessage(msg);
    }
}

void closePlayerOptions() {
    LocalPlayer* p = g_level.player;
    const unsigned int before = p->m_uiGamePrivileges;
    if (gameOption(HOST_PRIVILEGES)) {
        if (rowEnabled(ROW_INVISIBLE)) {
            p->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Invisible, s_invisible);
            p->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_Invulnerable, s_invisible);
        }
        if (!p->inventory->isCreative()) {
            if (rowEnabled(ROW_FLY)) p->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_CanFly, s_fly);
            if (rowEnabled(ROW_HUNGER)) p->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_ClassicHunger, s_hunger);
        }
    }
    displayPrivilegeChanges(before, p->m_uiGamePrivileges);
    s_page = PAGE_INFO;
    s_sel = 1;
}

void openHostOptions() {
    s_fire = gameOption(HOST_FIRE_SPREADS);
    s_tnt = gameOption(HOST_TNT);
    s_page = PAGE_HOST;
    s_sel = 0;
}

void closeHostOptions() {
    gameOptionSet(HOST_FIRE_SPREADS, s_fire);
    gameOptionSet(HOST_TNT, s_tnt);
    s_page = PAGE_INFO;
    s_sel = 0;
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
    if (s_page == PAGE_INFO) {
        moveSel(pressed, 2);
        if (pressed & (BTN_CIRCLE | BTN_SELECT)) {
            uiSound(UI_SFX_BACK);
            g_gameInfoOpen = false;
            return;
        }
        if (pressed & BTN_CROSS) {
            if (s_sel == 0) { uiSound(UI_SFX_PRESS); openHostOptions(); }

            else if (gameOption(HOST_PRIVILEGES)) { uiSound(UI_SFX_PRESS); openPlayerOptions(); }
        }
        return;
    }
    if (s_page == PAGE_PLAYER) {
        int rows[3];
        const int n = playerRows(rows);
        moveSel(pressed, n);
        if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); closePlayerOptions(); return; }

        if ((pressed & (BTN_CROSS | BTN_LEFT | BTN_RIGHT)) && n > 0 && rowEnabled(rows[s_sel])) {
            uiSound(UI_SFX_PRESS);
            bool* v = rowValue(rows[s_sel]);
            *v = !*v;
        }
        return;
    }
    moveSel(pressed, 2);
    if (pressed & BTN_CIRCLE) { uiSound(UI_SFX_BACK); closeHostOptions(); return; }
    if (pressed & (BTN_CROSS | BTN_LEFT | BTN_RIGHT)) {
        uiSound(UI_SFX_PRESS);
        if (s_sel == 0) s_fire = !s_fire;
        else            s_tnt = !s_tnt;
    }
}

void drawPlayerIcon(float x, float y, float size) {
    const Texture* icon = lcePlayerIcon();
    if (!icon) return;
    textureBind(icon);
    spriteDraw(icon, lceSnap(x), lceSnap(y), size, size, 0.0f, 0.0f,
               (float)icon->realW, (float)icon->realH, LCE_WHITE);
}

const float OPT_PAD = 8.0f, OPT_HEAD_H = 22.0f, ICON = 16.0f;
float optionsPanel(int rows, bool withIcon, const char* head) {
    const float h = OPT_PAD + OPT_HEAD_H + rows * LCE_CHECK_H + OPT_PAD;
    lcePanel(PANEL_X, PANEL_Y, PANEL_W, h);
    float tx = PANEL_X + OPT_PAD;
    if (withIcon) {
        drawPlayerIcon(tx, PANEL_Y + OPT_PAD + (OPT_HEAD_H - ICON) * 0.5f - 2.0f, ICON);
        tx += ICON + 6.0f;
    }
    lceTextFlat(tx, PANEL_Y + OPT_PAD + (OPT_HEAD_H - LCE_TEXT_H) * 0.5f - 2.0f, head, LCE_PANEL_TEXT, LCE_TEXT_1);
    return PANEL_Y + OPT_PAD + OPT_HEAD_H;
}

void GameInfoScreen::renderContent(MenuState& s) {
    if (!g_level.player) return;
    g_renderer.StateSetDepthTestEnable(false);

    if (s_page == PAGE_INFO) {

        if (menuFocusShown(s_sel == 0)) lceBlitTiledX(LA_BTN_OVER, PANEL_X, BUTTON_Y, PANEL_W, 4.0f, LCE_WHITE);
        else            lceBlitTiledX(LA_BTN_NORM, PANEL_X, BUTTON_Y, PANEL_W, 4.0f, LCE_WHITE);
        lceTextFlatCentered(PANEL_X + PANEL_W * 0.5f, BUTTON_Y + (LCE_BTN_H - LCE_TEXT_H) * 0.5f, "Host Options",
                            menuFocusShown(s_sel == 0) ? LCE_ACCENT : LCE_TEXT_COL, LCE_TEXT_1);

        lceNinePatch(LA_PANEL_X, LA_PANEL_Y, LA_PANEL_CELL, PANEL_X, PANEL_Y, PANEL_W, PANEL_H, PANEL_SEE_THROUGH);
        lceTextFlat(PANEL_X + OPT_PAD, PANEL_Y + 6.0f, "Players/Invite", LCE_PANEL_TEXT, LCE_TEXT_1);

        const float rx = PANEL_X + OPT_PAD, rw = PANEL_W - 2.0f * OPT_PAD, ry = PANEL_Y + 20.0f;
        if (menuFocusShown(s_sel == 1)) lceBlitTiledX(LA_ROW_OVER, rx, ry, rw, 4.0f, LCE_WHITE);
        else            lceBlitTiledX(LA_ROW_NORM, rx, ry, rw, 4.0f, LCE_WHITE);
#if defined(MENU_POINTER)

        inputPcWidget(PANEL_X, BUTTON_Y, PANEL_W, LCE_BTN_H, s_sel == 0, PC_WIDGET_BUTTON);
        inputPcWidget(rx, ry, rw, LCE_ROW_H, s_sel == 1, PC_WIDGET_BUTTON);
#endif
        drawPlayerIcon(rx + 6.0f, ry + (LCE_ROW_H - 20.0f) * 0.5f, 20.0f);
        lceTextFlatCentered(rx + rw * 0.5f, ry + (LCE_ROW_H - LCE_TEXT_H) * 0.5f, pausePlayerName(),
                            menuFocusShown(s_sel == 1) ? LCE_ACCENT : LCE_TEXT_COL, LCE_TEXT_1);
    } else if (s_page == PAGE_PLAYER) {
        int rows[3];
        const int n = playerRows(rows);
        const float y0 = optionsPanel(n, true, pausePlayerName());
        for (int i = 0; i < n; i++)
            lceCheckRow(PANEL_X + OPT_PAD, y0 + i * LCE_CHECK_H, rowLabel(rows[i]), *rowValue(rows[i]), s_sel == i);
    } else {
        const float y0 = optionsPanel(2, false, "Host Options");
        lceCheckRow(PANEL_X + OPT_PAD, y0, "Fire Spreads", s_fire, s_sel == 0);
        lceCheckRow(PANEL_X + OPT_PAD, y0 + LCE_CHECK_H, "TNT Explodes", s_tnt, s_sel == 1);
    }

    {
        ButtonHint h[2];
        int n = 0;
        h[n++] = menuFaceHint(true, "Select");
        h[n++] = menuFaceHint(false, "Back");
        buttonHintsDraw(s, h, n);
    }
    g_renderer.StateSetDepthTestEnable(true);
}

GameInfoScreen s_screen;

}

void gameInfoOpen() {
    g_gameInfoOpen = true;
    s_page = PAGE_INFO;
    s_sel = 0;
}

Screen& gameInfoScreen() { return s_screen; }
