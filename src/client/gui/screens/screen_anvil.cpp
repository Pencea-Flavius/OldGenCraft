
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include <cmath>
#include <cstring>
#include <cstdio>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/gui/hud.h"
#include "client/gui/strings.h"
#include "client/gamemode/gamemode.h"
#include "gpu/font.h"
#include "platform/dialog.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/audio/sound.h"
#include "world/inventory/repair_menu.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "world/entity/local_player.h"
#include "client/gui/game_hints.h"

extern Level g_level;
extern World g_world;

enum { G_ITEM1, G_ITEM2, G_RESULT, G_INV, G_USE, G_NAME };
enum { NAME_SLOT = REP_USE_END };
static const float K = LCE_K;
#if defined(PLATFORM_3DS)
static const float SLOT_Y = 80.0f, SLOT_CELL = CTR_CELL;
static const float NAME_X = 34.0f, NAME_Y = 47.0f, NAME_W = 250.0f, NAME_H = 28.0f;
static const LceGrid kGrids[] = {
    { REP_INPUT,      1, 1,  34.0f, SLOT_Y, SLOT_CELL, true },
    { REP_ADDITIONAL, 1, 1, 122.0f, SLOT_Y, SLOT_CELL, true },
    { REP_RESULT,     1, 1, 251.0f, SLOT_Y, SLOT_CELL, true },
    { REP_SLOT_START, 9, 3, CTR_BAR_X, 132.0f, CTR_CELL, false },
    { REP_USE_START,  9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false },
    { NAME_SLOT,      1, 1, NAME_X, NAME_Y, NAME_H, false, true },
};
#else
UI_DIM(SLOT_Y, UI_BIG ? 46.0f : 80.0f * K);
UI_DIM(SLOT_CELL, UI_BIG ? 18.0f : 32.0f * K);
UI_DIM(NAME_X, UI_BIG ? 59.0f : 78.0f * K);
UI_DIM(NAME_Y, UI_BIG ? 20.0f : 38.0f * K);
UI_DIM(NAME_W, UI_BIG ? 109.0f : 152.0f * K);
UI_DIM(NAME_H, UI_BIG ? 16.0f : 25.0f * K);
static const LceGrid kGrids[] = {
    { REP_INPUT,      1, 1,  21.0f * K, SLOT_Y, SLOT_CELL, true },
    { REP_ADDITIONAL, 1, 1, 104.0f * K, SLOT_Y, SLOT_CELL, true },
    { REP_RESULT,     1, 1, 201.0f * K, SLOT_Y, SLOT_CELL, true },
    { REP_SLOT_START, 9, 3,  11.0f, 137.0f, 22.0f, false },
    { REP_USE_START,  9, 1,  11.0f, 212.0f, 22.0f, false },
    { NAME_SLOT,      1, 1,  NAME_X, NAME_Y, NAME_H, false, true },
};
LARGE_GRIDS(kGridsLarge,
    { REP_INPUT, 1, 1, 26.0f, 46.0f, 18.0f, true },
    { REP_ADDITIONAL, 1, 1, 75.0f, 46.0f, 18.0f, true },
    { REP_RESULT, 1, 1, 133.0f, 46.0f, 18.0f, true },
    { REP_SLOT_START, 9, 3, 7.0f, 83.0f, 18.0f, false },
    { REP_USE_START, 9, 1, 7.0f, 141.0f, 18.0f, false },
    { NAME_SLOT, 1, 1, 59.0f, 20.0f, 16.0f, false, true });
#endif
enum { ANVIL_SCENE_RESULT_SLOT_UP_OFFSET = 5, ANVIL_SCENE_RESULT_SLOT_DOWN_OFFSET = 5,
       ANVIL_SCENE_ITEM1_SLOT_UP_OFFSET = 3, ANVIL_SCENE_ITEM1_SLOT_DOWN_OFFSET = 3,
       ANVIL_SCENE_ITEM2_SLOT_UP_OFFSET = 4, ANVIL_SCENE_ITEM2_SLOT_DOWN_OFFSET = 4 };

static RepairMenu s_menu;
PLAYER_STATE(s_menu)
static ItemInstance s_input, s_addition;
PLAYER_STATE(s_input) PLAYER_STATE(s_addition)
static unsigned short s_itemName[ItemInstance::MAX_NAME + 1];
PLAYER_STATE(s_itemName)

static unsigned short s_editText[ItemInstance::MAX_NAME + 1];
PLAYER_STATE(s_editText)

static bool creative() { return g_gameMode && g_gameMode->isCreative(); }

static void hoverName(const ItemInstance& it, unsigned short* out) {
    ItemInstance::utf8ToUtf16(getHoverName(it), out, ItemInstance::MAX_NAME);
}
static bool sameText(const unsigned short* a, const unsigned short* b) {
    for (int i = 0;; i++) { if (a[i] != b[i]) return false; if (!a[i]) return true; }
}

static void createResult() {
    unsigned short hn[ItemInstance::MAX_NAME + 1] = { 0 };
    if (!s_input.isNull()) hoverName(s_input, hn);
    s_menu.createResult(s_input, s_addition, creative(), hn);
}

static void updateItemName() {
    if (!s_input.isNull() && !s_input.hasCustomHoverName()) {
        unsigned short hn[ItemInstance::MAX_NAME + 1];
        hoverName(s_input, hn);
        if (sameText(s_itemName, hn)) s_itemName[0] = 0;
    }
    s_menu.setItemName(s_itemName);
    createResult();
}

void anvilOskDone(const unsigned short* text) {
    int i = 0;
    for (; i < ItemInstance::MAX_NAME && text[i]; i++) s_editText[i] = s_itemName[i] = text[i];
    s_editText[i] = s_itemName[i] = 0;
    updateItemName();
}

struct LceAnvilScreen : LceContainerScreen {
    LceAnvilScreen() : LceContainerScreen(220.0f, 245.0f, kGrids, 6, G_INV, G_USE, G_USE) { LARGE(176.0f, 166.0f, kGridsLarge); }

    void initMenu(ContainerMenu& m) {
        repairMenuInit(m);
        m.addSlot(ContainerMenu::RULE_OUTPUT);
    }

    int tutorialState() const { return HINT_STATE_ANVIL; }
    void setClosed() {
        if (g_level.player) {
            if (!s_input.isNull())    g_level.player->drop(new ItemInstance(s_input));
            if (!s_addition.isNull()) g_level.player->drop(new ItemInstance(s_addition));
        }
        s_input.setNull(); s_addition.setNull(); s_menu.result.setNull();
    }

    bool valid() {
        if (worldBlock(&g_world, s_menu.x, s_menu.y, s_menu.z) != BLOCK_ANVIL) return false;
        LocalPlayer* p = g_level.player;
        if (!p) return false;
        float dx = p->x - (s_menu.x + 0.5f), dy = p->y - (s_menu.y + 0.5f), dz = p->z - (s_menu.z + 0.5f);
        return dx * dx + dy * dy + dz * dz <= 8 * 8;
    }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g, off = 0;
        switch (g) {
            case G_ITEM1:
                if (dir == TAP_UP) ng = G_NAME;
                else if (dir == TAP_DOWN) { ng = G_INV; off = ANVIL_SCENE_ITEM1_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_LEFT) ng = G_RESULT;
                else if (dir == TAP_RIGHT) ng = G_ITEM2;
                break;
            case G_ITEM2:
                if (dir == TAP_UP) ng = G_NAME;
                else if (dir == TAP_DOWN) { ng = G_INV; off = ANVIL_SCENE_ITEM2_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_LEFT) ng = G_ITEM1;
                else if (dir == TAP_RIGHT) ng = G_RESULT;
                break;
            case G_RESULT:
                if (dir == TAP_UP) ng = G_NAME;
                else if (dir == TAP_DOWN) { ng = G_INV; off = ANVIL_SCENE_RESULT_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_LEFT) ng = G_ITEM2;
                else if (dir == TAP_RIGHT) ng = G_ITEM1;
                break;
            case G_NAME:
                if (dir == TAP_UP) { ng = G_USE; off = ANVIL_SCENE_ITEM2_SLOT_UP_OFFSET; }
                else if (dir == TAP_DOWN) ng = G_ITEM2;
                break;
            case G_INV:
                if (dir == TAP_DOWN) ng = G_USE;
                else if (dir == TAP_UP) {
                    if (*tx <= ANVIL_SCENE_ITEM1_SLOT_UP_OFFSET) ng = G_ITEM1;
                    else if (*tx <= ANVIL_SCENE_ITEM2_SLOT_UP_OFFSET) ng = G_ITEM2;
                    else if (*tx >= ANVIL_SCENE_RESULT_SLOT_UP_OFFSET) ng = G_RESULT;
                }
                break;
            case G_USE:
                if (dir == TAP_UP) ng = G_INV;
                else if (dir == TAP_DOWN) {
                    if (*tx <= ANVIL_SCENE_ITEM1_SLOT_UP_OFFSET) ng = G_ITEM1;
                    else ng = G_NAME;
                }
                break;
        }
        updateSlotPosition(g, ng, dir, tx, ty, off);
        return ng;
    }

    void loadOwn() {
        menu.slots[REP_INPUT] = s_input;
        menu.slots[REP_ADDITIONAL] = s_addition;
        menu.slots[REP_RESULT] = s_menu.result;
        menu.slots[NAME_SLOT].setNull();
    }
    void writeOwn(int i) {
        if (i == REP_INPUT) {
            s_input = menu.slots[REP_INPUT];

            s_itemName[0] = 0;
            if (!s_input.isNull()) {
                hoverName(s_input, s_itemName);
                memcpy(s_editText, s_itemName, sizeof s_editText);
                updateItemName();
            } else {
                s_editText[0] = 0;
                s_menu.setItemName(s_itemName);
                createResult();
            }
        } else if (i == REP_ADDITIONAL) {
            s_addition = menu.slots[REP_ADDITIONAL];
            createResult();
        } else if (i == REP_RESULT) {

            const ItemInstance& now = menu.slots[REP_RESULT];
            if (now.isNull() || now.count < s_menu.result.count) {
                LocalPlayer* p = g_level.player;
                if (p) s_menu.onTake(&g_world, p, creative(), s_input, s_addition);
                s_menu.result.setNull();
                s_itemName[0] = 0;
                s_editText[0] = 0;
                s_menu.setItemName(s_itemName);
                createResult();
            }
        }
    }

    void click(int slot, int button, bool quick) {
        if (slot == NAME_SLOT) {

            if (button == 0 && !quick && !s_input.isNull()) {
                char utf8[ItemInstance::MAX_NAME * 3 + 1];
                ItemInstance tmp; tmp.setHoverName(s_editText); tmp.getCustomNameUtf8(utf8, sizeof utf8);
                startOsk(OSK_TARGET_ANVIL, getString(IDS_TITLE_RENAME), utf8, ItemInstance::MAX_NAME);
            }
            return;
        }
        if (slot == REP_RESULT) {
            LocalPlayer* p = g_level.player;
            if (!p || !s_menu.mayPickup(p->experienceLevel, creative())) return;
            if (quick) {

                ItemInstance stack = menu.slots[REP_RESULT];
                const int before = stack.count;
                if (!menu.moveItemStackTo(stack, REP_SLOT_START, REP_USE_END, true)) return;
                if (stack.count <= 0) stack.setNull();
                if (!stack.isNull() && stack.count == before) return;
                menu.slots[REP_RESULT] = stack;
                return;
            }
            if (!menu.carried.isNull()) return;
        }
        LceContainerScreen::click(slot, button, quick);
    }

    void clickPanel(float mx, float my, int button, bool quick) {
        if (mx >= px0 + NAME_X && mx < px0 + NAME_X + NAME_W && my >= py0 + NAME_Y && my < py0 + NAME_Y + NAME_H) click(NAME_SLOT, button, quick);
    }
    void drawEmptySlot(MenuState&, int, float, float) {}
#if defined(PLATFORM_3DS)
    ItemInstance topItem() { return ItemInstance(BLOCK_ANVIL, 1, 0); }
#endif
    bool slotHighlights(int i) const { return i != NAME_SLOT; }

    static unsigned int abgr(unsigned int rgb) {
        return 0xFF000000u | ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | ((rgb >> 16) & 0xFF);
    }

    void drawUnder(MenuState& s) {

#if defined(PLATFORM_3DS)
        title = getString(IDS_REPAIR_AND_NAME);
#else
        lceDrawLabel(s, px0 + (UI_BIG ? 59.0f : 76.0f * K), py0 + LCE_TITLE_Y, UI_BIG ? 109.0f : 156.0f * K, 8.0f, getString(IDS_REPAIR_AND_NAME), LCE_ALIGN_CENTRE);
#endif
        drawGridLabel(s, G_INV, "Inventory");
        const float nx = floorf(px0 + NAME_X), ny = floorf(py0 + NAME_Y);

        guiFill(nx - 1, ny - 1, NAME_W + 2, NAME_H + 2, 0xFF323232u);
        guiFill(nx, ny, NAME_W, NAME_H, 0xFF646464u);
        if (s.haveFont && s_editText[0]) {
            char utf8[ItemInstance::MAX_NAME * 3 + 1];
            ItemInstance tmp; tmp.setHoverName(s_editText); tmp.getCustomNameUtf8(utf8, sizeof utf8);
            fontDrawTextClipped(&s.font, nx + 4, floorf(ny + (NAME_H - 8) / 2), utf8,
                                s_input.isNull() ? 0xFF707070u : 0xFFFFFFFFu, 1.0f, NAME_W - 8);
        }
#if defined(PLATFORM_PC)
        if (s.haveFont && menuOskUp() && keyboardCaretShown()) {
            unsigned short name[ItemInstance::MAX_NAME + 1];
            memcpy(name, s_editText, sizeof name);
            if (keyboardCaret() <= ItemInstance::MAX_NAME) name[keyboardCaret()] = 0;
            char utf8[ItemInstance::MAX_NAME * 3 + 1] = "";
            if (name[0]) { ItemInstance tmp; tmp.setHoverName(name); tmp.getCustomNameUtf8(utf8, sizeof utf8); }
            const float cx = fminf(fontTextWidth(&s.font, utf8), NAME_W - 8);
            guiFill(nx + 4 + cx, floorf(ny + (NAME_H - 8) / 2) - 1, 1, 10, 0xFFFFFFFFu);
        }
#endif
#if defined(PLATFORM_3DS)
        if (slotUnder(ptrX, ptrY, 0, 0, 0) == NAME_SLOT) {
            const float y = ny - 1, w = NAME_W + 2, h = NAME_H + 2;
            guiFill(nx - 1, y, w, 1, CTR_GREEN); guiFill(nx - 1, y + h - 1, w, 1, CTR_GREEN);
            guiFill(nx - 1, y, 1, h, CTR_GREEN); guiFill(nx - 2 + w, y, 1, h, CTR_GREEN);
        }
        guiFill(px0 + 90, py0 + 81, 8, 30, 0xFF8B8B8Bu); guiFill(px0 + 79, py0 + 92, 30, 8, 0xFF8B8B8Bu);
        ctrArrow(px0 + 181, py0 + 96, 42, CTR_DARK);
        if ((!s_input.isNull() || !s_addition.isNull()) && s_menu.result.isNull()) {
            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, px0 + 187, py0 + 81, 30, 30, LA_ANVIL_CROSS, 0xFFFFFFFFu);
        }
#else

        const float ax = floorf(px0 + (UI_BIG ? 113.0f : (146.0f + 16.0f) * K) - 16.0f), ay = floorf(py0 + SLOT_Y + SLOT_CELL / 2 - 16.0f);
        textureBind(&s.guiAtlas);
        {

            int spX, spY;
            g_renderer.UiSpare(&spX, &spY);
            if (UI_BIG || spX > 0) spriteDraw(&s.guiAtlas, floorf(ax + 5.5f), ay + 9.0f, 22.0f, 15.0f, LA_ARROW_OFF, 0xFFFFFFFFu);
            else         spriteDraw(&s.guiAtlas, ax, ay + 5.0f, 33.0f, 22.0f, LA_ARROW_OFF, 0xFFFFFFFFu);
        }
        {

            spriteDraw(&s.guiAtlas, floorf(px0 + (UI_BIG ? 16.0f : 13.0f)), floorf(py0 + (UI_BIG ? 8.0f : 10.0f)), UI_BIG ? 30 : 45, UI_BIG ? 30 : 45, LA_ANVIL_HAMMER, 0xFFFFFFFFu);

            spriteDraw(&s.guiAtlas, UI_BIG ? px0 + 54 : floorf(px0 + (68.0f + 12.5f) * K - 5), UI_BIG ? py0 + 50 : floorf(py0 + (84.0f + 12.5f) * K - 5),
                       10, 10, LA_ANVIL_PLUS, 0xFFFFFFFFu);

            const bool cross = (!s_input.isNull() || !s_addition.isNull()) && s_menu.result.isNull();
            if (cross)
                spriteDraw(&s.guiAtlas, ax + 16 - (UI_BIG ? 7 : 15), ay + 16 - (UI_BIG ? 7 : 15), UI_BIG ? 15 : 30, UI_BIG ? 15 : 30, LA_ANVIL_CROSS, 0xFFFFFFFFu);
        }
#endif

        LocalPlayer* p = g_level.player;
        if (s.haveFont && p && s_menu.cost > 0) {
            char label[64] = "";
            bool canAfford = true;
            if (s_menu.cost >= 40 && !creative()) {
                snprintf(label, sizeof label, "%s", getString(IDS_REPAIR_EXPENSIVE));
                canAfford = false;
            } else if (!s_menu.result.isNull()) {
                snprintf(label, sizeof label, getString(IDS_REPAIR_COST), s_menu.cost);
                if (!s_menu.mayPickup(p->experienceLevel, creative())) canAfford = false;
            }
            if (label[0]) {

#if defined(PLATFORM_3DS)
                const float lx = px0 + 283 - fontTextWidth(&s.font, label), ly = py0 + 119;
#else
                const float lx = floorf(px0 + (UI_BIG ? 168.0f : (70.0f + 175.0f) * K) - fontTextWidth(&s.font, label)), ly = floorf(py0 + (UI_BIG ? 67.0f : 118.0f * K + 2));
#endif
                fontDrawTextShadow(&s.font, lx, ly, label,
                                   abgr(canAfford ? 0x80FF20 : 0xFF6060), 1.0f);
            }
        }
    }
};

static LceAnvilScreen s_screen;
PLAYER_STATE(s_screen)

void guiOpenRepairing(int x, int y, int z) {
    s_menu = RepairMenu();
    s_menu.x = x; s_menu.y = y; s_menu.z = z;
    s_input.setNull(); s_addition.setNull();
    s_itemName[0] = 0;
    s_editText[0] = 0;
    s_screen.openAsBlockScreen();
    uiSound(UI_SFX_PRESS);
}
