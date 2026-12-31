
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include <cmath>
#include <cstring>
#include <string>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/gui/hud.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/strings.h"
#include "client/gamemode/gamemode.h"
#include "client/renderer/entity/player_model.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "gpu/font.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/audio/sound.h"
#include "world/inventory/enchantment_menu.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "world/entity/local_player.h"
#include "client/gui/game_hints.h"

extern Level g_level;
extern World g_world;

enum { G_SLOT, G_INV, G_USE, G_BUTTON1, G_BUTTON2, G_BUTTON3 };

enum { BUTTON_SLOT0 = ENCH_USE_END };
static const float K = LCE_K;

#if defined(PLATFORM_3DS)
static const float BTN_X = 190.0f, BTN_Y0 = 49.0f, BTN_W = 111.0f, BTN_H = 25.0f, BTN_STEP = 25.0f;
#else
UI_DIM(BTN_X, UI_BIG ? 61.0f : 89.0f);
UI_DIM(BTN_Y0, UI_BIG ? 15.0f : 30.0f);
UI_DIM(BTN_W, UI_BIG ? 107.0f : 118.0f);
UI_DIM(BTN_H, UI_BIG ? 19.0f : 25.0f);
UI_DIM(BTN_STEP, BTN_H);
#endif

UI_DIM(REC_X, BTN_X - 1.0f);
UI_DIM(REC_Y, BTN_Y0 - 1.0f);
UI_DIM(REC_W, BTN_W + 2.0f);
UI_DIM(REC_H, 3 * BTN_STEP + 2.0f);
static const LceGrid kGrids[] = {

#if defined(PLATFORM_3DS)
    { ENCH_SLOT,        1, 1, 126.0f, 69.0f, CTR_CELL, true },
    { ENCH_SLOT_START,  9, 3, CTR_BAR_X, 132.0f, CTR_CELL, false },
    { ENCH_USE_START,   9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false },
#else
    { ENCH_SLOT,        1, 1,  32.0f, 81.0f, 27.0f, true },
    { ENCH_SLOT_START,  9, 3,  11.0f, 135.0f, 22.0f, false },
    { ENCH_USE_START,   9, 1,  11.0f, 212.0f, 22.0f, false },
#endif
    { BUTTON_SLOT0,     1, 1,  BTN_X, BTN_Y0,                BTN_H, false, true },
    { BUTTON_SLOT0 + 1, 1, 1,  BTN_X, BTN_Y0 + BTN_STEP,     BTN_H, false, true },
    { BUTTON_SLOT0 + 2, 1, 1,  BTN_X, BTN_Y0 + 2 * BTN_STEP, BTN_H, false, true },
};
LARGE_GRIDS(kGridsLarge,
    { ENCH_SLOT, 1, 1, 18.0f, 44.0f, 27.0f, true },
    { ENCH_SLOT_START, 9, 3, 7.0f, 83.0f, 18.0f, false },
    { ENCH_USE_START, 9, 1, 7.0f, 141.0f, 18.0f, false },
    { BUTTON_SLOT0, 1, 1, 61.0f, 15.0f, 19.0f, false, true },
    { BUTTON_SLOT0 + 1, 1, 1, 61.0f, 34.0f, 19.0f, false, true },
    { BUTTON_SLOT0 + 2, 1, 1, 61.0f, 53.0f, 19.0f, false, true });

#if defined(PLATFORM_3DS)
static const float BOOK_X = 14.0f, BOOK_Y = 48.0f, BOOK_W = 100.0f, BOOK_H = 78.0f, BOOK_SCALE = 84.0f;
#else
UI_DIM(BOOK_X, UI_BIG ? 7.0f : 16.0f);
UI_DIM(BOOK_Y, UI_BIG ? 15.0f : 28.0f);
UI_DIM(BOOK_W, UI_BIG ? 50.0f : 61.0f);
UI_DIM(BOOK_H, UI_BIG ? 28.0f : 48.0f);
UI_DIM(BOOK_SCALE, UI_BIG ? 34.0f : 59.0f);
#endif
enum { ENCHANT_SCENE_ENCHANT_BUTTONS_UP_OFFSET = 3, ENCHANT_SCENE_ENCHANT_BUTTONS_DOWN_OFFSET = -7,
       ENCHANT_SCENE_INGREDIENT_SLOT_DOWN_OFFSET = 0 };

static EnchantmentMenu s_menu;
PLAYER_STATE(s_menu)
static ItemInstance s_item;
PLAYER_STATE(s_item)
static Font s_altFont;
static signed char s_altState = 0;

static const char* const kWords[] = {
    "the", "elder", "scrolls", "klaatu", "berata", "niktu", "xyzzy", "bless", "curse", "light",
    "darkness", "fire", "air", "earth", "water", "hot", "dry", "cold", "wet", "ignite", "snuff",
    "embiggen", "twist", "shorten", "stretch", "fiddle", "destroy", "imbue", "galvanize", "enchant",
    "free", "limited", "range", "of", "towards", "inside", "sphere", "cube", "self", "other", "ball",
    "mental", "physical", "grow", "shrink", "demon", "elemental", "spirit", "animal", "creature",
    "beast", "humanoid", "undead", "fresh", "stale",
};
static Random s_nameRandom;
PLAYER_STATE(s_nameRandom)
static std::string randomName() {
    const int nWords = (int)(sizeof(kWords) / sizeof(kWords[0]));
    int wordCount = s_nameRandom.nextInt(2) + 3;
    std::string word;
    for (int i = 0; i < wordCount; i++) {
        if (i > 0) word += " ";
        word += kWords[s_nameRandom.nextInt(nWords)];
    }
    return word;
}

static bool creative() { return g_gameMode && g_gameMode->isCreative(); }

struct LceEnchantScreen : LceContainerScreen {
    int lastCost[3];
    std::string glyphs[3];

    float flip, oFlip, flipT, flipA, open, oOpen;
    ItemInstance last;
    Random bookRandom;

    LceEnchantScreen()
        : LceContainerScreen(220.0f, 245.0f, kGrids, 6, G_INV, G_USE, G_USE),
          flip(0), oFlip(0), flipT(0), flipA(0), open(0), oOpen(0) {
        lastCost[0] = lastCost[1] = lastCost[2] = 0;
        LARGE(176.0f, 166.0f, kGridsLarge);
    }

    void initMenu(ContainerMenu& m) {
        enchantMenuInit(m);
        for (int i = 0; i < 3; i++) m.addSlot(ContainerMenu::RULE_OUTPUT);
    }

    int tutorialState() const { return HINT_STATE_ENCHANTING; }
    void setClosed() {
        if (!s_item.isNull() && g_level.player) g_level.player->drop(new ItemInstance(s_item));
        s_item.setNull();
        last.setNull();
    }

    bool valid() {
        if (worldBlock(&g_world, s_menu.x, s_menu.y, s_menu.z) != BLOCK_ENCHANTMENT_TABLE) return false;
        LocalPlayer* p = g_level.player;
        if (!p) return false;
        float dx = p->x - (s_menu.x + 0.5f), dy = p->y - (s_menu.y + 0.5f), dz = p->z - (s_menu.z + 0.5f);
        return dx * dx + dy * dy + dz * dz <= 8 * 8;
    }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g, off = 0;
        switch (g) {
            case G_INV:
                if (dir == TAP_DOWN) ng = G_USE;
                else if (dir == TAP_UP) ng = (*tx >= ENCHANT_SCENE_ENCHANT_BUTTONS_UP_OFFSET) ? G_BUTTON3 : G_SLOT;
                break;
            case G_USE:
                if (dir == TAP_DOWN) ng = (*tx >= ENCHANT_SCENE_ENCHANT_BUTTONS_UP_OFFSET) ? G_BUTTON1 : G_SLOT;
                else if (dir == TAP_UP) ng = G_INV;
                break;
            case G_SLOT:
                if (dir == TAP_DOWN) { ng = G_INV; off = ENCHANT_SCENE_INGREDIENT_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_UP) { ng = G_USE; off = ENCHANT_SCENE_INGREDIENT_SLOT_DOWN_OFFSET; }
                else if (dir == TAP_LEFT || dir == TAP_RIGHT) ng = G_BUTTON1;
                break;
            case G_BUTTON1:
                if (dir == TAP_DOWN) ng = G_BUTTON2;
                else if (dir == TAP_UP) { ng = G_USE; off = ENCHANT_SCENE_ENCHANT_BUTTONS_DOWN_OFFSET; }
                else if (dir == TAP_LEFT || dir == TAP_RIGHT) ng = G_SLOT;
                break;
            case G_BUTTON2:
                if (dir == TAP_DOWN) ng = G_BUTTON3;
                else if (dir == TAP_UP) ng = G_BUTTON1;
                else if (dir == TAP_LEFT || dir == TAP_RIGHT) ng = G_SLOT;
                break;
            case G_BUTTON3:
                if (dir == TAP_DOWN) { ng = G_INV; off = ENCHANT_SCENE_ENCHANT_BUTTONS_DOWN_OFFSET; }
                else if (dir == TAP_UP) ng = G_BUTTON2;
                else if (dir == TAP_LEFT || dir == TAP_RIGHT) ng = G_SLOT;
                break;
        }
        updateSlotPosition(g, ng, dir, tx, ty, off);
        return ng;
    }

    void loadOwn() {
        menu.slots[ENCH_SLOT] = s_item;
        for (int i = 0; i < 3; i++) menu.slots[BUTTON_SLOT0 + i].setNull();
    }

    void writeOwn(int i) {
        if (i != ENCH_SLOT) return;
        s_item = menu.slots[ENCH_SLOT];
        s_menu.slotsChanged(&g_world, s_item);
    }

    void pressButton(int index) {
        LocalPlayer* p = g_level.player;
        if (!p) return;
        if (s_menu.clickMenuButton(p, creative(), s_item, index))
            s_menu.slotsChanged(&g_world, s_item);
    }
    void click(int slot, int button, bool quick) {
        if (slot >= BUTTON_SLOT0) {
            if (button == 0 && !quick) pressButton(slot - BUTTON_SLOT0);
            return;
        }
        LceContainerScreen::click(slot, button, quick);
    }
#if defined(PLATFORM_3DS)
    ItemInstance topItem() { return ItemInstance(BLOCK_ENCHANTMENT_TABLE, 1, 0); }
#endif
    int buttonUnder(float x, float y) const {
        for (int i = 0; i < 3; i++) {
            const float bx = px0 + BTN_X, by = py0 + BTN_Y0 + BTN_STEP * i;
            if (x >= bx && x < bx + BTN_W && y >= by && y < by + BTN_H) return i;
        }
        return -1;
    }
    void clickPanel(float x, float y, int button, bool quick) {
        int i = buttonUnder(x, y);
        if (i >= 0 && button == 0 && !quick) pressButton(i);
    }

    bool slotHighlights(int i) const {
#if defined(PLATFORM_3DS)
        return i < BUTTON_SLOT0;
#endif
        return i < BUTTON_SLOT0 && !(i == ENCH_SLOT && menu.slots[ENCH_SLOT].isNull());
    }

    void drawEmptySlot(MenuState& s, int i, float ix, float iy) {
        if (i != ENCH_SLOT) return;
#if defined(PLATFORM_3DS)
        textureBind(&s.guiAtlas);
        spriteDraw(&s.guiAtlas, ix + 5, iy + 5, 23, 23, LA_ENCH_SLOT, 0xFFFFFFFFu);
        return;
#endif
        const float c = grids[G_SLOT].cell - 4.0f;
        const float icon = grids[G_SLOT].cell >= 34.0f ? 32.0f : 16.0f;
        textureBind(&s.guiAtlas);

        (void)ix; (void)iy; (void)icon;
        spriteDraw(&s.guiAtlas, floorf(px0 + grids[G_SLOT].x) + 2.0f, floorf(py0 + grids[G_SLOT].y) + 2.0f, c, c,
                   LA_ENCH_SLOT, 0xFFFFFFFFu);
        if (slotUnder(ptrX, ptrY, 0, 0, 0) == ENCH_SLOT) {
            const float x = floorf(px0 + grids[G_SLOT].x), y = floorf(py0 + grids[G_SLOT].y);
            guiFill(x + 2.0f, y + 2.0f, grids[G_SLOT].cell - 4.0f, grids[G_SLOT].cell - 4.0f, 0xB4EBEBEBu);
        }
    }

    void tickBook() {
        if (!s_item.matches(&last) || s_item.isNull() != last.isNull()) {
            last = s_item;
            do {
                flipT += bookRandom.nextInt(4) - bookRandom.nextInt(4);
            } while (flip <= flipT + 1 && flip >= flipT - 1);
        }
        oFlip = flip;
        oOpen = open;
        const bool shouldBeOpen = s_menu.costs[0] || s_menu.costs[1] || s_menu.costs[2];
        open += shouldBeOpen ? 0.2f : -0.2f;
        if (open < 0) open = 0;
        if (open > 1) open = 1;
        float diff = (flipT - flip) * 0.4f;
        const float max = 0.2f;
        if (diff < -max) diff = -max;
        if (diff > +max) diff = +max;
        flipA += (diff - flipA) * 0.9f;
        flip = flip + flipA;
    }

    void drawBook() {
        const float bx = px0 + BOOK_X, by = py0 + BOOK_Y;
        beginGuiModel((int)bx, (int)by, (int)BOOK_W, (int)BOOK_H);
        RenderVec3 t = { bx + BOOK_W / 2, by + BOOK_H / 2, 50.0f };
        g_renderer.MatrixTranslateV(&t);

        RenderVec3 sc = { -BOOK_SCALE, BOOK_SCALE, 1.0f };
        g_renderer.MatrixScaleV(&sc);
        const float D = 3.14159265f / 180.0f;
        g_renderer.MatrixRotateX(20 * D);
        const float a = 1;
        const float o = oOpen + (open - oOpen) * a;
        RenderVec3 t2 = { (1 - o) * 0.2f, (1 - o) * 0.1f, (1 - o) * 0.25f };
        g_renderer.MatrixTranslateV(&t2);
        g_renderer.MatrixRotateY((-(1 - o) * 90 - 90) * D);
        g_renderer.MatrixRotateX(180 * D);
        float ff1 = oFlip + (flip - oFlip) * a + 0.25f;
        float ff2 = oFlip + (flip - oFlip) * a + 0.75f;
        ff1 = (ff1 - floorf(ff1)) * 1.6f - 0.3f;
        ff2 = (ff2 - floorf(ff2)) * 1.6f - 0.3f;
        if (ff1 < 0) ff1 = 0;
        if (ff2 < 0) ff2 = 0;
        if (ff1 > 1) ff1 = 1;
        if (ff2 > 1) ff2 = 1;
        bookModelRender(0, ff1, ff2, o, 0xFFFFFFFFu, true);
        endGuiModel(false);
        tickBook();
    }

    void drawWrapped(const Font& f, const std::string& text, float x, float y, float w, float h, unsigned int col) {
        std::string line;
        float ly = y;
        size_t i = 0;
        while (i <= text.size()) {
            size_t j = text.find(' ', i);
            if (j == std::string::npos) j = text.size();
            std::string word = text.substr(i, j - i);
            std::string trial = line.empty() ? word : line + " " + word;
            if (!line.empty() && fontTextWidth(&f, trial.c_str()) > w) {
                if (ly + 8 > y + h) return;
                fontDrawText(&f, x, ly, line.c_str(), col, 1.0f);
                ly += 8;
                line = word;
            } else {
                line = trial;
            }
            i = j + 1;
        }
        if (!line.empty() && ly + 8 <= y + h) fontDrawText(&f, x, ly, line.c_str(), col, 1.0f);
    }

    static unsigned int abgr(unsigned int rgb) {
        return 0xFF000000u | ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | ((rgb >> 16) & 0xFF);
    }

    void drawButtons(MenuState& s) {
        LocalPlayer* p = g_level.player;
        const int hover = buttonUnder(ptrX, ptrY);
        for (int i = 0; i < 3; i++) {
            const int cost = s_menu.costs[i];
            if (cost != lastCost[i]) { lastCost[i] = cost; glyphs[i] = randomName(); }
            const bool affordable = cost > 0 && p && (p->experienceLevel >= cost || creative());
            const int state = !affordable ? 0 : (hover == i ? 2 : 1);
            const float bx = floorf(px0 + BTN_X), by = floorf(py0 + BTN_Y0 + BTN_STEP * i);
            textureBind(&s.guiAtlas);

            {
                static const float cells[3][2] = { { LA_ENCH_BTN_0_X, LA_ENCH_BTN_0_Y },
                                                    { LA_ENCH_BTN_1_X, LA_ENCH_BTN_1_Y },
                                                    { LA_ENCH_BTN_2_X, LA_ENCH_BTN_2_Y } };
                const float c = 2.0f, sx = cells[state][0], sy = cells[state][1];
                const float xs[3] = { 0, c, BTN_W - c }, ws[3] = { c, BTN_W - 2 * c, c };
                const float us[3] = { 0, c, c + 1 }, uw[3] = { c, 1, c };
                const float ys[3] = { 0, c, BTN_H - c }, hs[3] = { c, BTN_H - 2 * c, c };
                for (int r = 0; r < 3; r++)
                    for (int q = 0; q < 3; q++)
                        spriteDraw(&s.guiAtlas, bx + xs[q], by + ys[r], ws[q], hs[r], sx + us[q], sy + us[r], uw[q], uw[r], 0xFFFFFFFFu);
            }
            if (cost == 0) continue;
            unsigned int col = 0x685E4A;
            if (!affordable) col = 0x342F25;
            else if (hover == i) col = 0xFFFF80;
            if (s_altState > 0) drawWrapped(s_altFont, glyphs[i], bx + 2, by + 2, BTN_W - 4, BTN_H - 4, abgr(col));

            if (s.haveFont) {
                char num[12];
                snprintf(num, sizeof num, "%d", cost);
                const float nx = bx + BTN_W - 2 - fontTextWidth(&s.font, num);
                fontDrawTextShadow(&s.font, nx, by + BTN_H - 10, num,
                                   abgr(affordable ? 0x80FF20 : 0x407F10), 1.0f);
            }
        }
    }

    void drawUnder(MenuState& s) {
        drawTitle(s, getString(IDS_ENCHANT));
        drawGridLabel(s, G_INV, "Inventory");
        if (s_altState == 0) s_altState = fontLoad("data/images/font/alternate.png", &s_altFont) ? 1 : -1;
        {
            const float rx = floorf(px0 + REC_X), ry = floorf(py0 + REC_Y);
            guiFill(rx, ry, REC_W, REC_H, 0xFF373737u);
            guiFill(rx + 1, ry + 1, REC_W - 1, REC_H - 1, 0xFFFFFFFFu);
            guiFill(rx + 1, ry + 1, REC_W - 2, REC_H - 2, 0xFF3A3428u);
        }
        drawButtons(s);
        drawBook();
    }
};

static LceEnchantScreen s_screen;
PLAYER_STATE(s_screen)

void guiOpenEnchanting(int x, int y, int z) {
    s_menu = EnchantmentMenu();
    s_menu.x = x; s_menu.y = y; s_menu.z = z;
    s_item.setNull();
    s_screen.openAsBlockScreen();
    uiSound(UI_SFX_PRESS);
}
