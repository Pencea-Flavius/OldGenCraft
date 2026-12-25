
#include "render/render_manager.h"
#include "client/achievements.h"
#include <cmath>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/player/player.h"
#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#include "platform/audio/sound.h"
#include "world/level/level.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/entity/local_player.h"
#include "client/gui/game_hints.h"

extern Level g_level;
bool g_furnaceOpen = false;

static const float K = LCE_K;
enum { G_ING, G_FUEL, G_RES, G_INV, G_USE };

#if defined(PLATFORM_3DS)
static const LceGrid kGrids[] = {
    { FUR_INGREDIENT, 1, 1, 100.0f,  51.0f, CTR_CELL, true },
    { FUR_FUEL,       1, 1, 100.0f,  86.0f, CTR_CELL, true },
    { FUR_RESULT,     1, 1, 236.0f,  68.0f, CTR_CELL, true },
    { FUR_SLOT_START, 9, 3, CTR_BAR_X, 132.0f, CTR_CELL, false },
    { FUR_USE_START,  9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false },
};
#else
static const LceGrid kGrids[] = {

    { FUR_INGREDIENT, 1, 1, 105.0f,  21.0f, 29.0f, true  },
    { FUR_FUEL,       1, 1, 105.0f,  88.0f, 29.0f, true  },
    { FUR_RESULT,     1, 1, 169.0f,  51.0f, 36.0f, true  },
    { FUR_SLOT_START, 9, 3,  11.0f, 137.0f, 22.0f, false },
    { FUR_USE_START,  9, 1,  11.0f, 212.0f, 22.0f, false },
};
#endif

static const float LIT_CX  = (124.0f + 16.0f) * K, LIT_CY  = (66.0f + 16.0f) * K;
static const float BURN_CX = (164.0f + 16.0f) * K, BURN_CY = (64.0f + 16.0f) * K;

struct Cell { float x, y, w, h; };

static const int RESULT_SLOT_UP_OFFSET   = 6;
static const int RESULT_SLOT_DOWN_OFFSET = -7;
static const int FUEL_SLOT_DOWN_OFFSET   = -3;

static FurnaceTileEntity* s_furnace = nullptr;

static int s_fx, s_fy, s_fz;

static int meterPx(int value, int max, float atFrame1) {
    if (value <= 0) return 0;
    float frame = 30.0f * value / max;
    float px = atFrame1 + (frame - 1.0f) * (32.0f - atFrame1) / 29.0f;
    int n = (int)(px + 0.5f);
    return n < 1 ? 1 : n > 32 ? 32 : n;
}

struct LceFurnaceScreen : LceContainerScreen {
    LceFurnaceScreen()
        : LceContainerScreen(220.0f, 245.0f, kGrids, 5, G_INV, G_USE, G_USE) {}

    void initMenu(ContainerMenu& m) { furnaceMenuInit(m); }
#if defined(PLATFORM_3DS)
    ItemInstance topItem() { return ItemInstance(BLOCK_FURNACE, 1, 0); }
#endif
    int tutorialState() const { return HINT_STATE_FURNACE; }
    void setClosed() { g_furnaceOpen = false; s_furnace = nullptr; }

    bool valid() {
        if (!s_furnace) return false;
        if (g_level.getTileEntity(s_fx, s_fy, s_fz) != s_furnace) { s_furnace = nullptr; return false; }
        return s_furnace->stillValid(g_level.player);
    }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g, off = 0;
        switch (g) {
            case G_RES:
                if (dir == TAP_UP)        { ng = G_USE; off = RESULT_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_DOWN) { ng = G_INV; off = RESULT_SLOT_DOWN_OFFSET; }
                else                        ng = G_ING;
                break;
            case G_ING:
                if (dir == TAP_UP)        { ng = G_USE; off = FUEL_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_DOWN)   ng = G_FUEL;
                else                        ng = G_RES;
                break;
            case G_FUEL:
                if (dir == TAP_DOWN)      { ng = G_INV; off = FUEL_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_UP)     ng = G_ING;
                else                        ng = G_RES;
                break;
            case G_INV:
                if (dir == TAP_DOWN)      ng = G_USE;
                else if (dir == TAP_UP)   ng = *tx >= RESULT_SLOT_UP_OFFSET ? G_RES : G_FUEL;
                break;
            case G_USE:
                if (dir == TAP_UP)        ng = G_INV;
                else if (dir == TAP_DOWN) ng = *tx >= RESULT_SLOT_UP_OFFSET ? G_RES : G_ING;
                break;
        }
        updateSlotPosition(g, ng, dir, tx, ty, off);
        return ng;
    }

    void loadOwn() {
        for (int i = FUR_INGREDIENT; i <= FUR_RESULT; ++i) {
            menu.slots[i] = s_furnace->items[i];
            if (menu.slots[i].isNull()) menu.slots[i].setNull();
        }
    }
    void writeOwn(int i) {
        ItemInstance now = menu.slots[i];
        s_furnace->setItem(i, now.isNull() ? nullptr : &now);
    }

    void click(int slot, int button, bool quick) {
        const ItemInstance before = menu.slots[FUR_RESULT];
        LceContainerScreen::click(slot, button, quick);
        if (before.isNull()) return;
        const ItemInstance& after = menu.slots[FUR_RESULT];
        int taken = (after.isNull() || after.id != before.id) ? before.count : before.count - after.count;
        FurnaceTileEntity::awardTakeExperience(before.id, taken);
        if (taken > 0) hintsOnCrafted(before.id, before.data);
        if (taken > 0) achievementsOnSmelted(before.id, before.data, s_furnace ? s_furnace->litFuel : 0);
    }

    const char* quickMoveLabel(int i) {
        if (i < FUR_SLOT_START) return "Quick Move";
        const ItemInstance& it = menu.slots[i];
        if (!FurnaceTileEntity::furnaceResult(it.id).isNull()) return "Move Ingredient";
        if (FurnaceTileEntity::isFuel(it)) {
            const ItemInstance& fuel = menu.slots[FUR_FUEL];
            return (fuel.isNull() || fuel.id == it.id) ? "Move Fuel" : "Quick Move";
        }
        return "Quick Move";
    }

    void drawUnder(MenuState& s) {
        drawTitle(s, "Furnace");

        drawLabel(s, 6.0f * K, kGrids[G_ING].y,  114.0f * K, kGrids[G_ING].cell,  "Ingredient", true);
        drawLabel(s, 6.0f * K, kGrids[G_FUEL].y, 114.0f * K, kGrids[G_FUEL].cell, "Fuel", true);
        drawGridLabel(s, G_INV, "Inventory");

#if defined(PLATFORM_3DS)
        const int burn = s_furnace->isLit() ? meterPx(s_furnace->getLitProgress(12), 12, 1.6f) : 0;
        const Cell off = { LA_FLAME_OFF }, on = { LA_FLAME_ON };
        const float flx = px0 + 55.0f, fly = py0 + 71.0f;
        textureBind(&s.guiAtlas);
        spriteDraw(&s.guiAtlas, flx, fly, 26.0f, 26.0f, LA_FLAME_OFF, 0xFFFFFFFFu);
        if (burn > 0) {
            const int rows = (burn * (int)on.h + 31) / 32;
            spriteDraw(&s.guiAtlas, flx, fly + 2.0f * (off.h - rows), 26.0f, 2.0f * rows, on.x, on.y + on.h - rows, on.w, (float)rows, 0xFFFFFFFFu);
        }
        ctrArrow(px0 + 160.0f, py0 + 84.0f, 44.0f, CTR_DARK);
        ctrArrow(px0 + 160.0f, py0 + 84.0f, 44.0f, CTR_GREEN, meterPx(s_furnace->getBurnProgress(24), 24, 2.4f) / 32.0f);
        return;
#endif
        textureBind(&s.guiAtlas);

        const Cell flameOff = { LA_FLAME_OFF }, flameOn = { LA_FLAME_ON };
        const Cell arrowOn = { LA_ARROW_ON };

        const float fx = floorf(px0 + LIT_CX - 13.0f), fy = floorf(py0 + LIT_CY - 13.0f);
        spriteDraw(&s.guiAtlas, fx, fy, 26.0f, 26.0f, LA_FLAME_OFF, 0xFFFFFFFFu);
        int h = s_furnace->isLit() ? meterPx(s_furnace->getLitProgress(12), 12, 1.6f) : 0;
        if (h > 0) {
            const int rows = (h * (int)flameOn.h + 31) / 32;
            spriteDraw(&s.guiAtlas, fx, fy + 2.0f * (flameOff.h - rows), 26.0f, 2.0f * rows,
                       flameOn.x, flameOn.y + flameOn.h - rows, flameOn.w, (float)rows, 0xFFFFFFFFu);
        }

        int spX, spY;
        g_renderer.UiSpare(&spX, &spY);
        const float ak = spX > 0 ? 1.0f : 1.5f;
        const float aw = 22.0f * ak, ah = 15.0f * ak;
        const float ax = floorf(px0 + BURN_CX - aw * 0.5f), ay = floorf(py0 + BURN_CY - ah * 0.5f);
        spriteDraw(&s.guiAtlas, ax, ay, aw, ah, LA_ARROW_OFF, 0xFFFFFFFFu);
        int w = meterPx(s_furnace->getBurnProgress(24), 24, 2.4f);
        if (w > 0) {
            const int cols = (w * (int)arrowOn.w + 31) / 32;
            spriteDraw(&s.guiAtlas, ax, ay, ak * cols, ah, arrowOn.x, arrowOn.y, (float)cols, arrowOn.h, 0xFFFFFFFFu);
        }
    }
};

static LceFurnaceScreen s_screen;
Screen& lceFurnaceScreen() { return s_screen; }
void lceFurnaceOpen(FurnaceTileEntity* fe) {
    s_furnace = fe;
    s_fx = fe->x; s_fy = fe->y; s_fz = fe->z;
    s_screen.reopen();
    g_furnaceOpen = true;
}
void lceFurnaceRemoved() { s_screen.removed(); s_furnace = nullptr; }
int  lceFurnaceHints(ButtonHint* h) { return s_screen.hints(h); }
