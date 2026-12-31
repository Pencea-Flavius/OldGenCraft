
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include "client/achievements.h"
#include "platform/input.h"
#include <cmath>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#include "render/c3d/ctr_screens.h"
#include <utility>
#endif
#include "client/player/player.h"
#include "client/gui/hud.h"
#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#include "platform/audio/sound.h"
#include "world/item/crafting/crafting_menu.h"
#include "world/inventory/inventory.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/tile/tile.h"
#include "world/item/item.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "client/gui/strings.h"
#include "client/gui/game_hints.h"
#include <cstring>

extern Level g_level;

bool g_craftOpen = false;
PLAYER_STATE(g_craftOpen)
bool g_uiParentIsInventory = false;
PLAYER_STATE(g_uiParentIsInventory)

struct Cell { float x, y, w, h; };

struct CraftLayout {
    float panelW;
    int   nTabs;
    float tabX[7], iconX[7];
    float groupName[4];
    float boxX0;
    int   maxH;
    float highlightX;
    float vscrollX;
    float leftInset[2], rightInset[2];
    float gridX, gridY;
    int   gridN;
    float inCell, inPitch, inX0, inY0;
    float outX, outY, arrowX, arrowY;
    float name[4], invLabel[4];
    float ingX, ingY0, ingPitch, ingSize;
    float html[4];
    float invX, invY, useY;
};

static const CraftLayout k3x3 = {
    490.0f, 7,
    { 0, 70, 139, 209, 279, 348, 418 }, { 19, 90, 159, 229, 299, 369, 437 },
    { 45, 56, 400, 27 },
    11.0f, 12, 9.0f, 20.0f,
    { 11, 196 }, { 211, 268 },
    14.0f, 138.0f,
    3, 32.0f, 32.0f, 3.0f, 34.0f,
    137.0f, 57.0f, 102.0f, 65.0f,
    { 3.6f, 0, 182.4f, 50 }, { 200, 0, 262, 27 },
    202.0f, 25.0f, 27.0f, 24.0f,
    { 204, 3.6f, 254, 112 },
    246.0f, 164.0f, 240.0f,
};
#if defined(PLATFORM_TV)

static const CraftLayout k3x3Large = {
    300.0f, 7, { 0, 43, 86, 129, 171, 214, 257 }, { 0 }, { 10, 0, 280, 0 }, 6.0f, 12, 0, 0,
    { 5, 118 }, { 127, 168 }, 8.0f, 81.0f, 3, 20.0f, 20.0f, 0.0f, 30.0f, 86.0f, 47.0f, 62.0f, 53.0f,
    { -1, 2, 114, 24 }, { 119, 0, 168, 0 }, 123.0f, 15.0f, 19.0f, 18.0f, { 123, 3, 160, 90 }, 0, 96.0f, 154.0f,
};
#endif
static const CraftLayout k2x2 = {
    420.0f, 6,
    { 0, 70, 139, 209, 279, 348 }, { 20, 90, 160, 229, 299, 369 },
    { 6, 55, 408, 27 },
    15.0f, 10, 13.0f, 24.0f,
    { 11, 174 }, { 189, 220 },
    13.0f, 137.0f,
    2, 38.0f, 38.0f, 3.0f, 49.0f,
    117.0f, 62.0f, 82.0f, 70.0f,
    { 4.9f, 0, 160.3f, 49 }, { 180, 0, 212, 21 },
    182.0f, 21.0f, 28.0f, 26.0f,
    { 182.9f, 2.4f, 207, 114.6f },
    200.0f, 162.0f, 238.0f,
};
#if defined(PLATFORM_TV)
static const CraftLayout k2x2Large = {
    280.0f, 6, { 0, 47, 93, 140, 187, 233 }, { 0 }, { 10, 0, 260, 0 }, 10.0f, 10, 0, 0,
    { 5, 98 }, { 107, 168 }, 8.0f, 81.0f, 2, 20.0f, 20.0f, 0.0f, 33.0f, 66.0f, 40.0f, 42.0f, 46.0f,
    { -1, 2, 94, 24 }, { 99, 0, 168, 0 }, 103.0f, 15.0f, 19.0f, 18.0f, { 103, 3, 160, 90 }, 0, 96.0f, 154.0f,
};
#endif

static const float BOX_PITCH = 39.0f;
UI_DIM(BOX_Y, UI_BIG ? 48.0f : 82.0f);
static const float BOX_H = 40.0f;
UI_DIM(HK, UI_BIG ? 0.5f : 1.0f);
UI_DIM(BODY_Y, UI_BIG ? 26.0f : 48.0f);
UI_DIM(PANEL_H, UI_BIG ? 179.0f : 284.0f);
UI_DIM(INSET_Y, UI_BIG ? 81.0f : 134.0f);
UI_DIM(INSET_H, UI_BIG ? 93.0f : 138.0f);
UI_DIM(INV_CELL, UI_BIG ? 18.0f : 22.0f);

enum Panel { PANEL_INVENTORY, PANEL_DESCRIPTION, PANEL_INGREDIENTS };

static int   s_size = Recipe::SIZE_2X2;
PLAYER_STATE(s_size)
static int   s_groups[LCE_GROUP_COUNT], s_nTabs = 0, s_tab = 0;
PLAYER_STATE(s_groups) PLAYER_STATE(s_nTabs) PLAYER_STATE(s_tab)
static LceCraftTab s_tabData;
PLAYER_STATE(s_tabData)
static int   s_h = 0, s_v = 0;
PLAYER_STATE(s_h) PLAYER_STATE(s_v)
static int   s_panel = PANEL_INVENTORY;
PLAYER_STATE(s_panel)
static int   s_holdMs = -1;
PLAYER_STATE(s_holdMs)

#if defined(PLATFORM_ANDROID)

static float s_vPos = 0.0f;
PLAYER_STATE(s_vPos)
#endif

static const CraftLayout& L() {
#if defined(PLATFORM_TV)
    if (UI_BIG) return s_size == Recipe::SIZE_3X3 ? k3x3Large : k2x2Large;
#endif
    return s_size == Recipe::SIZE_3X3 ? k3x3 : k2x2;
}
static float P(float v) { return UI_BIG ? v : floorf(v * LCE_K + 0.5f); }
[[maybe_unused]] static float outBox() { return UI_BIG ? 26.0f : P(50); }

UI_DIM(ROW_PITCH, UI_BIG ? (s_size == Recipe::SIZE_3X3 ? 24.0f : 26.0f) : 38.0f);
UI_DIM(ROW_BOX, ROW_PITCH);
UI_DIM(ROW_ICON, UI_BIG ? 16.0f : 32.0f);
static float panelW() { const CraftLayout& l = L(); return 2.0f * P(l.boxX0) + l.maxH * ROW_PITCH; }
static float PX(float v) { return floorf(v * panelW() / L().panelW + 0.5f); }
UI_DIM(ROW_DY, UI_BIG ? 0.0f : ROW_BOX - 34.0f);

static float tabS() { return panelW() / L().panelW; }
static float tabH() { return floorf(BODY_Y * tabS() + 0.5f); }
static float tabDY() { return tabH() - P(BODY_Y); }
static float panelH() { return P(PANEL_H) + ROW_DY + tabDY(); }
[[maybe_unused]] static float panelX() { return floorf((480.0f - panelW()) / 2.0f); }
[[maybe_unused]] static float panelY() { return fminf(floorf((272.0f - panelH()) / 2.0f), UI_PANEL_BOTTOM - panelH()); }

[[maybe_unused]] static float tabW(int t, float panelW) {
    const CraftLayout& l = L();
    return (t + 1 < l.nTabs ? PX(l.tabX[t + 1]) : panelW) - PX(l.tabX[t]);
}

static void recheck() { if (g_level.player) lceRecheck(*g_level.player->inventory); }

#if defined(PLATFORM_3DS)
static void flatten();
#endif
static void setTab(int t) {
    s_tab = (t + s_nTabs) % s_nTabs;
    lceBuildTab(s_size, s_groups[s_tab], s_tabData);
    s_h = 0; s_v = 0;
#if defined(PLATFORM_3DS)
    flatten();
#endif
    recheck();
}

static int currentRecipe() {
    if (s_h >= s_tabData.nSlots) return -1;
    const LceCraftSlot& sl = s_tabData.slot[s_h];
    return sl.n ? sl.recipe[s_v % sl.n] : -1;
}

int craftScreenGroup() { return g_craftOpen && s_nTabs ? s_groups[s_tab] : -1; }
int craftScreenSelectedItem() {
    const int r = g_craftOpen ? currentRecipe() : -1;
    return r >= 0 ? lceRecipes()[r].recipe->getResultItem().id : -1;
}

#if defined(PLATFORM_3DS)
void craftSetTab(int t) { setTab(t); }
#endif
extern World g_world;
static int s_table[3];
PLAYER_STATE(s_table)
void craftAtTable(int x, int y, int z) { s_table[0] = x; s_table[1] = y; s_table[2] = z; }
bool craftTableStillThere() {
    if (s_table[1] < 0) return true;
    const LocalPlayer* p = g_level.player;
    const float dx = p->x - (s_table[0] + 0.5f), dy = p->y - (s_table[1] + 0.5f), dz = p->z - (s_table[2] + 0.5f);
    return worldBlock(&g_world, s_table[0], s_table[1], s_table[2]) == BLOCK_CRAFTING_TABLE && dx * dx + dy * dy + dz * dz <= 8 * 8;
}
void craftOpen(int craftingSize) {
    s_size = craftingSize;
    if (craftingSize != Recipe::SIZE_3X3) s_table[1] = -1;
#if defined(PLATFORM_3DS)
    g_ctrCraftSize = craftingSize;
#endif
    s_nTabs = lceTabGroups(s_size, s_groups);
    s_panel = PANEL_INVENTORY;
    s_holdMs = -1;
    setTab(0);
    g_craftOpen = true;
}

static void close() {
    g_craftOpen = false;
    if (g_uiParentIsInventory) {
        g_uiParentIsInventory = false;
        g_invOpen = true;
        lceInventoryOpen();
    }

    uiSound(UI_SFX_BACK);
}

static void craftSelected() {
    int r = currentRecipe();
    LocalPlayer* p = g_level.player;
    if (r < 0 || !p) return;
    hintsCreateItemSelected(lceRecipes()[r].canMake);
    ItemInstance drop[2]; int nDrop = 0;
    const ItemInstance made = lceRecipes()[r].recipe->getResultItem();

    if (s_size == Recipe::SIZE_3X3 && (made.id == ITEM_FIREWORKS || made.id == ITEM_FIREWORKS_CHARGE)) {
        g_craftOpen = false;
        guiOpenFireworks();
        return;
    }
    if (lceCraft(r, *p->inventory, drop, &nDrop, p->level, p)) {
        hintsOnCrafted(made.id, made.data);
        achievementsOnCrafted(made.id);
        for (int i = 0; i < nDrop; ++i) p->drop(new ItemInstance(drop[i]));
        uiSound(UI_SFX_CRAFT);
    } else {
        uiSound(UI_SFX_CRAFTFAIL);
    }
}

#if defined(PLATFORM_3DS)

static std::vector<std::pair<int, int> > s_flat;
PLAYER_STATE(s_flat)
static CtrList s_list;
static void flatten() {
    s_flat.clear();
    for (int h = 0; h < s_tabData.nSlots; ++h)
        for (int v = 0; v < s_tabData.slot[h].n; ++v) s_flat.push_back(std::make_pair(h, v));
    s_list = CtrList();
}
static ItemInstance recipeAt(int i, bool* can) {
    const LceRecipeInfo& r = lceRecipes()[s_tabData.slot[s_flat[i].first].recipe[s_flat[i].second]];
    *can = r.canMake;
    return r.recipe->getResultItem();
}
#endif

struct LceCraftScreen : Screen {
    int tutorialState() const { return s_size == Recipe::SIZE_3X3 ? HINT_STATE_CRAFTING_3X3 : HINT_STATE_CRAFTING; }
    void renderBackground(MenuState& s);
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

void LceCraftScreen::handleInput(MenuState& s, unsigned int pressed, unsigned int held) {
    (void)s;
    if (!g_level.player || !craftTableStillThere()) { g_craftOpen = false; g_uiParentIsInventory = false; return; }

#if defined(PLATFORM_3DS)
    {
        static bool tapped = false;
        const int n = (int)s_flat.size(), t = s_tab;
        float mx, my;
        if (inputPcPointer(&mx, &my)) tapped = true;
        s_list.drag(n);
        if (pressed & BTN_SQUARE) { if (!tapped) { s_panel = (s_panel + 1) % 2; uiSound(UI_SFX_FOCUS); } tapped = false; }
        if (tapped && (pressed & BTN_CROSS)) {
            tapped = false;
            const int to = ctrTabAt(mx, my);
            const CtrList::Tap what = to > -2 ? CtrList::NONE : s_list.tap(mx, my, n);
            if (to == -1) { g_craftOpen = false; ctrGoTab(-1); return; }
            if (to >= 0 && to != t) { setTab(to); uiSound(UI_SFX_FOCUS); }
            if (what == CtrList::PICKED) uiSound(UI_SFX_FOCUS);
            if (what == CtrList::OTHER && my < CTR_Y0 + 38) {
                const int i = (int)((mx - CTR_X0 - CTR_BAR_X) / CTR_CELL);
                if (i >= 0 && i < 9) g_level.player->inventory->selected = i;
            }
            if (what != CtrList::MAKE) pressed &= ~BTN_CROSS;
            held &= ~BTN_CROSS;
        }
        const int by = pressed & BTN_LTRIGGER ? -1 : pressed & BTN_RTRIGGER ? 1 : 0;
        if (by) {
            if (t + by < 0 || t + by >= s_nTabs) { g_craftOpen = false; ctrGoTab(-1); return; }
            setTab(t + by); uiSound(UI_SFX_FOCUS);
        }
        if (s_list.keys(pressed, (int)s_flat.size())) uiSound(UI_SFX_FOCUS);
        if (s_list.pick < (int)s_flat.size()) { s_h = s_flat[s_list.pick].first; s_v = s_flat[s_list.pick].second; }
    }
#else
#if defined(MENU_POINTER)

    {
        float mx, my;
        const bool moved = inputPcPointer(&mx, &my);
        const CraftLayout& l = L();
        const float X = panelX(), Y = panelY(), W = panelW();
        const float rowY = Y + tabDY() + P(BOX_Y);
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)

        static bool justPicked = false, onScreen = false;
        if (moved) onScreen = true;
        const int hWas = s_h;
#endif
        for (int h = 0; h < l.maxH; ++h) {
            const float bx = X + P(l.boxX0) + ROW_PITCH * h;
            if (moved && h != s_h && mx >= bx && mx < bx + ROW_BOX && my >= rowY && my < rowY + ROW_BOX) {
                s_h = h; s_v = 0; uiSound(UI_SFX_FOCUS);
            }
        }
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)
        if (moved) justPicked = s_h != hWas;
        if ((pressed & BTN_CROSS) && justPicked) { justPicked = false; pressed &= ~BTN_CROSS; held &= ~BTN_CROSS; }
#endif
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)
        const bool onTabs = (pressed & BTN_CROSS) && onScreen;
        if (pressed & BTN_CROSS) onScreen = false;
#else
        const bool onTabs = (pressed & BTN_CROSS) != 0;
#endif
#if defined(PLATFORM_ANDROID)
        {
            const int n = s_h < s_tabData.nSlots ? s_tabData.slot[s_h].n : 0;
            const float bx = X + P(l.boxX0) + ROW_PITCH * s_h;
            if (s_h != hWas) { s_vPos = 0.0f; inputTouchSlideBy(0.0f); }
            if (inputTouchSlide(false, &s_vPos, n > 1 ? -1.0f : 0.0f, ROW_BOX, bx, rowY - ROW_BOX, ROW_BOX, 3.0f * ROW_BOX)) {
                const int by = (int)floorf(s_vPos / ROW_BOX + 0.5f);
                if (by && n > 1) { s_v = ((s_v + by) % n + n) % n; s_vPos -= by * ROW_BOX; uiSound(UI_SFX_FOCUS); }
            } else s_vPos = 0.0f;

            if (onTabs && n > 1 && mx >= bx && mx < bx + ROW_BOX) {
                const int by = my >= rowY - 18.0f && my < rowY ? -1 : my >= rowY + ROW_BOX && my < rowY + ROW_BOX + 18.0f ? 1 : 0;
                if (by) { inputTouchSlideBy(by * ROW_BOX); pressed &= ~BTN_CROSS; held &= ~BTN_CROSS; }
            }
        }
#endif
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)

        if (onTabs && inputTouchActive() && (pressed & BTN_CROSS)) {
            const float top = Y + tabDY() + P(INSET_Y) + ROW_DY;
            const bool low = my >= top && my < top + P(INSET_H);
            const bool row = my >= rowY && my < rowY + ROW_BOX && mx >= X + P(l.boxX0) + ROW_PITCH * s_h &&
                             mx < X + P(l.boxX0) + ROW_PITCH * s_h + ROW_BOX;
            const bool left = low && mx >= X + PX(l.leftInset[0]) && mx < X + PX(l.leftInset[0]) + PX(l.leftInset[1]);
            if (low && mx >= X + PX(l.rightInset[0]) && mx < X + PX(l.rightInset[0]) + PX(l.rightInset[1])) pressed |= BTN_SQUARE;
            if (!row && !left) { pressed &= ~BTN_CROSS; held &= ~BTN_CROSS; }
        }
#endif
#if defined(PLATFORM_ANDROID)

        if (inputTouchActive()) {
            const float top = Y + tabDY() + P(INSET_Y) + ROW_DY, bx = X + P(l.boxX0) + ROW_PITCH * s_h;
            const bool on = (mx >= bx && mx < bx + ROW_BOX && my >= rowY && my < rowY + ROW_BOX) ||
                            (mx >= X + PX(l.leftInset[0]) && mx < X + PX(l.leftInset[0]) + PX(l.leftInset[1]) && my >= top && my < top + P(INSET_H));
            if (on) inputTouchHold(BTN_CROSS);
        }
#endif
        if (onTabs)
            for (int t = 0; t < l.nTabs; ++t) {
                const float tx = X + PX(l.tabX[t]);
                if (mx >= tx && mx < tx + tabW(t, W) && my >= Y && my < Y + tabH()) {
                    if (t != s_tab) { setTab(t); uiSound(UI_SFX_FOCUS); }
                    pressed &= ~BTN_CROSS;
                    held &= ~BTN_CROSS;
                }
            }
    }
#endif

    if (pressed & BTN_LTRIGGER) { setTab(s_tab - 1); uiSound(UI_SFX_FOCUS); }
    if (pressed & BTN_RTRIGGER) { setTab(s_tab + 1); uiSound(UI_SFX_FOCUS); }

    const int maxH = L().maxH;
    if (pressed & BTN_LEFT)  { s_h = (s_h + maxH - 1) % maxH; s_v = 0; uiSound(UI_SFX_FOCUS); }
    if (pressed & BTN_RIGHT) { s_h = (s_h + 1) % maxH;        s_v = 0; uiSound(UI_SFX_FOCUS); }

    if (s_h < s_tabData.nSlots && s_tabData.slot[s_h].n > 1) {
        const int n = s_tabData.slot[s_h].n;
        if (pressed & BTN_UP)   { s_v = (s_v + n - 1) % n; uiSound(UI_SFX_FOCUS); }
        if (pressed & BTN_DOWN) { s_v = (s_v + 1) % n;     uiSound(UI_SFX_FOCUS); }
    }
#endif

    if (pressed & BTN_CROSS) { craftSelected(); s_holdMs = 0; }
    else if ((held & BTN_CROSS) && s_holdMs >= 0) {
        int before = s_holdMs;
        s_holdMs += g_renderer.FrameSteps() * 1000 / 60;
        if (s_holdMs >= 300) {
            int a = before < 300 ? -1 : (before - 300) / 100;
            int b = (s_holdMs - 300) / 100;
            for (int i = a; i < b; ++i) craftSelected();
        }
    } else {
        s_holdMs = -1;
    }

#if !defined(PLATFORM_3DS)

    if (pressed & BTN_SQUARE) { s_panel = (s_panel + 1) % 3; uiSound(UI_SFX_FOCUS); }
#endif

    if (pressed & (BTN_CIRCLE | BTN_SELECT)) close();
}

void LceCraftScreen::renderBackground(MenuState& s) {
    (void)s;
    g_renderer.StateSetDepthTestEnable(false);
}

#if !defined(PLATFORM_3DS)
static void nine(MenuState& s, const Cell& c, float corner, float x, float y, float w, float h,
                 float destCorner, unsigned int tint = 0xFFFFFFFFu) {
    const float U = UI_SCALE;
    drawNinePatch(s, c.x, c.y, c.w, c.h, corner, x / U, y / U, w / U, h / U, destCorner / U, tint, &s.guiAtlas);
}
static void sprite(MenuState& s, const Cell& c, float x, float y, float w, float h, unsigned int tint = 0xFFFFFFFFu) {
    textureBind(&s.guiAtlas);
    spriteDraw(&s.guiAtlas, floorf(x), floorf(y), w, h, c.x, c.y, c.w, c.h, tint);
}

static void exclaim(MenuState& s, float x, float y, float box, bool big) {
    static const Cell k3 = { LA_C_EXCLAIM_3X3 }, k2 = { LA_C_EXCLAIM_2X2 }, kO = { LA_C_EXCLAIM_OUT };
    const Cell& ex = big ? kO : (box < 35.0f ? k3 : k2);
    const float o = P((big ? 2.0f : 1.0f) * box / (big ? 42.0f : 38.0f));
    textureBind(&s.guiAtlas);
    spriteDraw(&s.guiAtlas, floorf(x + o), floorf(y + o), ex.w * HK, ex.h * HK, ex.x, ex.y, ex.w, ex.h, 0xFFFFFFFFu);
}

static void item(MenuState& s, const ItemInstance& it, float x, float y, float box, float icon,
                 bool faded, bool count) {
    if (it.isNull()) return;
    float ix = floorf(x + (box - icon) / 2.0f), iy = floorf(y + (box - icon) / 2.0f);

    drawGuiItem(s.font, it, ix, iy, icon, faded ? 0x84FFFFFFu : 0xFFFFFFFFu, count);
}

static void wrapped(MenuState& s, const char* text, float x, float y, float w, float h, bool centre) {
    if (!s.haveFont || !text) return;
    float tw = (float)fontTextWidth(&s.font, text);
    if (tw <= w) { lceDrawLabel(s, x, y, w, centre ? h : 12.0f, text, centre ? LCE_ALIGN_CENTRE : LCE_ALIGN_LEFT); return; }
    fontDrawTextWrapped(&s.font, x, y + 2.0f, text, 0xFF323232u, 1.0f, w, false);
}

#endif

static const char* useDescription(const ItemInstance& res) {
    int ids = 0;
    if (res.id > 0 && res.id < 256) ids = Tile::tiles[res.id]->getUseDescriptionId();
    else if (res.id >= 256 && Item::items[res.id]) ids = Item::items[res.id]->getUseDescriptionId(&res);
    if (res.id == BLOCK_WOOL && res.data == 0) ids = IDS_DESC_WOOLSTRING;
    const char* t = getString(ids);
    return t ? t : getBlockDescription(res.id, (unsigned char)res.data);
}

static const float kShank = 9.0f;
static float descWidth(MenuState& s, const char* t, int n) {
    char buf[128]; int k = 0, icons = 0;
    for (int i = 0; i < n && k < 127; i++) { if (t[i] == '\x01') icons++; else buf[k++] = t[i]; }
    buf[k] = 0;
    return (float)fontTextWidth(&s.font, buf) + icons * ((float)fontTextWidth(&s.font, " ") + kShank);
}
static void descLine(MenuState& s, const char* t, int n, float x, float y) {
    const unsigned int col = 0xFF323232u;
    char buf[128];
    while (n > 0) {
        int k = 0;
        while (k < n && t[k] != '\x01' && k < 127) { buf[k] = t[k]; k++; }
        buf[k] = 0;
        if (k) { fontDrawText(&s.font, x, y, buf, col, 1.0f); x += fontTextWidth(&s.font, buf); }
        if (k < n && t[k] == '\x01') {
            x += fontTextWidth(&s.font, " ");

            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, x, floorf(y + (s.font.lineHeight - kShank) / 2.0f), kShank, kShank,
                       LA_H_FOOD_FULL, 0xFFFFFFFFu);
            x += kShank;
            k++;
        }
        t += k; n -= k;
    }
}
static void description(MenuState& s, const char* text, float x, float y, float w) {
    if (!s.haveFont || !text) return;
    y += 2.0f;
    const char* line = text;
    const char* end = text;
    const char* p = text;
    while (true) {
        const char* q = p;
        while (*q && *q != ' ' && *q != '\n') q++;
        if (end != line && descWidth(s, line, (int)(q - line)) > w) {
            descLine(s, line, (int)(end - line), x, y);
            y += s.font.lineHeight;
            line = p;
        }
        end = q;
        if (*q == ' ') { p = q + 1; continue; }
        descLine(s, line, (int)(end - line), x, y);
        if (!*q) break;
        y += s.font.lineHeight;
        line = end = p = q + 1;
    }
}

static const char* kGroupName[LCE_GROUP_COUNT] = {
    "Structures", "Tools and Weapons", "Food", "Armor", "Mechanisms", "Transport", "Decorations" };

#if defined(PLATFORM_3DS)
void LceCraftScreen::renderContent(MenuState& s) {
    if (!g_level.player || !s.haveGui) return;
    ctrPanel(CTR_X0, CTR_Y0, 203);
    ctrItemsScreen();
    ctrHotbar(s, CTR_X0, CTR_Y0, g_level.player->inventory->selected);
    ctrTabs(s, s_tab);
    const int g = s_groups[s_tab], r = currentRecipe();
    s_list.draw(s, g == LCE_GROUP_TOOL ? "Tools" : kGroupName[g], (int)s_flat.size(), recipeAt);
    CtrTop up;
    ctrTopBack(s);
    if (r >= 0) {
        const LceRecipeInfo& info = lceRecipes()[r];
        CtrRecipe c;
        for (int i = 0; i < 9; ++i) c.in[i] = info.grid[i];
        c.out = info.recipe->getResultItem();
        c.missing = info.missing; c.can = info.canMake;
        c.cols = c.rows = info.size == Recipe::SIZE_3X3 ? 3 : 2;
        const char* name = getBlockName(c.out.id, (unsigned char)c.out.data);
        ctrTopRecipe(s, s_panel ? 0 : &c, name);
        if (s_panel) {
            drawGuiItem(s.font, c.out, 40 + 14, CTR_Y0 + 42, 32, 0xFFFFFFFFu, false);
            ctrText(s, 40 + 56, CTR_Y0 + 50, name, 0xFF101010u, 330, LCE_ALIGN_LEFT);
            description(s, useDescription(c.out), 40 + 16, CTR_Y0 + 82, 368);
        }
    } else ctrTopRecipe(s, 0, 0);
    g_renderer.StateSetDepthTestEnable(true);
}
#else
void LceCraftScreen::renderContent(MenuState& s) {
    if (!g_level.player || !s.haveGui) return;
    const CraftLayout& l = L();
    const float X = panelX(), Y = panelY(), W = panelW();
#if defined(PLATFORM_ANDROID)
    guiPanelFocus(Y, W, panelH());
#endif
    static const Cell kSlot = { LA_SLOT }, kRed = { LA_C_SLOT_RED },
        kInset = { LA_C_INSET }, kHi = { LA_C_HIGHLIGHT }, kTabOff = { LA_C_TAB_OFF },
        kTabL = { LA_C_TAB_ON_LEFT }, kTabM = { LA_C_TAB_ON_MIDDLE }, kTabR = { LA_C_TAB_ON_RIGHT },
        kVUp = { LA_C_VSCROLL_UP },
        kVDown = { LA_C_VSCROLL_DOWN }, kArrow = { LA_ARROW_OFF };
    static const Cell kIcon[LCE_GROUP_COUNT] = {
        { LA_C_ICON_STRUCTURES }, { LA_C_ICON_TOOLS }, { LA_C_ICON_FOOD }, { LA_C_ICON_ARMOUR },
        { LA_C_ICON_MECHANISMS }, { LA_C_ICON_TRANSPORT }, { LA_C_ICON_DECORATION } };
    std::vector<LceRecipeInfo>& all = lceRecipes();

    const Cell kBodyTop = { LA_C_BODY_TOP };

    const float TC = 4.0f, TDC = 2.0f * TC * HK, TH = tabH(), YB = Y + tabDY();
    const Cell kTabOffLast = { LA_C_TAB_OFF_LAST };
    for (int t = 0; t < l.nTabs; ++t)
        nine(s, t == l.nTabs - 1 ? kTabOffLast : kTabOff, TC, X + PX(l.tabX[t]), Y, tabW(t, W), TH, TDC);

    {
        const float U = UI_SCALE, BY = Y + TH, BH = panelH() - TH;
        drawNinePatch(s, LA_PANEL, LA_PANEL_CORNER, X / U, BY / U, W / U, BH / U,
                      LA_PANEL_DRAW / U, 0xFFFFFFFFu, &s.guiAtlas);
        textureBind(&s.guiAtlas);
        const float C = LA_PANEL_CORNER, D = LA_PANEL_DRAW;
        spriteDraw(&s.guiAtlas, X, BY, D, D, kBodyTop.x, kBodyTop.y, C, C, 0xFFFFFFFFu);
        spriteDraw(&s.guiAtlas, X + D, BY, W - 2.0f * D, D,
                   kBodyTop.x + C, kBodyTop.y, C, C, 0xFFFFFFFFu);
        spriteDraw(&s.guiAtlas, X + W - D, BY, D, D,
                   kBodyTop.x + 2.0f * C, kBodyTop.y, C, C, 0xFFFFFFFFu);
    }
    {

        const Cell& on = s_tab == 0 ? kTabL : s_tab == l.nTabs - 1 ? kTabR : kTabM;
        const float top = Y - floorf(2.0f * tabS() + 0.5f), bottom = Y + TH + 6.0f * HK;
        const float w = s_tab == l.nTabs - 1 ? tabW(s_tab, W) : tabW(s_tab, W) + 2.0f * HK;
        nine(s, on, TC, X + PX(l.tabX[s_tab]), top, w, bottom - top, TDC);
    }

    for (int t = 0; t < l.nTabs; ++t) {
        const Cell& ic = kIcon[s_groups[t]];
        const float faceL = 6.0f * HK, faceR = tabW(t, W) - 4.0f * HK, faceT = 6.0f * HK, faceB = TH;
        const float lift = (t == s_tab) ? floorf(2.0f * tabS() + 0.5f) : 0.0f;
        sprite(s, ic, X + PX(l.tabX[t]) + floorf((faceL + faceR - ic.w * HK) / 2.0f),
               Y - lift + floorf((faceT + faceB - ic.h * HK) / 2.0f), ic.w * HK, ic.h * HK);
    }

    lceDrawLabel(s, X + PX(l.groupName[0]), Y + TH + (UI_BIG ? 8.0f : LCE_TITLE_Y), PX(l.groupName[2]), 8.0f,
                 kGroupName[s_groups[s_tab]], LCE_ALIGN_CENTRE);

    const float rowY = YB + P(BOX_Y);
    for (int h = 0; h < l.maxH; ++h) {
        float bx = X + P(l.boxX0) + ROW_PITCH * h;
        nine(s, kSlot, LA_SLOT_CORNER, bx, rowY, ROW_BOX, ROW_BOX, 2 * HK);
        if (h >= s_tabData.nSlots) continue;
        const LceCraftSlot& sl = s_tabData.slot[h];
        int r = sl.recipe[h == s_h ? s_v % sl.n : 0];
#if defined(PLATFORM_ANDROID)
        if (h == s_h && s_vPos) {
            const int to = sl.recipe[((s_v + (s_vPos > 0.0f ? 1 : -1)) % sl.n + sl.n) % sl.n];
            inputTouchClip(bx + 2.0f, rowY + 2.0f, ROW_BOX - 4.0f, ROW_BOX - 4.0f, s_vPos);
            item(s, all[r].recipe->getResultItem(), bx, rowY, ROW_BOX, ROW_ICON, !all[r].canMake, false);
            item(s, all[to].recipe->getResultItem(), bx, rowY + (s_vPos > 0.0f ? ROW_BOX : -ROW_BOX), ROW_BOX, ROW_ICON,
                 !all[to].canMake, false);
            inputTouchClipEnd();
        } else
#endif
        item(s, all[r].recipe->getResultItem(), bx, rowY, ROW_BOX, ROW_ICON, !all[r].canMake, false);

        if (h == s_h && sl.n > 1) {
            sprite(s, kVUp, bx + floorf((ROW_BOX - kVUp.w * HK) / 2.0f), rowY - 2.0f - kVUp.h * HK, kVUp.w * HK, kVUp.h * HK);
            sprite(s, kVDown, bx + floorf((ROW_BOX - kVDown.w * HK) / 2.0f), rowY + ROW_BOX + 2.0f, kVDown.w * HK, kVDown.h * HK);
        }
    }

    nine(s, kHi, 4, X + P(l.boxX0) + ROW_PITCH * s_h - 2.0f, rowY - 2.0f, ROW_BOX + 4.0f, ROW_BOX + 4.0f, 4);

    nine(s, kInset, 2, X + PX(l.leftInset[0]), YB + P(INSET_Y) + ROW_DY, PX(l.leftInset[1]), P(INSET_H), 2 * HK);
    nine(s, kInset, 2, X + PX(l.rightInset[0]), YB + P(INSET_Y) + ROW_DY, PX(l.rightInset[1]), P(INSET_H), 2 * HK);

    const float gx = X + PX(l.gridX), gy = YB + P(l.gridY) + ROW_DY;

    const int r = currentRecipe();
    const LceRecipeInfo* info = r >= 0 ? &all[r] : 0;
    if (info) {
        ItemInstance res = info->recipe->getResultItem();
        wrapped(s, getBlockName(res.id, (unsigned char)res.data), gx + PX(l.name[0]), gy + P(l.name[1]),
                PX(l.name[2]), P(l.name[3]), true);
    }
    for (int y = 0; y < l.gridN; ++y)
        for (int x = 0; x < l.gridN; ++x) {
            int c = x + y * 3;
            float cx = gx + PX(l.inX0) + P(l.inPitch) * x, cy = gy + P(l.inY0 + l.inPitch * y);
            bool miss = info && ((info->missing >> c) & 1);
            nine(s, miss ? kRed : kSlot, LA_SLOT_CORNER, cx, cy, P(l.inCell), P(l.inCell), UI_BIG || l.gridN == 3 ? 1 : 2);
            if (info) item(s, info->grid[c], cx, cy, P(l.inCell), UI_BIG ? 16.0f : P(l.inCell - 6), false, false);
            if (miss) exclaim(s, cx, cy, l.inCell, false);
        }
    sprite(s, kArrow, gx + PX(l.arrowX), gy + P(l.arrowY) + (UI_BIG ? 0.0f : 5.0f), UI_BIG ? 22.0f : 33.0f, UI_BIG ? 15.0f : 22.0f,
           UI_BIG ? 0x4AFFFFFFu : 0xFFFFFFFFu);
    {
        float ox = gx + PX(l.outX), oy = gy + P(l.outY);
        bool red = info && !info->canMake;
        nine(s, red ? kRed : kSlot, LA_SLOT_CORNER, ox, oy, outBox(), outBox(), 2 * HK);
        if (info) item(s, info->recipe->getResultItem(), ox, oy, outBox(), UI_BIG ? 16.0f : P(38), false, true);
        if (red) exclaim(s, ox, oy, 50.0f, true);
    }

    const float invLabelY = YB + P(l.invY) + ROW_DY - LCE_LABEL_GAP;
    if (s_panel == PANEL_INVENTORY) {
        lceDrawLabel(s, gx + PX(l.invLabel[0]), invLabelY, PX(l.invLabel[2]), 8.0f,
                     "Inventory", LCE_ALIGN_CENTRE);
        Inventory* inv = g_level.player->inventory;
        const float c = P(INV_CELL);
        for (int i = 0; i < 36; ++i) {
            int storage = i < 27 ? 9 + i : i - 27;

            float cx = X + PX(l.rightInset[0]) + floorf((PX(l.rightInset[1]) - 9.0f * c) / 2.0f)
                     + c * ((i < 27 ? i : i - 27) % 9);
            float cy = (i < 27 ? YB + P(l.invY) + c * (i / 9) : YB + P(l.useY)) + ROW_DY;
            nine(s, kSlot, LA_SLOT_CORNER, cx, cy, c, c, 1);
            ItemInstance* it = inv->getItem(inv->firstGridSlot() + storage);
            if (it && !it->isNull()) item(s, *it, cx, cy, c, 16.0f, false, true);
        }
    } else if (s_panel == PANEL_DESCRIPTION) {
        if (r >= 0) {
            ItemInstance res = all[r].recipe->getResultItem();
            description(s, useDescription(res), gx + PX(l.html[0]), gy + P(l.html[1]), PX(l.html[2]));
        }
    } else if (r >= 0) {
        lceDrawLabel(s, gx + PX(l.invLabel[0]), invLabelY, PX(l.invLabel[2]), 8.0f,
                     "Ingredients", LCE_ALIGN_CENTRE);
        const LceRecipeInfo& info = all[r];
        for (int j = 0; j < info.n && j < 4; ++j) {
            float cx = gx + PX(l.ingX), cy = gy + P(l.ingY0 + l.ingPitch * j), c = P(l.ingSize);
            nine(s, kSlot, LA_SLOT_CORNER, cx, cy, c, c, 1);
            ItemInstance need(info.id[j], info.need[j], info.aux[j]);
            item(s, need, cx, cy, c, 16.0f, false, true);
            lceDrawLabel(s, cx + c + 4.0f, cy, PX(l.html[2]) - c - 4.0f, c,
                         getBlockName(need.id, (unsigned char)(need.data < 0 ? 0 : need.data)), LCE_ALIGN_LEFT);
        }
    }

#if defined(PLATFORM_PC)

    {
        float mx, my;
        inputPcPointer(&mx, &my);
        inputPcOwnCursor();
#if defined(PLATFORM_ANDROID)
        if (!inputTouchActive())
#endif
        {
        const struct { float x, y, w, h; } p = { LA_POINTER };
        textureBind(&s.guiAtlas);
        spriteDraw(&s.guiAtlas, floorf(mx - p.w / 2.0f), floorf(my - p.h / 2.0f), p.w, p.h,
                   p.x, p.y, p.w, p.h, 0xFFFFFFFFu);
        }
    }
#endif
    g_renderer.StateSetDepthTestEnable(true);
}
#endif

int lceCraftHints(ButtonHint* h) {
    int n = 0, r = currentRecipe();
    if (r >= 0 && lceRecipes()[r].canMake) h[n++] = menuFaceHint(true, "Create");
    h[n++] = menuFaceHint(false, "Exit");
#if defined(PLATFORM_3DS)
    static const char* kNext[2] = { "Description", "Recipe" };
#else
    static const char* kNext[3] = { "Show Description", "Show Ingredients", "Show Inventory" };
#endif
    h[n++] = (ButtonHint){ BTN_ICON_SQUARE, BTN_SQUARE, kNext[s_panel] };
    h[n++] = (ButtonHint){ menuShoulderIcon(false), BTN_LTRIGGER, "" };
    h[n++] = (ButtonHint){ menuShoulderIcon(true),  BTN_RTRIGGER, "Change Group" };
    return n;
}

static LceCraftScreen s_screen;
PLAYER_STATE(s_screen)
Screen& craftScreen() { return s_screen; }
