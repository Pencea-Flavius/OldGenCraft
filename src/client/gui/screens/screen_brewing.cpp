
#include "net/net_game.h"
#include "world/level/local_players.h"
#include "client/achievements.h"
#include <cmath>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/player/player.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/audio/sound.h"
#include "world/level/level.h"
#include "world/level/tile/entity/brewing_stand_tile_entity.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "world/item/alchemy/potion_brewing.h"
#include "world/entity/local_player.h"
#include "client/gui/game_hints.h"
#include "client/gui/game_hints.h"

extern Level g_level;

enum { G_BOTTLE1, G_BOTTLE2, G_BOTTLE3, G_ING, G_INV, G_USE };

UI_DIM(ART_X, UI_BIG ? 56.0f : 46.0f);
UI_DIM(ART_Y, UI_BIG ? 17.0f : 20.0f);
UI_DIM(AK, UI_BIG ? 0.5f : 1.0f);

#if defined(PLATFORM_3DS)
static const LceGrid kGrids[] = {
    { BREW_BOTTLE_START,     1, 1, 218.0f, 52.0f, CTR_CELL, true },
    { BREW_BOTTLE_START + 1, 1, 1, 182.0f, 71.0f, CTR_CELL, true },
    { BREW_BOTTLE_START + 2, 1, 1, 218.0f, 89.0f, CTR_CELL, true },
    { BREW_INGREDIENT,       1, 1,  90.0f, 71.0f, CTR_CELL, true },
    { BREW_SLOT_START,       9, 3, CTR_BAR_X, 132.0f, CTR_CELL, false },
    { BREW_USE_START,        9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false },
};
#else
static const LceGrid kGrids[] = {
    { BREW_BOTTLE_START,     1, 1, ART_X +  0.0f, ART_Y + 58.0f, 36.0f, true, true },
    { BREW_BOTTLE_START + 1, 1, 1, ART_X + 46.0f, ART_Y + 72.0f, 36.0f, true, true },
    { BREW_BOTTLE_START + 2, 1, 1, ART_X + 92.0f, ART_Y + 58.0f, 36.0f, true, true },
    { BREW_INGREDIENT,       1, 1, ART_X + 46.0f, ART_Y +  0.0f, 36.0f, true, true },

    { BREW_SLOT_START,       9, 3,  11.0f, 145.0f, 22.0f, false },
    { BREW_USE_START,        9, 1,  11.0f, 216.0f, 22.0f, false },
};
LARGE_GRIDS(kGridsLarge,
    { BREW_BOTTLE_START, 1, 1, 56.0f, 17.0f + 29.0f, 18.0f, true, true },
    { BREW_BOTTLE_START + 1, 1, 1, 56.0f + 23.0f, 17.0f + 36.0f, 18.0f, true, true },
    { BREW_BOTTLE_START + 2, 1, 1, 56.0f + 46.0f, 17.0f + 29.0f, 18.0f, true, true },
    { BREW_INGREDIENT, 1, 1, 56.0f + 23.0f, 17.0f, 18.0f, true, true },
    { BREW_SLOT_START, 9, 3, 7.0f, 83.0f, 18.0f, false },
    { BREW_USE_START, 9, 1, 7.0f, 141.0f, 18.0f, false });
#endif

UI_DIM(BG_X, ART_X);
UI_DIM(BG_Y, ART_Y);
UI_DIM(ARROW_X, ART_X + (UI_BIG ? 43.0f : 85.0f));
UI_DIM(ARROW_Y, ART_Y - (UI_BIG ? 0.0f : 1.0f));
UI_DIM(BUB_X, ART_X + (UI_BIG ? 9.0f : 18.0f));
UI_DIM(BUB_Y, ART_Y - (UI_BIG ? 0.0f : 1.0f));

static const int BOTTLE1_SLOT_UP_OFFSET = 3, BOTTLE1_SLOT_DOWN_OFFSET = 3;
static const int BOTTLE2_SLOT_UP_OFFSET = 4, BOTTLE2_SLOT_DOWN_OFFSET = 4;
static const int BOTTLE3_SLOT_UP_OFFSET = 5, BOTTLE3_SLOT_DOWN_OFFSET = 5;
static const int INGREDIENT_SLOT_DOWN_OFFSET = 5;

static BrewingStandTileEntity* s_stand = nullptr;
PLAYER_STATE(s_stand)
static int s_bx, s_by, s_bz;
PLAYER_STATE(s_bx) PLAYER_STATE(s_by) PLAYER_STATE(s_bz)

static Texture s_art;
static signed char s_artState = 0;

struct LceBrewingScreen : LceContainerScreen {
    LceBrewingScreen()
        : LceContainerScreen(220.0f, 245.0f, kGrids, 6, G_INV, G_USE, G_USE) { LARGE(176.0f, 166.0f, kGridsLarge); }

    void initMenu(ContainerMenu& m) { brewingMenuInit(m); }
    int tutorialState() const { return HINT_STATE_BREWING; }
    void setClosed() { s_stand = nullptr; }

    bool valid() {
        if (!s_stand) return false;
        if (g_level.getTileEntity(s_bx, s_by, s_bz) != s_stand) { s_stand = nullptr; return false; }
        return s_stand->stillValid(g_level.player);
    }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g, off = 0;
        switch (g) {
            case G_BOTTLE1:
                if (dir == TAP_UP) ng = G_ING;
                else if (dir == TAP_DOWN) { ng = G_INV; off = BOTTLE1_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_LEFT) ng = G_BOTTLE3;
                else if (dir == TAP_RIGHT) ng = G_BOTTLE2;
                break;
            case G_BOTTLE2:
                if (dir == TAP_UP) ng = G_ING;
                else if (dir == TAP_DOWN) { ng = G_INV; off = BOTTLE2_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_LEFT) ng = G_BOTTLE1;
                else if (dir == TAP_RIGHT) ng = G_BOTTLE3;
                break;
            case G_BOTTLE3:
                if (dir == TAP_UP) ng = G_ING;
                else if (dir == TAP_DOWN) { ng = G_INV; off = BOTTLE3_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_LEFT) ng = G_BOTTLE2;
                else if (dir == TAP_RIGHT) ng = G_BOTTLE1;
                break;
            case G_ING:
                if (dir == TAP_UP) { ng = G_USE; off = INGREDIENT_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_DOWN) ng = G_BOTTLE2;
                break;
            case G_INV:
                if (dir == TAP_DOWN) ng = G_USE;
                else if (dir == TAP_UP) {
                    if (*tx <= BOTTLE1_SLOT_UP_OFFSET) ng = G_BOTTLE1;
                    else if (*tx <= BOTTLE2_SLOT_UP_OFFSET) ng = G_BOTTLE2;
                    else if (*tx >= BOTTLE3_SLOT_UP_OFFSET) ng = G_BOTTLE3;
                }
                break;
            case G_USE:
                if (dir == TAP_UP) ng = G_INV;
                else if (dir == TAP_DOWN) ng = G_ING;
                break;
        }
        updateSlotPosition(g, ng, dir, tx, ty, off);
        return ng;
    }

    void click(int slot, int button, bool quick) {
        ItemInstance before[3];
        for (int i = 0; i < 3; ++i) before[i] = menu.slots[BREW_BOTTLE_START + i];
        LceContainerScreen::click(slot, button, quick);
        for (int i = 0; i < 3; ++i) {
            const ItemInstance& now = menu.slots[BREW_BOTTLE_START + i];
            if (!before[i].isNull() && (now.isNull() || now.id != before[i].id || now.data != before[i].data))
            {
                hintsOnCrafted(before[i].id, before[i].data);

                if (before[i].id == ITEM_POTION && before[i].data > 0) achievementAward(ACH_POTION);
            }
        }
    }

    void loadOwn() {
        for (int i = BREW_BOTTLE_START; i <= BREW_INGREDIENT; ++i) {
            menu.slots[i] = s_stand->items[i];
            if (menu.slots[i].isNull()) menu.slots[i].setNull();
        }
    }
    void writeOwn(int i) {
        ItemInstance now = menu.slots[i];
        s_stand->setItem(i, now.isNull() ? nullptr : &now);
    }

#if defined(PLATFORM_3DS)
    ItemInstance topItem() { return ItemInstance(ITEM_BREWING_STAND, 1, 0); }
    void drawEmptySlot(MenuState& s, int i, float x, float y) {
        if (i < BREW_INGREDIENT) drawGuiItem(s.font, ItemInstance(ITEM_GLASS_BOTTLE, 1, 0), x, y, 32, 0x70000000u);
    }
#endif
    void drawUnder(MenuState& s) {
        drawTitle(s, "Brewing Stand");
        drawGridLabel(s, G_INV, "Inventory");
        if (s_artState == 0) s_artState = textureLoad16("data/images/gui/brewing.png", &s_art, TEX_FMT_5551) ? 1 : -1;
#if defined(PLATFORM_3DS)
        const int left = s_stand->getBrewTime();

        static const float kPipe[7][4] = { { 122, 75, 56, 6 }, { 173, 56, 6, 25 }, { 173, 56, 46, 6 }, { 122, 84, 61, 6 },
                                           { 122, 94, 56, 6 }, { 172, 94, 6, 24 }, { 172, 112, 47, 6 } };
        for (int pass = 0; pass < 3; pass++)
            for (const float* p : kPipe)
                guiFill(px0 + p[0] + (pass > 0), py0 + p[1] + (pass > 0), p[2] - (pass > 0), p[3] - (pass > 0) - (pass > 1),
                        pass == 0 ? 0xFF383838u : pass == 1 ? 0xFFFFFFFFu : 0xFF8B8B8Bu);
        const int all = PotionBrewing::BREWING_TIME_SECONDS * 20;
        ctrArrow(px0 + 134, py0 + 110, 32, CTR_DARK, 1, 1);
        if (left > 0) ctrArrow(px0 + 134, py0 + 110, 32, CTR_GREEN, (float)(all - left) / all, 1);
        if (s_artState < 0) return;
        textureBind(&s_art);
        const float ux = px0 + 63, uy = py0 + 58;
        spriteDraw(&s_art, ux, uy, 24.0f, 56.0f, 170.0f, 0.0f, 24.0f, 56.0f, 0xFFFFFFFFu);
        const int up = left > 0 ? (left / 2) % 7 * 56 / 7 : 0;
        if (up > 0) spriteDraw(&s_art, ux, uy + 56 - up, 24.0f, up, 220.0f, (float)up, -24.0f, -(float)up, 0xFFFFFFFFu);
        return;
#endif
        if (s_artState < 0) return;
        textureBind(&s_art);
        spriteDraw(&s_art, floorf(px0 + BG_X), floorf(py0 + BG_Y), 128.0f * AK, 108.0f * AK, 0.0f, 0.0f, 128.0f, 108.0f, 0xFFFFFFFFu);

        const float ax = floorf(px0 + ARROW_X), ay = floorf(py0 + ARROW_Y);
        spriteDraw(&s_art, ax, ay, 18.0f * AK, 56.0f * AK, 130.0f, 0.0f, 18.0f, 56.0f, 0xFFFFFFFFu);
        const int brewTime = s_stand->getBrewTime();
        if (brewTime > 0) {
            const int total = PotionBrewing::BREWING_TIME_SECONDS * 20;
            int h = (int)(56.0f * (total - brewTime) / total + 0.5f);
            if (h > 0) spriteDraw(&s_art, ax, ay, 18.0f * AK, h * AK, 150.0f, 0.0f, 18.0f, (float)h, 0xFFFFFFFFu);
        }

        const float bx = floorf(px0 + BUB_X), by = floorf(py0 + BUB_Y);
        spriteDraw(&s_art, bx, by, 24.0f * AK, 56.0f * AK, 170.0f, 0.0f, 24.0f, 56.0f, 0xFFFFFFFFu);
        static const int STEP[7] = { 0, 30, 25, 20, 15, 10, 5 };
        const int value = brewTime > 0 ? STEP[(brewTime / 2) % 7] : 0;
        const int bh = value * 56 / 30;
        if (bh > 0)
            spriteDraw(&s_art, bx, by + (56.0f - bh) * AK, 24.0f * AK, bh * AK, 196.0f + 24.0f, (float)bh, -24.0f, -(float)bh, 0xFFFFFFFFu);
    }
};

static LceBrewingScreen s_screen;
PLAYER_STATE(s_screen)

void guiOpenBrewingStand(BrewingStandTileEntity* te) {
    if (!te) return;
    s_stand = te;
    s_bx = te->x; s_by = te->y; s_bz = te->z;
    s_screen.openAsBlockScreen();
    uiSound(UI_SFX_PRESS);
    if (g_netClient) netOpened(te);
}
