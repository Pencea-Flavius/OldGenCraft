
#include "client/gui/screens/menu.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"

#include "platform/input.h"
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif

namespace {

const float PX = LCE_MORE_X;
const float PY = LCE_MORE_Y;

enum Page { PAGE_WORLD = 0, PAGE_GAME = 1 };

struct Row {
    const char* label;
    const char* desc;
    bool LceState::*field;
    Page page;
    bool gapBefore;
    bool genOnly;
    bool loadOnly;
};

const Row kRows[] = {

    { "Reset Nether",
      "When enabled, the Nether world will be re-generated. This is useful if "
      "you have an older save where Nether Fortresses were not present.",
      &LceState::moreResetNether, PAGE_WORLD, false, false, true },

    { "Reset End",
      "When enabled, The End will be re-generated, with a new Ender Dragon and "
      "its Ender Crystals.",
      &LceState::moreResetEnd, PAGE_WORLD, false, false, true },
    { "Generate Structures",
      "When enabled, structures such as Villages and Strongholds will generate "
      "in the world.",
      &LceState::moreStructures, PAGE_WORLD, false, true, false },
    { "Bonus Chest",
      "When enabled, a chest containing some useful items will be created near "
      "the player spawn point.",
      &LceState::moreBonusChest, PAGE_WORLD, false, true, false },
    { "Superflat World",
      "When enabled, a completely flat world will be generated in the Overworld "
      "and in the Nether.",
      &LceState::moreFlatWorld, PAGE_WORLD, false, true, false },
    { "Disable autosave",
      "Turn off the constant, automatic saving of the world. If you later "
      "choose to save it could take a long time.",
      &LceState::moreDisableSave, PAGE_WORLD, true, false, false },
    { "Trust Players",
      "When disabled, players joining the game cannot build or mine until "
      "authorised.",
      &LceState::moreTrust, PAGE_WORLD, false, false, false },
    { "Fire Spreads",
      "When enabled, fire may spread to nearby flammable blocks.",
      &LceState::moreFireSpreads, PAGE_WORLD, false, false, false },
    { "TNT Explodes", "When enabled, TNT will explode when activated.",
      &LceState::moreTnt, PAGE_WORLD, false, false, false },

    { "Online Game", "When enabled, the game will be an online game.",
      &LceState::onlineGame, PAGE_GAME, false, false, false },
    { "Invite Only", "When enabled, only invited players can join.",
      &LceState::moreInviteOnly, PAGE_GAME, false, false, false },
    { "Allow friends of friends",
      "When enabled, friends of people on your Friends List can join the game.",
      &LceState::moreAllowFoF, PAGE_GAME, false, false, false },
    { "Player vs Player",
      "When enabled, players can inflict damage on other players. Only affects "
      "Survival mode.",
      &LceState::morePvp, PAGE_GAME, false, false, false },
    { "Host Privileges",
      "When enabled, the host can toggle their ability to fly, disable "
      "exhaustion, and make themselves invisible from the in-game menu.",
      &LceState::moreHostPriv, PAGE_GAME, false, false, false },
    { "Daylight Cycle", "Whether the daylight cycle and moon phases progress.",
      &LceState::moreDaylight, PAGE_GAME, false, false, false },
    { "Keep Inventory", "Whether players keep their inventory after death.",
      &LceState::moreKeepInv, PAGE_GAME, false, false, false },
    { "Mob Spawning", "Whether mobs spawn naturally.",
      &LceState::moreMobSpawn, PAGE_GAME, false, false, false },
    { "Mob Griefing", "Whether mobs can pick up, place or destroy blocks.",
      &LceState::moreMobGrief, PAGE_GAME, false, false, false },
    { "Mob Loot", "Whether mobs drop items when they die.",
      &LceState::moreMobLoot, PAGE_GAME, false, false, false },
    { "Tile Drops", "Whether blocks drop items when they are broken.",
      &LceState::moreTileDrops, PAGE_GAME, false, false, false },
    { "Natural Regeneration",
      "Whether players regenerate health naturally when their hunger is full.",
      &LceState::moreNaturalRegen, PAGE_GAME, false, false, false },
};
const int kRowCount = (int)(sizeof(kRows) / sizeof(kRows[0]));

const int SEED_INDEX = 0;

const char* const kPageName[2] = { "World Options", "Game Options" };
const char* const kSeedDesc =
    "Enter a seed to generate the same terrain again. Leave blank for a random "
    "world.";

bool rowOnPage(const Row& r, const LceState& s) {
    if (r.page != (Page)s.morePage) return false;
    if (r.genOnly && !s.moreGenerate) return false;
    if (r.loadOnly && s.moreGenerate) return false;
    return true;
}

bool hasSeed(const LceState& s) {
    return s.morePage == PAGE_WORLD && s.moreGenerate;
}

bool rowEnabled(const Row& r) {
    return r.field != &LceState::onlineGame && r.field != &LceState::moreInviteOnly &&
           r.field != &LceState::moreAllowFoF && r.field != &LceState::morePvp &&
           r.field != &LceState::moreTrust;
}

int rowForIndex(const LceState& s, int index) {
    int at = hasSeed(s) ? 1 : 0;
    for (int i = 0; i < kRowCount; i++) {
        if (!rowOnPage(kRows[i], s)) continue;
        if (at == index) return i;
        at++;
    }
    return -1;
}

int indexCount(const LceState& s) {
    int n = hasSeed(s) ? 1 : 0;
    for (int i = 0; i < kRowCount; i++)
        if (rowOnPage(kRows[i], s)) n++;
    return n;
}

bool indexEnabled(const LceState& s, int index) {
    if (hasSeed(s) && index == SEED_INDEX) return true;
    const int r = rowForIndex(s, index);
    return r >= 0 && rowEnabled(kRows[r]);
}

int nextEnabled(const LceState& s, int from, int dir) {
    const int n = indexCount(s);
    for (int i = from + dir; i >= 0 && i < n; i += dir)
        if (indexEnabled(s, i)) return i;
    return from;
}

const char* descFor(const LceState& s) {
    if (hasSeed(s) && s.moreSel == SEED_INDEX) return kSeedDesc;
    const int r = rowForIndex(s, s.moreSel);
    return r < 0 ? "" : kRows[r].desc;
}

void drawTabLabel(float x, float top, float visible, const char* label) {
    lceTextFlatCentered(x + LCE_MORE_TAB_W * 0.5f,
                        top + (visible - LCE_TEXT_H) * 0.5f, label,
                        LCE_PANEL_TEXT, LCE_TEXT_1);
}

void drawTabBack(float x, float toward, const char* label) {
    const float top = PY - LCE_MORE_TAB_H + LCE_MORE_TAB_INSET;
    const float bx = toward < x ? x - LCE_MORE_TAB_OVER : x;
    lceNinePatch(LA_PANEL_X, LA_PANEL_Y, LA_PANEL_CELL, bx, top,
                 LCE_MORE_TAB_W + LCE_MORE_TAB_OVER, PY - top + LCE_MORE_TAB_LAP,
                 LCE_MORE_TAB_OFF);

    drawTabLabel(x, top, PY - top, label);
}

void drawTabFront(float x, const char* label) {
    const float top = PY - LCE_MORE_TAB_H;
    lceNinePatch(LA_PANEL_X, LA_PANEL_Y, LA_PANEL_CELL, x, top,
                 LCE_MORE_TAB_W, LCE_MORE_TAB_H + LCE_MORE_TAB_LAP, LCE_WHITE);

    const float h = LCE_MORE_TAB_LAP + 1.0f;
    lceFill(x, PY, LCE_MORE_TAB_W, h, LCE_PANEL_FILL);
    if (x <= PX) {
        lceFill(x, PY, 1.0f, h, LCE_PANEL_OUTLINE);
        lceFill(x + 1.0f, PY, 2.0f, h, LCE_PANEL_LIT);
    } else {
        const float r = x + LCE_MORE_TAB_W;
        lceFill(r - 3.0f, PY, 2.0f, h, LCE_PANEL_SHADE);
        lceFill(r - 1.0f, PY, 1.0f, h, LCE_PANEL_OUTLINE);
    }

    const bool corner = x <= PX;
    const float cx = corner ? x + LCE_MORE_TAB_W - LCE_PANEL_EDGE : x;
    if (corner) {
        lceFill(cx, PY, 2.0f, 1.0f, LCE_PANEL_SHADE);
        lceFill(cx + 2.0f, PY, 1.0f, 1.0f, LCE_PANEL_OUTLINE);
    } else {
        lceFill(cx, PY, 1.0f, 1.0f, LCE_PANEL_OUTLINE);
        lceFill(cx + 1.0f, PY, 2.0f, 1.0f, LCE_PANEL_LIT);
    }
    if (corner) {
        lceFill(cx, PY + 1.0f, 2.0f, 1.0f, LCE_PANEL_SHADE);
        lceFill(cx + 2.0f, PY + 1.0f, 1.0f, 1.0f, LCE_PANEL_LIT);
        lceFill(cx, PY + 2.0f, 1.0f, 1.0f, LCE_PANEL_SHADE);
        lceFill(cx + 1.0f, PY + 2.0f, 2.0f, 1.0f, LCE_PANEL_LIT);
    } else {

        lceFill(cx, PY + 1.0f, LCE_PANEL_EDGE, 2.0f, LCE_PANEL_LIT);
    }

    drawTabLabel(x, top, PY - top, label);
}

class MoreOptionsScreen : public LceScreen {
public:
    void renderContent(LceState& s);
    void handleInput(LceState& s, unsigned int pressed, unsigned int held);
};

void MoreOptionsScreen::renderContent(LceState& s) {

    {
#if defined(PLATFORM_3DS)
    const CtrTop top;
    const float descX = lceSnap((LCE_SCREEN_W - LCE_MORE_DESC_W) * 0.5f);
#else
    const float descX = LCE_MORE_DESC_X;
#endif
    lceTextPanel(descX, LCE_MORE_DESC_Y, LCE_MORE_DESC_W,
                 LCE_MORE_DESC_H);
    lceTextWrapped(descX + LCE_MORE_DESC_PAD,
                   LCE_MORE_DESC_Y + LCE_MORE_DESC_PAD,
                   LCE_MORE_DESC_W - 2.0f * LCE_MORE_DESC_PAD,
                   LCE_MORE_DESC_LINE, descFor(s), LCE_TEXT_COL);
    }

    const float tabX[2] = { PX, PX + LCE_MORE_TAB_W };
    drawTabBack(tabX[1 - s.morePage], tabX[s.morePage],
                kPageName[1 - s.morePage]);
    lcePanel(PX, PY, LCE_MORE_W, LCE_MORE_H);
    drawTabFront(tabX[s.morePage], kPageName[s.morePage]);
#if defined(MENU_POINTER)

    inputPcWidget(tabX[1 - s.morePage], PY - LCE_MORE_TAB_H + LCE_MORE_TAB_INSET, LCE_MORE_TAB_W,
                  LCE_MORE_TAB_H - LCE_MORE_TAB_INSET, false, PC_WIDGET_TAB);
#endif

    const float rx = PX + LCE_MORE_ROW_X;
    int index = 0;
    float y = PY + LCE_MORE_ROW_Y0;

    if (hasSeed(s)) {
        lceEditBox(rx, PY + LCE_MORE_SEED_Y, LCE_MORE_ROW_W, LCE_MORE_SEED_H,
                   "Seed for the World Generator", s.menu->newWorldSeed, "",
                   s.moreSel == SEED_INDEX);
        lceTextFlat(rx, PY + LCE_MORE_INFO_Y, "Leave blank for a random seed",
                    LCE_PANEL_DIM, LCE_TEXT_1);
        index = 1;
        y = PY + LCE_MORE_WORLD_Y0;
    }

    for (int i = 0; i < kRowCount; i++) {
        if (!rowOnPage(kRows[i], s)) continue;
        if (kRows[i].gapBefore) y += LCE_MORE_GAP;

        const bool live = rowEnabled(kRows[i]);
        lceCheckRow(rx, y, kRows[i].label, live && s.*(kRows[i].field),
                    s.moreSel == index, live);
        y += LCE_CHECK_H;
        index++;
    }

    lceTooltips("Select", "Back", 0, 0, kPageName[1 - s.morePage], 0, 0, 0, 0,
                s.padHeld);
}

void MoreOptionsScreen::handleInput(LceState& s, unsigned int pressed,
                                    unsigned int held) {
    (void)held;

    if (pressed & BTN_CIRCLE) { lceGoBack(s); return; }

    if (pressed & BTN_UP)   s.moreSel = nextEnabled(s, s.moreSel, -1);
    if (pressed & BTN_DOWN) s.moreSel = nextEnabled(s, s.moreSel, +1);

    if (pressed & (BTN_LTRIGGER | BTN_RTRIGGER)) {
        s.morePage = 1 - s.morePage;
        s.moreSel = indexEnabled(s, 0) ? 0 : nextEnabled(s, 0, +1);
    }

    if (pressed & (BTN_CROSS | BTN_LEFT | BTN_RIGHT)) {
        if (hasSeed(s) && s.moreSel == SEED_INDEX) {
            if (pressed & BTN_CROSS) startOsk(OSK_TARGET_WORLD_SEED, "Seed:", s.menu->newWorldSeed, 60);
            return;
        }
        const int r = rowForIndex(s, s.moreSel);
        if (r < 0 || !rowEnabled(kRows[r])) return;
        bool& v = s.*(kRows[r].field);
        v = !v;

        if (kRows[r].field == &LceState::onlineGame && !v) {
            s.moreInviteOnly = false;
            s.moreAllowFoF = false;
        }
    }
}

MoreOptionsScreen s_screen;

}

LceScreen& lceMoreOptionsScreen() { return s_screen; }
