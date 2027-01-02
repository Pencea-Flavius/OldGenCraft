
#include "world/level/local_players.h"
#include <cmath>
#include <cstdio>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/gui/strings.h"
#include "client/gui/hud.h"
#include "gpu/font.h"
#include "gpu/gui_atlas.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/audio/sound.h"
#include "render/render_manager.h"
#include "world/inventory/inventory.h"
#include "world/effect/mob_effect.h"
#include "world/entity/local_player.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/tile/entity/beacon_tile_entity.h"
#include "net/net_game.h"
#include "world/level/tile/tile_gui_hooks.h"

extern Level g_level;

enum { G_PAY, G_INV, G_USE, G_POWER1, G_POWER2, G_POWER3, G_SECOND, G_DONE };

enum { B_POWERS = BEACON_USE_END, B_SECOND = B_POWERS + 5, B_CONFIRM = B_SECOND + 2, B_CANCEL, B_END };
UI_DIM(CELL, UI_BIG ? 23.0f : 24.0f);
static const float BTN = 22.0f;
UI_DIM(DONE, UI_BIG ? 23.0f : 28.0f);
#if defined(PLATFORM_3DS)
static const float PAY_Y = 90.0f;
static const LceGrid kGrids[] = {
    { BEACON_PAY,        1, 1, 184.0f, 82.0f, CTR_CELL, false },
    { BEACON_SLOT_START, 9, 3, CTR_BAR_X, 132.0f, CTR_CELL, false },
    { BEACON_USE_START,  9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false },
    { B_POWERS,          2, 1,  38.0f, 48.0f, CELL, false, true },
    { B_POWERS + 2,      2, 1,  38.0f, 75.0f, CELL, false, true },
    { B_POWERS + 4,      1, 1,  38.0f, 102.0f, CELL, false, true },
    { B_SECOND,          2, 1, 128.0f, 48.0f, CELL, false, true },
    { B_CONFIRM,         2, 1, 236.0f, 85.0f, 34.0f, false, true },
};
static const float PYRAMID[4][2] = { { 12, 50 }, { 12, 77 }, { 12, 104 }, { 102, 50 } }, PAY_X = 102;
#else
static const float PYRAMID[4][2] = { { 16, 27 }, { 16, 53 }, { 16, 79 }, { 124, 53 } };
#if defined(PLATFORM_TV)
static const float PYRAMID_LARGE[4][2] = { { 7, 17 }, { 7, 40 }, { 7, 63 }, { 96, 40 } };
#define PYRAMID (UI_BIG ? PYRAMID_LARGE : PYRAMID)
#endif
UI_DIM(PAY_X, UI_BIG ? 7 : 11);
UI_DIM(PAY_Y, UI_BIG ? 87.0f : 106.0f);
static const LceGrid kGrids[] = {
    { BEACON_PAY,        1, 1,  92.0f, PAY_Y, 22.0f, false },
    { BEACON_SLOT_START, 9, 3,  11.0f, 145.0f, 22.0f, false },
    { BEACON_USE_START,  9, 1,  11.0f, 216.0f, 22.0f, false },
    { B_POWERS,          2, 1,  42.0f, 26.0f, CELL, false, true },
    { B_POWERS + 2,      2, 1,  42.0f, 52.0f, CELL, false, true },
    { B_POWERS + 4,      1, 1,  54.0f, 78.0f, CELL, false, true },
    { B_SECOND,          2, 1, 150.0f, 52.0f, CELL, false, true },
    { B_CONFIRM,         2, 1, 146.0f, 104.0f, DONE, false, true },
};
LARGE_GRIDS(kGridsLarge,
    { BEACON_PAY, 1, 1, 80.0f, 87.0f, 18.0f, false },
    { BEACON_SLOT_START, 9, 3, 7.0f, 118.0f, 18.0f, false },
    { BEACON_USE_START, 9, 1, 7.0f, 176.0f, 18.0f, false },
    { B_POWERS, 2, 1, 28.0f, 15.0f, 23.0f, false, true },
    { B_POWERS + 2, 2, 1, 28.0f, 38.0f, 23.0f, false, true },
    { B_POWERS + 4, 1, 1, 39.0f, 61.0f, 23.0f, false, true },
    { B_SECOND, 2, 1, 117.0f, 38.0f, 23.0f, false, true },
    { B_CONFIRM, 2, 1, 117.0f, 85.0f, 23.0f, false, true });
#endif

static BeaconTileEntity* s_beacon = nullptr;
PLAYER_STATE(s_beacon)
static int s_x, s_y, s_z;
PLAYER_STATE(s_x) PLAYER_STATE(s_y) PLAYER_STATE(s_z)
static ItemInstance s_pay;
PLAYER_STATE(s_pay)
static int s_primary, s_secondary;
PLAYER_STATE(s_primary) PLAYER_STATE(s_secondary)
static Texture s_art;
static signed char s_artState = 0;

struct LceBeaconScreen : LceContainerScreen {
    LceBeaconScreen() : LceContainerScreen(220.0f, 245.0f, kGrids, 8, G_INV, G_USE, G_USE) { LARGE(176.0f, 201.0f, kGridsLarge); }

    void initMenu(ContainerMenu& m) {
        beaconMenuInit(m);
        for (int i = B_POWERS; i < B_END; i++) m.addSlot(ContainerMenu::RULE_OUTPUT);
    }

    void setClosed() {
        if (!s_pay.isNull() && g_level.player) {
            if (!g_level.player->inventory->add(s_pay)) g_level.player->drop(new ItemInstance(s_pay));
        }
        s_pay.setNull();
        s_beacon = nullptr;
    }
    bool valid() {
        if (!s_beacon) return false;
        if (g_level.getTileEntity(s_x, s_y, s_z) != s_beacon) return false;
        return s_beacon->stillValid(g_level.player);
    }
    void loadOwn() {
        menu.slots[BEACON_PAY] = s_pay;
        for (int i = B_POWERS; i < B_END; i++) menu.slots[i].setNull();
    }
    void writeOwn(int i) { if (i == BEACON_PAY) s_pay = menu.slots[i]; }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g, off = 0;
        const bool left = *tx < 5;
        switch (g) {
            case G_INV:
                if (dir == TAP_DOWN) ng = G_USE;
                else if (dir == TAP_UP) { ng = *tx < 6 ? G_PAY : G_DONE; off = 6; }
                break;
            case G_USE:
                if (dir == TAP_UP) ng = G_INV;
                else if (dir == TAP_DOWN) { ng = left ? G_POWER1 : G_SECOND; off = left ? 1 : 6; }
                break;
            case G_PAY:
                if (dir == TAP_UP) ng = G_POWER3;
                else if (dir == TAP_DOWN) { ng = G_INV; off = -3; }
                else { ng = G_DONE; off = dir == TAP_RIGHT ? 1 : -2; }
                break;
            case G_DONE:
                if (dir == TAP_UP) ng = G_SECOND;
                else if (dir == TAP_DOWN) { ng = G_INV; off = -6; }
                else if (*tx < 0 || *tx > 1) ng = G_PAY;
                break;
            case G_SECOND:
                if (dir == TAP_UP) { ng = G_USE; off = -6; }
                else if (dir == TAP_DOWN) ng = G_DONE;
                else if (*tx < 0 || *tx > 1) { ng = G_POWER2; off = *tx < 0 ? -2 : 2; }
                break;
            default:
                if (dir == TAP_UP) { ng = g == G_POWER1 ? G_USE : g - 1; off = g == G_POWER1 ? -1 : 0; }
                else if (dir == TAP_DOWN) ng = g == G_POWER3 ? G_PAY : g + 1;
                else if (*tx < 0 || *tx >= grids[g].cols) { ng = G_SECOND; off = *tx < 0 ? -2 : *tx; }
        }
        updateSlotPosition(g, ng, dir, tx, ty, off);
        return ng;
    }

    static int effectOf(int slot) {
        if (slot == B_SECOND) return BeaconTileEntity::POWERS[3][0];
        if (slot == B_SECOND + 1) return s_primary;
        const int i = slot - B_POWERS;
        return i >= 0 && i < 5 ? BeaconTileEntity::POWERS[i / 2][i % 2] : 0;
    }
    static bool enabled(int slot) {
        if (slot == B_CANCEL) return true;
        if (slot == B_CONFIRM) return !s_pay.isNull() && s_primary > 0;
        return effectOf(slot) && s_beacon->levels > (slot >= B_SECOND ? 3 : (slot - B_POWERS) / 2);
    }
    static bool chosen(int slot) {
        if (slot >= B_CONFIRM || !effectOf(slot)) return false;
        return effectOf(slot) == (slot >= B_SECOND ? s_secondary : s_primary);
    }

    bool slotHighlights(int i) const { return i < B_POWERS; }
    void click(int slot, int button, bool quick) {
        if (slot < B_POWERS) { LceContainerScreen::click(slot, button, quick); return; }
        if (button != 0 || quick || !enabled(slot) || chosen(slot)) return;
        if (slot == B_CONFIRM) {
            s_pay.remove(1);
            if (s_pay.count <= 0) s_pay.setNull();
            s_beacon->setPrimary(s_primary);
            s_beacon->setSecondary(s_secondary);
            if (g_netHost || g_netClient) netTileChanged(s_x, s_y, s_z);
        }
        if (slot >= B_CONFIRM) { close(); return; }
        (slot >= B_SECOND ? s_secondary : s_primary) = effectOf(slot);
    }

    void drawButton(MenuState& s, int slot, float x, float y, float size) {
        const float U = UI_SCALE;
        const bool on = enabled(slot);
        const int hover = slotUnder(ptrX, ptrY, 0, 0, 0);
        if (chosen(slot))
            drawNinePatch(s, LA_SLOT, 1.0f, x / U, y / U, size / U, size / U, 1.0f / U, 0xFFFFFFFFu, &s.guiAtlas);
        else if (!on)
            drawNinePatch(s, LA_BEACON_BTN_OFF, 1.0f, x / U, y / U, size / U, size / U, 1.0f / U, 0xFFFFFFFFu, &s.guiAtlas);
        else if (hover == slot)
            drawNinePatch(s, LA_BEACON_BTN_OVER, 1.0f, x / U, y / U, size / U, size / U, 1.0f / U, 0xFFFFFFFFu, &s.guiAtlas);
        else
            drawNinePatch(s, LA_BEACON_BTN, 1.0f, x / U, y / U, size / U, size / U, 1.0f / U, 0xFFFFFFFFu, &s.guiAtlas);
        const unsigned int tint = on ? 0xFFFFFFFFu : 0xFF808080u;
        if (slot == B_CONFIRM) {
            if (s_artState < 0) return;
            textureBind(&s_art);
            spriteDraw(&s_art, x + (UI_BIG ? 4 : -1), y + (UI_BIG ? 4 : 0), UI_BIG ? 14 : 28, UI_BIG ? 14 : 28, 88, 0, 28, 28, tint);
        } else if (slot == B_CANCEL) {
            const struct { float u, v, w, h; } c = { LA_ANVIL_CROSS };
            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, x + floorf((size - c.w) / 2), y + floorf((size - c.h) / 2), c.w, c.h, c.u, c.v, c.w, c.h, tint);
        } else {
            const short* icon = kMobEffectIcon[effectOf(slot)];
            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, x + 2, y + 2, FX_CELL, FX_CELL, icon[0], icon[1], FX_CELL, FX_CELL, tint);
        }
    }

    void drawUnder(MenuState& s) {
        if (s_artState == 0) s_artState = textureLoad16("data/images/gui/beacon.png", &s_art, TEX_FMT_8888) ? 1 : -1;
#if defined(PLATFORM_3DS)
        title = getBlockName(BLOCK_BEACON, 0);
#else
        lceDrawLabel(s, px0 + (UI_BIG ? 2 : 6), py0 + (UI_BIG ? 3 : 10), UI_BIG ? 82 : 104, 8, getString(IDS_BEACON_PRIMARY), LCE_ALIGN_CENTRE);
        lceDrawLabel(s, px0 + (UI_BIG ? 83 : 110), py0 + (UI_BIG ? 3 : 10), UI_BIG ? 90 : 104, 8, getString(IDS_BEACON_SECONDARY), LCE_ALIGN_CENTRE);
#endif
        drawGridLabel(s, G_INV, "Inventory");
        if (s_artState > 0) {
            textureBind(&s_art);
            for (int i = 0; i < 4; i++)
                spriteDraw(&s_art, floorf(px0 + PYRAMID[i][0]), floorf(py0 + PYRAMID[i][1]), 19, 20,
                           22.0f * i, 0, 19, 20, 0xFFFFFFFFu);
        }
        static const short PAYMENT[4] = { ITEM_EMERALD, ITEM_DIAMOND, ITEM_GOLD_INGOT, ITEM_IRON_INGOT };
        for (int i = 0; i < 4; i++)
            drawGuiItem(s.font, ItemInstance(PAYMENT[i], 1, 0), floorf(px0 + PAY_X + (UI_BIG ? 17 : 19) * i), floorf(py0 + PAY_Y + (UI_BIG ? 1 : 3)), 16);
        for (int k = G_POWER1; k <= G_DONE; k++)
            for (int j = 0; j < grids[k].cols; j++) {
                const int slot = grids[k].first + j;
                if (slot < B_CONFIRM && !effectOf(slot)) continue;
                drawButton(s, slot, floorf(px0 + grids[k].x + grids[k].cell * j) + 1, floorf(py0 + grids[k].y) + 1,
                           grids[k].cell - (CELL - BTN));
            }
    }

#if defined(PLATFORM_3DS)
    ItemInstance topItem() { return ItemInstance(BLOCK_BEACON, 1, 0); }
    const char* slotName(int slot) {
        static char name[48];
        if (slot == B_CONFIRM) return "Done";
        if (slot == B_CANCEL) return "Cancel";
        if (slot < B_POWERS || !effectOf(slot)) return "";
        snprintf(name, sizeof name, slot == B_SECOND + 1 ? "%s II" : "%s", getString(MobEffect::get(effectOf(slot))->descriptionId));
        return name;
    }
#else

    void renderContent(MenuState& s) {
        LceContainerScreen::renderContent(s);
        const int slot = slotUnder(ptrX, ptrY, 0, 0, 0);
        if (slot < B_POWERS || slot >= B_CONFIRM || !effectOf(slot) || !menu.carried.isNull() || !s.haveFont) return;
        char name[48];
        const MobEffect* fx = MobEffect::get(effectOf(slot));
        snprintf(name, sizeof name, slot == B_SECOND + 1 ? "%s II" : "%s", getString(fx->descriptionId));
        const float U = UI_SCALE, w = fontTextWidth(&s.font, name) + 10.0f;
        float x = floorf(ptrX + 14.0f);
        const float y = floorf(ptrY - 20.0f);
        if (x + w > 478.0f) x = 478.0f - w;
        g_renderer.StateSetDepthTestEnable(false);
        drawNinePatch(s, LA_TIP, LA_TIP_CORNER, x / U, y / U, w / U, 18.0f / U, LA_TIP_CORNER / U, 0xFFFFFFFFu, &s.guiAtlas);
        fontDrawTextShadow(&s.font, x + 5, y + 5, name, 0xFFFFFFFFu, 1.0f);
        g_renderer.StateSetDepthTestEnable(true);
    }
#endif
};

static LceBeaconScreen s_screen;
PLAYER_STATE(s_screen)
void guiOpenBeacon(BeaconTileEntity* te) {
    if (!te) return;
    if (g_netClient) te->updateShape();
    s_beacon = te;
    s_x = te->x; s_y = te->y; s_z = te->z;
    s_pay.setNull();
    s_primary = te->primary;
    s_secondary = te->secondary;
    s_screen.openAsBlockScreen();
    uiSound(UI_SFX_PRESS);
}
