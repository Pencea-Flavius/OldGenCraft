
#include "world/level/local_players.h"
#include "client/achievements.h"
#include <cmath>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/player/player.h"
#include "platform/audio/sound.h"
#include "world/level/level.h"
#include "world/Container.h"
#include "world/entity/local_player.h"

extern Level g_level;
extern bool g_chestOpen;

enum { G_CHEST, G_INV, G_USE };

#if defined(PLATFORM_3DS)

#define HALVES(n) { { 0, 3, 5, 41, 67, CTR_CELL, false }, { n, 3, 5, 178, 67, CTR_CELL, false }, { n + 27, 9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false } }
static const LceGrid kSmall[] = HALVES(27), kLarge[] = HALVES(54);
#define ROW(n, x) { { 0, n, 1, x, 72, CTR_CELL, false }, { n, 9, 3, CTR_BAR_X, 132, CTR_CELL, false }, { n + 27, 9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false } }
static const LceGrid kTrap[] = ROW(9, 8), kHopper[] = ROW(5, 76);
#else

static const LceGrid kSmall[] = {
    {  0, 9, 3, 10.0f,  25.0f, 22.0f, false },
    { 27, 9, 3, 10.0f, 112.0f, 22.0f, false },
    { 54, 9, 1, 10.0f, 188.0f, 22.0f, false },
};
LARGE_GRIDS(kSmallLarge,
    { 0, 9, 3, 7.0f, 17.0f, 18.0f, false },
    { 27, 9, 3, 7.0f, 85.0f, 18.0f, false },
    { 54, 9, 1, 7.0f, 143.0f, 18.0f, false });

static const LceGrid kLarge[] = {
    {  0, 9, 6, 9.0f,  21.0f, 18.0f, false },
    { 54, 9, 3, 9.0f, 153.0f, 18.0f, false },
    { 81, 9, 1, 9.0f, 213.0f, 18.0f, false },
};
LARGE_GRIDS(kLargeLarge,
    { 0, 9, 6, 7.0f, 15.0f, 18.0f, false },
    { 54, 9, 3, 7.0f, 125.0f, 18.0f, false },
    { 81, 9, 1, 7.0f, 182.0f, 18.0f, false });

static const LceGrid kTrap[] = {
    {  0, 3, 3, 77.0f,  30.0f, 22.0f, false },
    {  9, 9, 3, 11.0f, 129.0f, 22.0f, false },
    { 36, 9, 1, 11.0f, 203.0f, 22.0f, false },
};
LARGE_GRIDS(kTrapLarge,
    { 0, 3, 3, 61.0f, 16.0f, 18.0f, false },
    { 9, 9, 3, 7.0f, 83.0f, 18.0f, false },
    { 36, 9, 1, 7.0f, 141.0f, 18.0f, false });

static const LceGrid kHopper[] = {
    {  0, 5, 1, 55.0f,  30.0f, 22.0f, false },
    {  5, 9, 3, 11.0f,  85.0f, 22.0f, false },
    { 32, 9, 1, 11.0f, 159.0f, 22.0f, false },
};
LARGE_GRIDS(kHopperLarge,
    { 0, 5, 1, 43.0f, 19.0f, 18.0f, false },
    { 5, 9, 3, 7.0f, 50.0f, 18.0f, false },
    { 32, 9, 1, 7.0f, 108.0f, 18.0f, false });
#endif

static Container* s_container = nullptr;
PLAYER_STATE(s_container)
static int s_size;
PLAYER_STATE(s_size)
static std::string s_title;
PLAYER_STATE(s_title)

static void containerDestroyed(Container* c) {
    if (c == s_container) s_container = nullptr;
#if MAX_LOCAL_PLAYERS > 1
    if (c == s_container_theirs.other) s_container_theirs.other = nullptr;
#endif
}

struct LceChestScreen : LceContainerScreen {
    int size;

    LceChestScreen(const LceGrid* g, float w, float h, int n)
        : LceContainerScreen(w, h, g, 3, G_INV, G_USE, G_USE),
          size(n) {}

    void initMenu(ContainerMenu& m) { chestMenuInit(m, size); }

    void setClosed() {
        achievementsOnContainerClosed(s_container);
        if (s_container) s_container->stopOpen();
        s_container = nullptr;
        g_chestOpen = false;
    }

    bool valid() {
        if (!s_container) return false;
        if (s_container->getContainerSize() != s_size) return false;
        return s_container->stillValid(g_level.player);
    }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g;
        if (dir == TAP_DOWN) ng = g == G_CHEST ? G_INV : g == G_INV ? G_USE : G_CHEST;
        if (dir == TAP_UP)   ng = g == G_CHEST ? G_USE : g == G_INV ? G_CHEST : G_INV;
        updateSlotPosition(g, ng, dir, tx, ty, 0);
        return ng;
    }

    void loadOwn() {
        const int n = s_container->getContainerSize();
        for (int i = 0; i < n; ++i) {
            ItemInstance* it = s_container->getItem(i);
            menu.slots[i] = it ? *it : ItemInstance();
            if (menu.slots[i].isNull()) menu.slots[i].setNull();
        }
    }
    void writeOwn(int i) {
        ItemInstance now = menu.slots[i];
        s_container->setItem(i, now.isNull() ? nullptr : &now);
    }

#if defined(PLATFORM_3DS)
    ItemInstance topItem() {
        const int id = size == 5 ? BLOCK_HOPPER : size > 9 ? (s_title == "Ender Chest" ? BLOCK_ENDER_CHEST : BLOCK_CHEST)
                     : s_title == "Dropper" ? BLOCK_DROPPER : BLOCK_DISPENSER;
        return ItemInstance(id, 1, 0);
    }
    int gridRows(int g) const { return size <= 9 || g > 1 ? LceContainerScreen::gridRows(g) : g ? 9 : size / 3; }
    void clickPanel(float x, float y, int button, bool) {
        x -= px0; y -= py0;
        if (button || size <= 9 || y < 98 || y >= 199) return;
        const int g = x < 37 ? 0 : x >= 283 ? 1 : 2;
        scrollGrid(g, y < 148 ? -5 : 5);
    }
    void drawUnder(MenuState& s) {
        drawTitle(s, s_title.c_str());
        if (size <= 9) return;
        guiFill(px0 + 159, py0 + 42, 2, 198, 0xFF000000u);
        for (int g = 0; g < 2; g++)
            ctrScroll(px0 + (g ? 283 : 4), py0 + 98, 101, gridTop[g] > 0, gridTop[g] + 5 < gridRows(g));
    }
#else
    void drawUnder(MenuState& s) {

        if (size <= 9) drawGridLabel(s, G_CHEST, s_title.c_str());
        else           drawTitle(s, s_title.c_str());
        if (!UI_BIG || size != 54) drawGridLabel(s, G_INV, "Inventory");
    }
#endif
};

static LceChestScreen s_small(kSmall, 218.0f, 220.0f, 27);
static LceChestScreen s_large(kLarge, 180.0f, 239.0f, 54);
static LceChestScreen s_trap(kTrap, 220.0f, 237.0f, 9);
static LceChestScreen s_hopper(kHopper, 220.0f, 193.0f, 5);
PLAYER_STATE(s_small) PLAYER_STATE(s_large) PLAYER_STATE(s_trap) PLAYER_STATE(s_hopper)
#if defined(PLATFORM_TV)
static const struct ChestsLarge {
    ChestsLarge() {
        s_small.large(176.0f, 168.0f, kSmallLarge);
        s_large.large(176.0f, 206.0f, kLargeLarge);
        s_trap.large(176.0f, 166.0f, kTrapLarge);
        s_hopper.large(176.0f, 133.0f, kHopperLarge);
    }
} s_chestsLarge;
#endif

static LceChestScreen& active() {
    return s_size == 54 ? s_large : s_size == 9 ? s_trap : s_size == 5 ? s_hopper : s_small;
}

Screen& lceChestScreen() { return active(); }
bool lceChestScreenIs(const Screen* s) { return s == &s_small || s == &s_large || s == &s_trap || s == &s_hopper; }

void lceChestOpen(Container* c) {
    Container::onDestroyed = containerDestroyed;
    s_container = c;
    s_size = c->getContainerSize();
    s_title = c->getName();
    c->startOpen();
    active().reopen();
    g_chestOpen = true;
}

bool g_chestOpen = false;
PLAYER_STATE(g_chestOpen)

void chestClose() {
    lceChestRemoved();
    g_chestOpen = false;
}

void lceChestRemoved() {
    active().removed();
    if (s_container) s_container->stopOpen();
    s_container = nullptr;
}
int lceChestHints(ButtonHint* h) { return active().hints(h); }
