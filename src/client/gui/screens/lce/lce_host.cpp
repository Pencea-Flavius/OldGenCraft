
#include "net/net_game.h"
#include "net/socket.h"
#include "render/render_manager.h"
#include "platform/sys.h"
#include "client/gui/screens/lce/lce_screen.h"

#include "client/gui/screens/lce/lce_assets.h"
#include "client/texture_pack.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/screen.h"
#include "client/gui/screens/skin_page.h"
#include "client/gui/screens/control_scheme.h"
#include "client/gui/screens/world_icons.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "world/level/levelgen/level_source.h"
#include "world/level/storage/worldlist.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "platform/path.h"
#include "world/level/local_players.h"

#include <cstdio>
#include <cstring>

#include "platform/input.h"

LceState g_lce;
PLAYER_STATE(g_lce)

namespace {

float nowSec() { return sysTimeUs64() / 1000000.0f; }

class LceHostScreen : public Screen {
public:

    void renderBackground(MenuState& s) {
        if (!g_lce.inGame) { Screen::renderBackground(s); return; }
        g_renderer.StateSetDepthTestEnable(false);
        lceFill(0.0f, 0.0f, LCE_SCREEN_W, LCE_SCREEN_H, LCE_SHADE);
        g_renderer.StateSetDepthTestEnable(true);
    }
    void renderContent(MenuState& s) {
        if (controlsPageIsOpen()) { controlsPageRender(s); return; }
        const MenuBig big;
        if (skinPageIsOpen())     { skinPageRender(s); return; }
        g_lce.menu = &s;
        g_lce.timeSec = nowSec();
        g_lce.padHeld = g_heldButtons;
        if (LceScreen* cur = lceScreenFor(g_lce.screen)) cur->render(g_lce);
    }
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held) {
        if (controlsPageIsOpen()) { controlsPageInput(s, pressed); return; }
        if (skinPageIsOpen())     { skinPageInput(s, pressed); return; }
        g_lce.menu = &s;
        g_lce.timeSec = nowSec();
        if (LceScreen* cur = lceScreenFor(g_lce.screen)) cur->handleInput(g_lce, pressed, held);
    }
};

LceHostScreen s_host;

}

Screen& lceHostScreen() { return s_host; }

void lceOpen(MenuState& m, LceScreenId to, bool inGame) {
    if (!g_lce.menu) lceStateInit(g_lce);
    lceAchievementsLeave();
    g_lce.menu = &m;
    g_lce.inGame = inGame;
    g_lce.depth = 0;
    g_lce.screen = to;
    g_lce.timeSec = nowSec();

    lceGoTo(g_lce, to);
    g_lce.depth = 0;
}

void lceWorldIcon(float x, float y, float size, int index) {
    const WorldList& wl = g_lce.menu->worlds;
    if (index < 0 || index >= wl.count) return;
    Texture* img = worldIcon(wl.names[index]);
    if (!img && g_lce.menu->haveDefaultWorld) img = &g_lce.menu->defaultWorld;
    if (!img) return;

    float sw = (float)img->realW, sh = (float)img->realH, sx = 0.0f, sy = 0.0f;
    if (sw > sh) { sx = (sw - sh) * 0.5f; sw = sh; }
    else         { sy = (sh - sw) * 0.5f; sh = sw; }
    textureBind(img);
    spriteDraw(img, lceSnap(x), lceSnap(y), size, size, sx, sy, sw, sh, LCE_WHITE);
}

bool lceWorldBeenCreative(const LceState& s, int index) {
    const WorldList& wl = s.menu->worlds;
    if (index < 0 || index >= wl.count) return false;
    return (wl.hostOptions[index] & HOST_BEEN_IN_CREATIVE) || wl.gameModes[index] == 1;
}

int lceStartBoxFor(const LceState& s, bool loading) {
    const bool creative = s.gameMode == 1;
    const bool beenCreative = loading && lceWorldBeenCreative(s, s.loadSel);
    const int next = s.onlineGame && NET_LOCAL ? LCE_START_WAY : LCE_START_NONE;
    if (!creative && beenCreative) return LCE_START_SAVEDINCREATIVE;
    if (creative) return beenCreative ? next : LCE_START_CREATIVE;
    return s.moreHostPriv ? LCE_START_HOST_PRIVILEGES : next;
}

void lceStartBoxRender(const LceState& s) {

    static const char* const kText[] = {
        "",
        "If you create, load or save a world in Creative Mode, that world will have achievements "
        "and leaderboard updates disabled, even if it is then loaded in Survival Mode. Are you sure "
        "you want to continue?",
        "This world has previously been saved in Creative Mode, and it will have achievements and "
        "leaderboard updates disabled. Are you sure you want to continue?",
        "If you create, load or save a world with Host Privileges enabled, that world will have "
        "achievements and leaderboard updates disabled, even if it is then loaded with those options "
        "off. Are you sure you want to continue?",
    };
    if (s.startBox == LCE_START_WAY) {
        static const char* const kWays[3] = { NET_LOCAL_NAME, "Wi-Fi", "Cancel" };
        lceMessageBox("Online Game", net::sockSwitchOff() ? net::sockOff() : "How will others join? " NET_LOCAL_NAME " is for a system near this one and needs no router.", kWays, 3, s.startBoxSel);
        lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
        return;
    }
    static const char* const kButtons[2] = { "OK", "Cancel" };
    lceMessageBox("Start Game", kText[s.startBox], kButtons, 2, s.startBoxSel);
    lceTooltips("Select", "Back", 0, 0, 0, 0, 0, 0, 0, s.padHeld);
}

int lceStartBoxInput(LceState& s, unsigned int pressed) {
    if (s.startBox == LCE_START_WAY) {
        if (pressed & BTN_UP)   s.startBoxSel = (s.startBoxSel + 2) % 3;
        if (pressed & BTN_DOWN) s.startBoxSel = (s.startBoxSel + 1) % 3;
        if (!(pressed & (BTN_CIRCLE | BTN_CROSS))) return -1;
        s.startBox = LCE_START_NONE;
        if ((pressed & BTN_CIRCLE) || s.startBoxSel == 2) return 0;
        g_netLocal = s.startBoxSel == 0;
        optionsSaveLater();
        return 1;
    }
    if (pressed & BTN_UP)   s.startBoxSel = 0;
    if (pressed & BTN_DOWN) s.startBoxSel = 1;
    if ((pressed & BTN_CIRCLE) || ((pressed & BTN_CROSS) && s.startBoxSel == 1)) {
        s.startBox = LCE_START_NONE;
        return 0;
    }
    if (pressed & BTN_CROSS) {
        s.startBox = s.onlineGame && NET_LOCAL ? LCE_START_WAY : LCE_START_NONE;
        s.startBoxSel = !g_netLocal;
        return s.startBox ? -1 : 1;
    }
    return -1;
}

int lceHostOptionsOf(const LceState& s) {
    return (s.moreFireSpreads ? HOST_FIRE_SPREADS : 0) | (s.moreTnt ? HOST_TNT : 0) |
           (s.moreHostPriv ? HOST_PRIVILEGES : 0) | (s.moreDisableSave ? HOST_DISABLE_SAVING : 0) |
           (s.morePvp ? 0 : HOST_NO_PVP) | (s.moreTrust ? 0 : HOST_NO_TRUST);
}
int lceGameRulesOf(const LceState& s) {
    return (s.moreDaylight ? RULE_DAYLIGHT_CYCLE : 0) | (s.moreKeepInv ? RULE_KEEP_INVENTORY : 0) |
           (s.moreMobSpawn ? RULE_MOB_SPAWNING : 0) | (s.moreMobGrief ? RULE_MOB_GRIEFING : 0) |
           (s.moreMobLoot ? RULE_MOB_LOOT : 0) | (s.moreTileDrops ? RULE_TILE_DROPS : 0) |
           (s.moreNaturalRegen ? RULE_NATURAL_REGEN : 0);
}
void lceOptionsIntoState(LceState& s, int host, int rules) {
    s.moreFireSpreads  = (host & HOST_FIRE_SPREADS) != 0;
    s.moreTnt          = (host & HOST_TNT) != 0;
    s.moreHostPriv     = (host & HOST_PRIVILEGES) != 0;
    s.morePvp          = !(host & HOST_NO_PVP);
    s.moreTrust        = !(host & HOST_NO_TRUST);
    s.moreDisableSave  = (host & HOST_DISABLE_SAVING) != 0;
    s.moreDaylight     = (rules & RULE_DAYLIGHT_CYCLE) != 0;
    s.moreKeepInv      = (rules & RULE_KEEP_INVENTORY) != 0;
    s.moreMobSpawn     = (rules & RULE_MOB_SPAWNING) != 0;
    s.moreMobGrief     = (rules & RULE_MOB_GRIEFING) != 0;
    s.moreMobLoot      = (rules & RULE_MOB_LOOT) != 0;
    s.moreTileDrops    = (rules & RULE_TILE_DROPS) != 0;
    s.moreNaturalRegen = (rules & RULE_NATURAL_REGEN) != 0;
}

void lceCreateOptionsReset(LceState& s) {
    s.moreStructures = true;
    s.moreBonusChest = false;
    s.moreFlatWorld = false;
    lceOptionsIntoState(s, HOST_OPTIONS_DEFAULT, GAME_RULES_DEFAULT);
}

void lceCreateWorld(LceState& s) {
    MenuState& m = *s.menu;
    m.newWorldType = s.moreFlatWorld ? WORLD_TYPE_FLAT : WORLD_TYPE_OLD;
    char created[64];
    const long long seed = worldSeedFromString(m.newWorldSeed);
    if (!worldListCreate(&m.worlds, m.newWorldName, created, s.gameMode, seed,
                         m.newWorldType, s.moreStructures, s.moreBonusChest,
                         lceHostOptionsOf(s), lceGameRulesOf(s))) {
        s.worldsFull = true;
        return;
    }
    snprintf(m.statusMsg, sizeof(m.statusMsg), "Loading: %s", created);
    m.worldSelected = m.worlds.count - 1;
    texturePackSetForWorld(m.worlds.names[m.worldSelected], texturePackAt(s.packSel)->folder);
    m.findSeedPending = m.newWorldSeed[0] == '\0';
    tutorial::setTutorialMode(false);
    netHostOpen(s.onlineGame ? NET_PORT : 0);
    m.screen = SCREEN_GAME;
    lcePackArtFree();
}

static bool worldIsTutorial(const char* name) {
    char rel[320];
    snprintf(rel, sizeof(rel), "saves/%s/tutorial", name);
    FILE* f = fopen(savePath(rel), "rb");
    if (f) fclose(f);
    return f != 0;
}

void lcePlayTutorial(LceState& s) {
    MenuState& m = *s.menu;
    for (int i = m.worlds.count - 1; i >= 0; i--)
        if (worldIsTutorial(m.worlds.names[i])) worldListDelete(&m.worlds, i);
    char created[64];
    if (!worldListCreate(&m.worlds, "Tutorial", created, 0, 0, WORLD_TYPE_OLD, true)) {
        s.worldsFull = true;
        return;
    }
    const int idx = m.worlds.count - 1;
    char rel[320];
    snprintf(rel, sizeof(rel), "saves/%s/tutorial", m.worlds.names[idx]);
    FILE* f = fopen(savePath(rel), "wb");
    if (f) fclose(f);
    snprintf(rel, sizeof(rel), "saves/%s", m.worlds.names[idx]);
    tutorial::open(savePath(rel));
    if (!tutorial::active()) {
        worldListDelete(&m.worlds, idx);
        return;
    }
    worldListSetSeed(&m.worlds, idx, tutorial::seed());
    s.gameMode = 0;
    snprintf(m.statusMsg, sizeof(m.statusMsg), "Loading: %s", created);
    m.worldSelected = idx;
    m.findSeedPending = false;
    tutorial::setTutorialMode(true);
    m.screen = SCREEN_GAME;
    lcePackArtFree();
}

bool lceStartShowcase(LceState& s) {
    MenuState& m = *s.menu;
    for (int i = m.worlds.count - 1; i >= 0; i--)
        if (strcmp(m.worlds.names[i], "Showcase") == 0) worldListDelete(&m.worlds, i);
    char created[64];
    const int rules = GAME_RULES_DEFAULT & ~(RULE_DAYLIGHT_CYCLE | RULE_MOB_SPAWNING);
    if (!worldListCreate(&m.worlds, "Showcase", created, 1, 0, WORLD_TYPE_FLAT, false, false,
                         HOST_OPTIONS_DEFAULT | HOST_DISABLE_SAVING, rules))
        return false;
    const int idx = m.worlds.count - 1;
    char rel[320];
    snprintf(rel, sizeof(rel), "saves/%s/tutorial", m.worlds.names[idx]);
    FILE* f = fopen(savePath(rel), "wb");
    if (f) fclose(f);
    snprintf(rel, sizeof(rel), "saves/%s", m.worlds.names[idx]);
    tutorial::setDataPath("data/showcase/showcase.dat");
    tutorial::open(savePath(rel));
    if (!tutorial::active()) { worldListDelete(&m.worlds, idx); return false; }
    s.gameMode = 1;
    m.worldSelected = idx;
    m.findSeedPending = false;
    tutorial::setTutorialMode(false);
    m.screen = SCREEN_GAME;
    lcePackArtFree();
    return true;
}

void lceLoadWorld(LceState& s, int index) {
    MenuState& m = *s.menu;
    if (index < 0 || index >= m.worlds.count) return;
    if (m.worlds.gameModes[index] != s.gameMode)
        worldListSetGameMode(&m.worlds, index, s.gameMode);

    const int host = lceHostOptionsOf(s) | (m.worlds.hostOptions[index] & HOST_BEEN_IN_CREATIVE);
    const int rules = lceGameRulesOf(s) | (m.worlds.gameRules[index] & RULE_WEATHER_FIXED);
    if (host != m.worlds.hostOptions[index] || rules != m.worlds.gameRules[index])
        worldListSetOptions(&m.worlds, index, host, rules);
    snprintf(m.statusMsg, sizeof(m.statusMsg), "Loading: %s", m.worlds.names[index]);
    m.worldSelected = index;
    texturePackSetForWorld(m.worlds.names[index], texturePackAt(s.packSel)->folder);
    tutorial::setTutorialMode(false);
    netHostOpen(s.onlineGame ? NET_PORT : 0);
    m.screen = SCREEN_GAME;
    lcePackArtFree();
}

unsigned int lceSelectionSig() {
    const LceState& s = g_lce;
    const int fields[] = {
        (int)s.screen, s.depth, s.mainSel, s.helpSel, (int)s.joinPane, s.joinSel, s.startSel, s.startScroll, s.saveBox, s.saveBoxSel,
        s.loadFocus, s.createField, s.moreSel, (int)s.moreFlatWorld, s.gameMode,
        s.settingsSel, s.settingsPage, s.settingsPageSel, (int)s.confirmReset, (int)s.confirmResetNether, (int)s.worldsFull,
        s.confirmSel, s.howtoSel, s.howtoLine,
    };
    unsigned int h = 2166136261u;
    for (unsigned i = 0; i < sizeof(fields) / sizeof(fields[0]); i++)
        h = (h ^ (unsigned int)fields[i]) * 16777619u;
    return h;
}

void createFormReset(MenuState& s) {
    std::snprintf(s.newWorldName, sizeof(s.newWorldName), "New World");
    s.newWorldSeed[0] = '\0';
    s.newWorldGamemode = 0;
    s.newWorldType = WORLD_TYPE_OLD;
}
