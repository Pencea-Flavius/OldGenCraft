
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "client/player/player.h"
#include "gpu/font.h"
#include "gpu/gui_atlas.h"
#include "gpu/sprite.h"
#include "platform/audio/sound.h"
#include "render/c3d/ctr_screens.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/crafting/crafting_menu.h"
#include "world/item/creative_items.h"
#include "world/level/level.h"
#include <cmath>
#include <cstdio>

extern Level g_level;
extern bool g_invOpen, g_creativeOpen;

int g_ctrCraftSize = Recipe::SIZE_2X2;

void ctrPanel(float x, float y, float h) {
    guiFill(x, y, 320, h, 0xFFC6C6C6u);
    guiFill(x, y, 320, 1, 0xFFDFDFDFu); guiFill(x, y + 1, 320, 1, 0xFFD5D5D5u);
    guiFill(x, y + 39, 320, 1, 0xFF868686u); guiFill(x, y + 40, 320, 2, CTR_DARK);
    guiFill(x, y + 42, 320, 1, 0xFFCECECEu);
    guiFill(x, y + 42, 1, h - 42, 0xFF444444u); guiFill(x + 1, y + 43, 1, h - 44, 0xFFCECECEu);
    guiFill(x + 318, y + 42, 1, h - 42, 0xFFA6A6A6u); guiFill(x + 319, y + 42, 1, h - 42, 0xFF000000u);
    guiFill(x + 1, y + h - 2, 318, 1, 0xFFA6A6A6u); guiFill(x, y + h - 1, 320, 1, 0xFF000000u);
}

void ctrSlot(float x, float y, float size, unsigned int fill) {
    guiFill(x, y, size, size, 0xFF383838u);
    guiFill(x + 1, y + 1, size - 1, size - 1, 0xFFFFFFFFu);
    guiFill(x + 1, y + 1, size - 2, size - 2, fill);
}

static void frame(float x, float y, float w, float h, unsigned int c) {
    guiFill(x, y, w, 1, c); guiFill(x, y + h - 1, w, 1, c);
    guiFill(x, y + 1, 1, h - 2, c); guiFill(x + w - 1, y + 1, 1, h - 2, c);
}
void ctrCursor(float x, float y, float size) {
    frame(x - 2, y - 2, size + 2, size + 2, 0xFF348358u);
    frame(x - 1, y - 1, size, size, CTR_GREEN);
}

void ctrBox(float x, float y, float w, float h, bool down) {
    guiFill(x, y, w, h, 0xFF000000u);
    guiFill(x + 1, y + 1, w - 2, h - 2, down ? 0xFF555555u : 0xFFFFFFFFu);
    guiFill(x + 3, y + 3, w - 4, h - 4, down ? 0xFFFFFFFFu : 0xFF555555u);
    guiFill(x + 3, y + 3, w - 6, h - 6, down ? 0xFFA6A6A6u : 0xFFC6C6C6u);
}

void ctrButton(MenuState& s, float x, float y, float w, float h, const char* label, bool lit) {
    ctrBox(x, y, w, h);
    if (lit) { frame(x, y, w, h, 0xFF348358u); frame(x + 1, y + 1, w - 2, h - 2, CTR_GREEN); }
    ctrText(s, x + w / 2, y + floorf(h / 2) - 7, label, 0xFF303030u, w - 12, LCE_ALIGN_CENTRE);
}

void ctrHotbar(MenuState& s, float x, float y, int selected) {
    x += CTR_BAR_X; y += CTR_BAR_Y;
    Inventory* inv = g_level.player->inventory;
    for (int i = 0; i < 9; i++) {
        ctrSlot(x + CTR_CELL * i, y);
        ItemInstance* it = inv->getLinked(i);
        if (it && !it->isNull()) drawGuiItem(s.font, *it, x + CTR_CELL * i, y, 32);
    }
    if (selected >= 0) ctrCursor(x + CTR_CELL * selected, y);
}

void ctrText(MenuState& s, float x, float y, const char* t, unsigned int colour, float room, int align) {
    if (!s.haveFont || !t || !t[0]) return;
    float w = fontTextWidth(&s.font, t), k = 2;
    if (w * 2 > room) { k = 1; y += 4; }
    w *= k;
    if (align == LCE_ALIGN_CENTRE) x -= floorf(w / 2);
    if (align == LCE_ALIGN_RIGHT) x -= w;
    fontDrawText(&s.font, floorf(x), y, t, colour, k);
}

void ctrArrow(float x, float cy, float w, unsigned int colour, float lit, int step) {
    const float half = 2.0f * step, head = 8.0f * step, end = floorf(w * lit);
    guiFill(x, cy - half, fminf(end, w - head), half * 2, colour);
    for (float c = w - head; c < end; c += step) {
        const float r = w - c;
        guiFill(x + c, cy - r, fminf((float)step, end - c), r * 2, colour);
    }
}

void ctrScroll(float x, float y, float h, bool up, bool down) {
    const float half = floorf(h / 2);
    for (int i = 0; i < 2; i++) {
        const float by = y + i * half;
        const bool on = i ? down : up;
        if (on) { guiFill(x, by, 32, half, 0xFF000000u); guiFill(x + 1, by + 1, 30, half - 2, 0xFF919191u); guiFill(x + 1, by + 1, 29, half - 3, 0xFFD3D3D3u); guiFill(x + 2, by + 2, 28, half - 4, 0xFFC6C6C6u); }
        else    { guiFill(x, by, 32, half, 0xFF000000u); guiFill(x + 1, by + 1, 30, half - 2, 0xFF303030u); }
        const unsigned int c = on ? 0xFFAAFFFFu : 0xFF808080u;
        const float cy = i ? by + half - 15 : by + 7;
        for (int k = 0; k < 4; k++) {
            const float r = 2.0f * (i ? 4 - k : k + 1);
            guiFill(x + 16 - r, cy + 2 * k, r * 2, 2, c);
        }
    }
}

void ctrTopBack(MenuState& s) {
    drawDirtBackground(s);
    guiFill(0, 0, 480, 272, 0x80000000u);
}
void ctrTopItem(MenuState& s, const ItemInstance& big, const char* title) {
    if (!big.isNull()) {
        ItemInstance one = big; one.count = 1;
        drawGuiItem(s.font, one, 240 - 48, CTR_Y0 + 30, 96, 0xFFFFFFFFu, false);
    }
    ctrText(s, 240, CTR_Y0 + 153, title, 0xFFFFFFFFu, 390, LCE_ALIGN_CENTRE);
}
void ctrTopName(MenuState& s, const char* name, unsigned int colour) {
    const float x = 40, y = CTR_Y0 + 176;
    guiFill(x, y, 400, 28, 0xFFB2B2B2u); guiFill(x, y + 1, 400, 27, 0xFF8C8C8Cu);
    guiFill(x, y + 2, 400, 26, 0xFF383838u);
    guiFill(x, y + 26, 400, 1, CTR_DARK); guiFill(x, y + 27, 400, 1, 0xFF727272u);
    ctrText(s, 240, y + 7, name, colour, 390, LCE_ALIGN_CENTRE);
}
void ctrTopRecipe(MenuState& s, const CtrRecipe* r, const char* name) {
    const float x = 40, y = CTR_Y0 + 28;
    guiFill(x, y, 400, 138, 0xFFC6C6C6u);
    guiFill(x, y, 400, 1, 0xFFD8D8D8u); guiFill(x, y + 1, 400, 1, 0xFFD0D0D0u); guiFill(x, y + 137, 400, 1, 0xFF9E9E9Eu);
    if (!r) return;
    const float cy = CTR_Y0 + 98, gx = x + 89 - CTR_CELL * r->cols / 2, gy = cy - CTR_CELL * r->rows / 2;
    for (int i = 0; i < r->cols * r->rows; i++) {
        const int c = r->cols > 2 || r->rows == 1 ? i : i % 2 + i / 2 * 3;
        const float cx = gx + CTR_CELL * (i % r->cols), ry = gy + CTR_CELL * (i / r->cols);
        ctrSlot(cx, ry, 33, (r->missing >> c) & 1 ? 0xFF0000FFu : 0xFF8B8B8Bu);
        ItemInstance it = r->in[c];
        if (it.isNull()) continue;
        if (it.data < 0) it.data = 0;
        drawGuiItem(s.font, it, cx, ry, 32);
    }
    ctrArrow(x + 190, cy, 64, r->can ? CTR_GREEN : CTR_DARK);
    ctrSlot(x + 313, CTR_Y0 + 81);
    drawGuiItem(s.font, r->out, x + 313, CTR_Y0 + 81, 32);
    ctrText(s, x + 268, CTR_Y0 + 120, name, 0xFF101010u, 252, LCE_ALIGN_CENTRE);
}

struct Cell { float x, y, w, h; };
static bool creative() { return g_level.player && g_level.player->inventory->isCreative(); }
int ctrTabCount() {
    int g[LCE_GROUP_COUNT];
    return creative() ? (int)CREATIVE_TABS : lceTabGroups(g_ctrCraftSize, g);
}
static float tabPitch() { const int n = ctrTabCount(); return n > 7 ? 34 : n > 6 ? 36 : 38; }
static float tabX(int i) {
    const int n = ctrTabCount();
    if (i < 0) return n > 6 ? 283 : 264;
    return (n > 7 ? 5 : n > 6 ? 8 : 18) + tabPitch() * i;
}
void ctrTabs(MenuState& s, int selected) {
    static const Cell kGroup[LCE_GROUP_COUNT] = {
        { LA_C_ICON_STRUCTURES }, { LA_C_ICON_TOOLS }, { LA_C_ICON_FOOD }, { LA_C_ICON_ARMOUR },
        { LA_C_ICON_MECHANISMS }, { LA_C_ICON_TRANSPORT }, { LA_C_ICON_DECORATION } };
    static const Cell kPage[CREATIVE_TABS] = {
        { LA_C_ICON_STRUCTURES }, { LA_C_ICON_DECORATION }, { LA_C_ICON_REDSTONE_TRANSPORT }, { LA_C_ICON_MATERIALS },
        { LA_C_ICON_FOOD }, { LA_C_ICON_TOOLS }, { LA_C_ICON_BREWING }, { LA_C_ICON_MISC } };
    int groups[LCE_GROUP_COUNT];
    lceTabGroups(g_ctrCraftSize, groups);
    const float y = CTR_Y0 + 202;
    guiFill(CTR_X0, y + 1, 320, 37, 0xFF3A3A3Au);
    for (int i = -1; i < ctrTabCount(); i++) {
        const float x = CTR_X0 + tabX(i), w = 35;
        const bool on = i == selected;
        guiFill(x, y, w, 36, 0xFF000000u);
        if (on) { guiFill(x + 1, y - 1, w - 2, 36, 0xFFC6C6C6u); guiFill(x + w - 2, y, 1, 35, 0xFF555555u); }
        else guiFill(x + 1, y + 1, w - 2, 34, 0xFF8B8B8Bu);
        if (i < 0) drawBlockIcon(BLOCK_CHEST, 0, x + 1, y + 1, 32);
        else {
            const Cell& c = creative() ? kPage[i] : kGroup[groups[i]];
            textureBind(&s.guiAtlas);
            spriteDraw(&s.guiAtlas, x + 1, y + 1, c.w, c.h, c.x, c.y, c.w, c.h, 0xFFFFFFFFu);
        }
    }
}
int ctrTabAt(float x, float y) {
    x -= CTR_X0;
    if (y < CTR_Y0 + 202) return -2;
    for (int i = -1; i < ctrTabCount(); i++) if (x >= tabX(i) && x < tabX(i) + 35) return i;
    return -2;
}
void ctrGoTab(int tab) {
    const int n = ctrTabCount();
    g_invOpen = g_creativeOpen = g_craftOpen = false;
    if (tab < 0 || tab >= n) { g_invOpen = true; lceInventoryOpen(); }
    else if (creative()) { g_creativeOpen = true; lceCreativeOpen(); lceCreativeSetTab(tab); }
    else { craftOpen(g_ctrCraftSize); craftSetTab(tab); }
    uiSound(UI_SFX_FOCUS);
}

static const int COLS = 8, ROWS = 3;
static const float LIST_Y = 95, MAKE_X = 194, MAKE_Y = 51, MAKE_W = 90, MAKE_H = 32;
static int rowsOf(int n) { return (n + COLS - 1) / COLS; }
void CtrList::show(int n) {
    if (pick >= n) pick = n - 1;
    if (pick < 0) pick = 0;
    const int row = pick / COLS;
    if (top > row) top = row;
    if (top < row - ROWS + 1) top = row - ROWS + 1;
}
bool CtrList::keys(unsigned int pressed, int n) {
    if (n <= 0) return false;
    const int was = pick;
    if (pressed & BTN_LEFT)  pick = pick ? pick - 1 : n - 1;
    if (pressed & BTN_RIGHT) pick = pick + 1 < n ? pick + 1 : 0;
    if (pressed & BTN_UP)    pick = pick >= COLS ? pick - COLS : (rowsOf(n) - 1) * COLS + pick;
    if (pressed & BTN_DOWN)  pick = pick + COLS < n ? pick + COLS : pick / COLS < rowsOf(n) - 1 ? n - 1 : pick % COLS;
    if (pick != was) show(n);
    return pick != was;
}
void CtrList::drag(int n) {
    float x, y;
    const int rows = ctrDragRows(&x, &y), most = rowsOf(n) - ROWS;
    if (!rows || most <= 0 || y < CTR_Y0 + LIST_Y || y >= CTR_Y0 + LIST_Y + ROWS * CTR_CELL) return;
    top += rows;
    top = top < 0 ? 0 : top > most ? most : top;
    ctrDragTake();
}
CtrList::Tap CtrList::tap(float x, float y, int n) {
    x -= CTR_X0; y -= CTR_Y0;
    if (x >= MAKE_X && x < MAKE_X + MAKE_W && y >= MAKE_Y && y < MAKE_Y + MAKE_H) return MAKE;
    if (y < LIST_Y || y >= LIST_Y + ROWS * CTR_CELL) return OTHER;
    if (x >= 280 && x < 313) {
        const int most = rowsOf(n) > ROWS ? rowsOf(n) - ROWS : 0;
        top += y < LIST_Y + 50 ? -ROWS : ROWS;
        top = top < 0 ? 0 : top > most ? most : top;
        return NONE;
    }
    const int c = (int)((x - 8) / CTR_CELL), i = (top + (int)((y - LIST_Y) / CTR_CELL)) * COLS + c;
    if (x < 8 || c >= COLS || i >= n) return NONE;
    pick = i;
    return PICKED;
}
void CtrList::draw(MenuState& s, const char* title, int n, ItemInstance (*at)(int, bool*)) const {
    ctrText(s, CTR_X0 + 9, CTR_Y0 + 60, title, 0xFFFFFFFFu, 182, LCE_ALIGN_LEFT);
    if (pick < n) {
        bool can = false;
        ItemInstance it = at(pick, &can);
        const float x = CTR_X0 + MAKE_X, y = CTR_Y0 + MAKE_Y;
        guiFill(x, y, MAKE_W, MAKE_H, 0xFF3A3A3Au);
        guiFill(x + 1, y + 1, MAKE_W - 2, MAKE_H - 2, can ? 0xFF59AB7Fu : 0xFFA5A5A5u);
        guiFill(x + 1, y + 1, MAKE_W - 3, MAKE_H - 3, can ? 0xFF97EEC0u : 0xFF666666u);
        guiFill(x + 2, y + 2, MAKE_W - 4, MAKE_H - 4, can ? CTR_GREEN : 0xFF8B8B8Bu);
        char num[16];
        snprintf(num, sizeof num, "%d x", can ? it.count : 0);
        ctrText(s, x + 53, y + 9, num, 0xFF101010u, 60, LCE_ALIGN_RIGHT);
        drawGuiItem(s.font, it, x + 56, y, 32, 0xFFFFFFFFu, false);
    }
    for (int i = 0; i < COLS * ROWS; i++) {
        const float x = CTR_X0 + 8 + CTR_CELL * (i % COLS), y = CTR_Y0 + LIST_Y + CTR_CELL * (i / COLS);
        const int j = top * COLS + i;
        ctrSlot(x, y);
        if (j >= n) continue;
        bool can = false;
        const ItemInstance it = at(j, &can);
        drawGuiItem(s.font, it, x, y, 32, can ? 0xFFFFFFFFu : 0x84FFFFFFu, false);
    }
    if (pick < n && pick / COLS >= top && pick / COLS < top + ROWS)
        ctrCursor(CTR_X0 + 8 + CTR_CELL * (pick % COLS), CTR_Y0 + LIST_Y + CTR_CELL * (pick / COLS - top));
    ctrScroll(CTR_X0 + 280, CTR_Y0 + LIST_Y, 101, top > 0, top + ROWS < rowsOf(n));
}
#endif
