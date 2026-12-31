
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include <cmath>

#include "client/achievements.h"
#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/gui/hud.h"
#include "client/gui/strings.h"
#include "gpu/sprite.h"
#include "platform/audio/sound.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/crafting/firework_recipe.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/tile/tile_gui_hooks.h"

extern Level g_level;

enum { S_GRID = 0, S_RESULT = 9, S_INV = 10, S_USE = 37, S_END = 46 };
enum { G_GRID, G_RESULT, G_INV, G_USE };
#if defined(PLATFORM_3DS)
static const float CELL = 27.0f;
static const LceGrid kGrids[] = {
    { S_GRID,   3, 3,  60.0f, 47.0f, CELL, false },
    { S_RESULT, 1, 1, 220.0f, 70.0f, CTR_CELL, false },
    { S_INV,    9, 3, CTR_BAR_X, 132.0f, CTR_CELL, false },
    { S_USE,    9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false },
};
#else
UI_DIM(CELL, UI_BIG ? 18.0f : 22.0f);
static const LceGrid kGrids[] = {
    { S_GRID,   3, 3,  40.0f, 37.0f, CELL, false },
    { S_RESULT, 1, 1, 157.0f, 54.0f, 33.0f, false },
    { S_INV,    9, 3,  11.0f, 137.0f, 22.0f, false },
    { S_USE,    9, 1,  11.0f, 212.0f, 22.0f, false },
};
LARGE_GRIDS(kGridsLarge,
    { S_GRID, 3, 3, 29.0f, 16.0f, 18.0f, false },
    { S_RESULT, 1, 1, 119.0f, 30.0f, 26.0f, false },
    { S_INV, 9, 3, 7.0f, 83.0f, 18.0f, false },
    { S_USE, 9, 1, 7.0f, 141.0f, 18.0f, false });
#endif

static ItemInstance s_grid[9], s_result;
PLAYER_STATE(s_grid) PLAYER_STATE(s_result)

static bool quickMove(ContainerMenu& m, int s) {
    ItemInstance& stack = m.slots[s];
    if (stack.isNull()) return false;
    const int before = stack.count;
    bool ok;
    if (s < S_INV) ok = m.moveItemStackTo(stack, S_INV, S_END, s == S_RESULT);
    else           ok = fireworkIngredient(stack) && m.moveItemStackTo(stack, S_GRID, S_RESULT, false);
    if (stack.count <= 0) stack.setNull();
    return ok && (stack.isNull() || stack.count != before);
}

struct FireworksScreen : LceContainerScreen {
    FireworksScreen() : LceContainerScreen(220.0f, 245.0f, kGrids, 4, G_INV, G_USE, G_GRID) { LARGE(176.0f, 166.0f, kGridsLarge); }

    bool valid() { return craftTableStillThere(); }
    void initMenu(ContainerMenu& m) {
        m.count = 0;
        for (int i = 0; i < S_END; i++) m.addSlot(i == S_RESULT ? ContainerMenu::RULE_OUTPUT : ContainerMenu::RULE_ANY);
        m.carried.setNull();
        m.quickMoveStack = quickMove;
    }

    void setClosed() {
        for (int i = 0; i < 9; i++) {
            if (!s_grid[i].isNull() && g_level.player && !g_level.player->inventory->add(s_grid[i]))
                g_level.player->drop(new ItemInstance(s_grid[i]));
            s_grid[i].setNull();
        }
        s_result.setNull();
    }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g, off = 0;
        switch (g) {
            case G_GRID:
                if (dir == TAP_LEFT || dir == TAP_RIGHT) ng = G_RESULT;
                else if (dir == TAP_UP)   { ng = G_USE; off = -1; }
                else if (dir == TAP_DOWN) { ng = G_INV; off = -1; }
                break;
            case G_RESULT:
                if (dir == TAP_LEFT || dir == TAP_RIGHT) ng = G_GRID;
                else if (dir == TAP_UP)   { ng = G_USE; off = -6; }
                else if (dir == TAP_DOWN) { ng = G_INV; off = -6; }
                break;
            case G_INV:
                if (dir == TAP_DOWN) ng = G_USE;
                else if (dir == TAP_UP) { ng = *tx >= 5 ? G_RESULT : G_GRID; off = *tx >= 5 ? 6 : 1; }
                break;
            case G_USE:
                if (dir == TAP_UP) ng = G_INV;
                else if (dir == TAP_DOWN) { ng = *tx >= 5 ? G_RESULT : G_GRID; off = *tx >= 5 ? 6 : 1; }
                break;
        }
        updateSlotPosition(g, ng, dir, tx, ty, off);
        return ng;
    }

    void loadOwn() {
        for (int i = 0; i < 9; i++) menu.slots[i] = s_grid[i];
        menu.slots[S_RESULT] = s_result;
    }
    void writeOwn(int i) {
        if (i < 9) s_grid[i] = menu.slots[i];
        else if (i == S_RESULT) {
            const ItemInstance& now = menu.slots[S_RESULT];
            if (now.isNull() || now.count < s_result.count) {
                for (int k = 0; k < 9; k++)
                    if (!s_grid[k].isNull()) s_grid[k].remove(1);
                achievementsOnCrafted(s_result.id);
                uiSound(UI_SFX_CRAFT);
            }
        } else return;
        fireworkAssemble(s_grid, &s_result);
    }
#if defined(PLATFORM_3DS)
    ItemInstance topItem() { return ItemInstance(BLOCK_CRAFTING_TABLE, 1, 0); }
#endif
    void drawUnder(MenuState& s) {
        drawTitle(s, "Fireworks");
        drawGridLabel(s, G_INV, "Inventory");
#if defined(PLATFORM_3DS)
        ctrArrow(px0 + 158, py0 + 86, 44, s_result.isNull() ? CTR_DARK : CTR_GREEN);
        return;
#endif
        textureBind(&s.guiAtlas);
        spriteDraw(&s.guiAtlas, px0 + (UI_BIG ? 90.0f : 120.0f), py0 + (UI_BIG ? 35.0f : 63.0f), 22.0f, 15.0f, LA_ARROW_OFF, 0xFFFFFFFFu);
    }
};

static FireworksScreen s_screen;
PLAYER_STATE(s_screen)
void guiOpenFireworks() {
    s_result.setNull();
    s_screen.openAsBlockScreen();
    uiSound(UI_SFX_PRESS);
}
