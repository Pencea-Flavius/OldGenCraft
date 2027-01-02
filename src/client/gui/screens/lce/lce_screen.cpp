#include "render/render_manager.h"
#include "client/texture_pack.h"
#include "platform/sys.h"
#include "client/gui/screens/lce/lce_screen.h"

#include "client/gui/screens/lce/lce_assets.h"
#include "client/gui/screens/lce/lce_howto.h"
#include "client/gui/screens/lce/lce_splashes.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/screen.h"

#include <cmath>
#include <cstdio>
#include <cstring>

void LceScreen::render(LceState& s) {

    g_renderer.StateSetDepthTestEnable(false);
    renderContent(s);
    g_renderer.StateSetDepthTestEnable(true);
}

LceScreen* lceScreenFor(LceScreenId id) {
    switch (id) {
        case LCE_SAVEMESSAGE: return &lceSaveMessageScreen();
        case LCE_MAIN:        return &lceMainScreen();
        case LCE_STARTGAME:   return &lceStartGameScreen();
        case LCE_LOAD:        return &lceLoadScreen();
        case LCE_CREATE:      return &lceCreateScreen();
        case LCE_MOREOPTIONS: return &lceMoreOptionsScreen();
        case LCE_HELPOPTIONS: return &lceHelpOptionsScreen();
        case LCE_SETTINGS:    return &lceSettingsScreen();
        case LCE_SETTINGS_PAGE: return &lceSettingsPageScreen();
        case LCE_HOWTOPLAY:   return &lceHowToPlayScreen();
        case LCE_HOWTOPAGE:   return &lceHowToPageScreen();
        case LCE_ACHIEVEMENTS: return &lceAchievementsScreen();
        default:              return 0;
    }
}

static void pickSplash(LceState& s) {

    s.splash = kLceSplashes[sysTimeUs() % LCE_SPLASH_COUNT];
}

void lceGoTo(LceState& s, LceScreenId to) {
    if (s.depth < (int)(sizeof(s.stack) / sizeof(s.stack[0]))) s.stack[s.depth++] = s.screen;
    s.screen = to;
    if (to == LCE_MAIN) pickSplash(s);
    if (to == LCE_LOAD || to == LCE_CREATE) s.startBox = LCE_START_NONE;
    if (to == LCE_LOAD) {
        lceLoadResetFocus(s);
        s.loadSlideAt = -1.0f;

        const WorldList& wl = s.menu->worlds;
        s.gameMode = (s.loadSel >= 0 && s.loadSel < wl.count && wl.gameModes[s.loadSel] == 1) ? 1 : 0;

        if (s.loadSel >= 0 && s.loadSel < wl.count)
            lceOptionsIntoState(s, wl.hostOptions[s.loadSel], wl.gameRules[s.loadSel]);

        texturePackRescan();
        s.packSel = 0;
        if (s.loadSel >= 0 && s.loadSel < wl.count) {
            char pack[40];
            texturePackForWorld(wl.names[s.loadSel], pack, sizeof pack);
            s.packSel = texturePackFind(pack);
        }
    }
    if (to == LCE_CREATE) {
        s.createField = 0;
        s.createAt = -1.0f;

        createFormReset(*s.menu);
        s.gameMode = 0;
        lceCreateOptionsReset(s);
        texturePackRescan();
        s.packSel = texturePackLive();
    }

    if (to == LCE_MOREOPTIONS) {
        s.morePage = 0;
        s.moreSel = 0;
    }
    if (to == LCE_STARTGAME) { s.saveBox = 0; s.renamePending = false; }
    if (to == LCE_HOWTOPLAY) lceScrollFlashInit(s.howtoFlash);
    if (to == LCE_ACHIEVEMENTS) { s.achSel = 0; s.achShowDesc = false; }

    if (to == LCE_HOWTOPAGE) {
        s.howtoLine = 0;
        lceScrollFlashInit(s.howtoFlash);
        lceHowtoLoad(kLceHowTo[s.howtoSel < LCE_HOWTO_COUNT ? s.howtoSel : 0].image);
    }
    if (to == LCE_SETTINGS_PAGE) { s.settingsPageSel = 0; s.settingsScroll = 0; }
    if (to == LCE_SETTINGS) s.settingsSel = 0;
}

extern bool g_optionsOpen, g_paused;

void lceGoBack(LceState& s) {
    if (s.screen == LCE_ACHIEVEMENTS) lceAchievementsLeave();
    if (s.depth == 0) {
        if (s.inGame) { g_optionsOpen = false; g_paused = true; }
        return;
    }
    LceScreenId to = s.stack[--s.depth];
    s.screen = to;
    if (to == LCE_MAIN) pickSplash(s);
}

int lceDifficulty(void) {
    int c, r;
    return optionFind("Difficulty", &c, &r) ? optionIndex(c, r) : 2;
}

void lceDifficultyStep(int dir) {
    int c, r;
    if (optionFind("Difficulty", &c, &r)) optionSetIndex(c, r, optionIndex(c, r) + dir);
}

const char* lceGameModeName(int mode) {
    static const char* const kNames[LCE_GAMEMODES] = {
        "Survival", "Creative",
    };
    if (mode < 0) mode = 0;
    if (mode >= LCE_GAMEMODES) mode = LCE_GAMEMODES - 1;
    return kNames[mode];
}

const char* lceDifficultyName(int difficulty) {
    static const char* const kNames[LCE_DIFFICULTIES] = {
        "Peaceful", "Easy", "Normal", "Hard",
    };
    if (difficulty < 0) difficulty = 0;
    if (difficulty >= LCE_DIFFICULTIES) difficulty = LCE_DIFFICULTIES - 1;
    return kNames[difficulty];
}

void lceStateInit(LceState& s) {
    memset(&s, 0, sizeof(s));
    s.screen = LCE_MAIN;
    pickSplash(s);

    lceScrollFlashInit(s.startFlash);
    lceScrollFlashInit(s.howtoFlash);
    s.createAt = s.loadSlideAt = -1.0f;

    s.morePvp = s.moreTrust = true;
    s.moreStructures = s.moreFireSpreads = s.moreTnt = true;
    s.moreDaylight = s.moreMobSpawn = s.moreMobGrief = true;
    s.moreMobLoot = s.moreTileDrops = s.moreNaturalRegen = true;
}
