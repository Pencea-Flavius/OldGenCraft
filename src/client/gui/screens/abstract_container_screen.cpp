
#include "world/level/local_players.h"
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/achievements.h"
#include "render/render_manager.h"
#include "world/item/enchantment/enchantment.h"
#include "world/item/potion_item.h"
#include <cstring>
#include "platform/input.h"
#include <cmath>

#include "client/gui/screens/abstract_container_screen.h"
#include "world/item/armor_item.h"
#include "client/player/player.h"
#include "client/gui/hud.h"
#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#include "platform/audio/sound.h"
#include "world/inventory/inventory.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "client/gui/game_hints.h"
#if defined(PLATFORM_ANDROID)
#include "platform/android/android.h"
int g_panelSize = 0;

float g_openPanelW = 0.0f;
void guiPanelFocus(float y, float w, float h) {
    g_openPanelW = w;
    if (g_panelSize && inputTouchActive()) glesUiFocus(w, y + h / 2.0f, h);
}

bool guiPanelMakesRoom(float w) {
    int sw, sh; float l, t, r, b;
    androidScreen(&sw, &sh);
    glesToCanvas(0, 0, &l, &t); glesToCanvas((float)sw, (float)sh, &r, &b);
    return HINT_POPUP_X - 8.0f - w >= fmaxf(l, 0.0f) + 4.0f && HINT_POPUP_X + HINT_POPUP_W <= r - 4.0f;
}
static bool bigPanels() { return 22 * glesUiPlainScale() < 0.12f * androidDpi(); }
#endif

extern int g_splitVertical;

static bool sideBySide() { return g_level.playerCount > 1 && g_splitVertical; }

static unsigned int rgbToAbgr(int rgb) {
    return 0xFF000000u | ((rgb & 0xFF) << 16) | (rgb & 0xFF00) | ((rgb >> 16) & 0xFF);
}

static void colourList(char* out, int cap, const char* head, const unsigned char* c, int n) {
    static const char* const kDye[16] = { "Black", "Red", "Green", "Brown", "Blue", "Purple", "Cyan", "Light Gray",
                                          "Gray", "Pink", "Lime", "Yellow", "Light Blue", "Magenta", "Orange", "White" };
    int len = snprintf(out, cap, "%s", head);
    for (int i = 0; i < n && len < cap; i++) len += snprintf(out + len, cap - len, i ? ", %s" : "%s", kDye[c[i] & 15]);
}
static int fireworkText(const ItemInstance& it, char (*store)[64], unsigned int* colour, int maxLines) {
    static const char* const kType[5] = { "Small Ball", "Large Ball", "Star-shaped", "Creeper-shaped", "Burst" };
    Firework f;
    int n = 0;
    if (!fireworkGet(it.extra, &f)) return 0;
    const char* in = "";
    if (it.id == ITEM_FIREWORKS) { snprintf(store[n++], 64, "Flight Duration: %d", f.flight); in = "  "; }
    for (int i = 0; i < f.n && n + 5 <= maxLines; i++) {
        const FireworkStar& s = f.star[i];
        snprintf(store[n++], 64, "%s", s.type < 5 ? kType[s.type] : "Unknown Shape");
        colourList(store[n++], 64, in, s.color, s.nColors);
        if (s.nFade) { char head[16]; snprintf(head, sizeof head, "%sFade to ", in); colourList(store[n++], 64, head, s.fade, s.nFade); }
        if (s.trail)   snprintf(store[n++], 64, "%sTrail", in);
        if (s.flicker) snprintf(store[n++], 64, "%sTwinkle", in);
    }
    for (int i = 0; i < n; i++) colour[i] = 0xFFAAAAAAu;
    return n;
}

static void drawItemTooltip(MenuState& s, Font& font, const ItemInstance& it, float tx, float ty) {
    const float U = UI_SCALE;
    const char* name = getHoverName(it);
    if (!name || !name[0]) return;
    const int MAXL = 20;
    char store[MAXL][64];
    unsigned int colour[MAXL];
    int n = 0;

    if (it.id == ITEM_POTION) {
        char extra[256] = "";
        int harmful = PotionItem::hoverText(it.data, extra, sizeof extra);
        for (char* p = extra; *p && n < MAXL; ) {
            char* nl = strchr(p, '\n');
            if (nl) *nl = 0;
            snprintf(store[n], sizeof store[n], "%s", p);
            colour[n] = (harmful >> n) & 1 ? 0xFF5555FFu : 0xFFAAAAAAu;
            n++;
            if (!nl) break;
            p = nl + 1;
        }
    }
    if (it.id == ITEM_WRITTEN_BOOK && bookAuthor(it)[0]) {
        snprintf(store[n], sizeof store[n], "by %s", bookAuthor(it));
        colour[n++] = 0xFFAAAAAAu;
    }
    if (it.id == ITEM_FIREWORKS || it.id == ITEM_FIREWORKS_CHARGE) n = fireworkText(it, store, colour, MAXL);

    for (int i = 0; i < it.enchCount && n < MAXL; i++) {
        if (it.storedEnch != (it.id == ITEM_ENCHANTED_BOOK)) break;
        const Enchantment* e = Enchantment::byId(it.ench[i][0]);
        if (!e) continue;
        e->getFullname(it.ench[i][1], store[n], sizeof store[n]);
        colour[n++] = 0xFFFFFFFFu;
    }
#if defined(PLATFORM_3DS)
    (void)U; (void)s; (void)tx; (void)ty;
    for (int i = 0; i < n; i++) fontDrawTextShadow(&font, 46, CTR_Y0 + 8 + 10 * i, store[i], colour[i], 1.0f);
#else
    float tw = (float)fontTextWidth(&font, name);
    for (int i = 0; i < n; i++) { float lw = (float)fontTextWidth(&font, store[i]); if (lw > tw) tw = lw; }
    float pw = tw + 8.0f, ph = 16.0f + 10.0f * n;
    const float right = 480.0f;
    if (tx + pw > right) tx = right - pw;
    drawNinePatch(s, LA_TIP, LA_TIP_CORNER, tx / U, ty / U, pw / U, ph / U,
                  LA_TIP_CORNER / U, 0xFFFFFFFFu, &s.guiAtlas);
    Item* item = it.getItem();
    int title = it.hasCustomHoverName() ? 0xFFB82E : item ? item->getRarityColor(it) : Item::RARITY_COMMON;
    fontDrawText(&font, tx + 4.0f, ty + 4.0f, name, rgbToAbgr(title), 1.0f);
    for (int i = 0; i < n; i++)
        fontDrawText(&font, tx + 4.0f, ty + 14.0f + 10.0f * i, store[i], colour[i], 1.0f);
#endif
}

extern Level g_level;

static const float POINTER_STEP   = 13.0f * 0.6f * LCE_K;
static const float POINTER_SIZE   = 26.0f * LCE_K;
static const int   RAMP_TICKS     = 7;
static const int   TAP_TICKS      = 15;
static const float TAP_THRESHOLD  = 0.3f;

static const float STICK_DEADZONE = 0.2f;

static const int   SNAP_IDLE_STEPS = 8;

LceContainerScreen::LceContainerScreen(float w, float h, const LceGrid* g, int n,
                                       int inv, int use, int start)
#if defined(PLATFORM_3DS)
    : panelW(320.0f + 0 * w), panelH(240.0f + 0 * h), px0(CTR_X0), py0(CTR_Y0),
#else
    : panelW(w), panelH(h), px0(floorf((480.0f - w) / 2.0f)),

      py0(fminf(floorf((272.0f - h) / 2.0f), UI_PANEL_BOTTOM - h)),
#endif
      ptrX(0), ptrY(0), grids(g), ngrids(n), invGrid(inv), useGrid(use), startGrid(start),
      inputTicks(0), idleSteps(0), tap(TAP_NO_INPUT), curGrid(-1), curX(-1), curY(-1),
      active(false) {
#if defined(PLATFORM_TV)
    fits[0] = { w, h, g };
    fits[1].g = 0;
#endif
}

void LceContainerScreen::fit() {
#if defined(PLATFORM_TV)
    const int k = UI_BIG && fits[1].g ? 1 : 0;
    if (grids == fits[k].g) return;
    grids = fits[k].g;
    panelW = fits[k].w; panelH = fits[k].h;
    px0 = floorf((480.0f - panelW) / 2.0f);
    py0 = fminf(floorf((272.0f - panelH) / 2.0f), UI_PANEL_BOTTOM - panelH);
    if (active) { if (curGrid < 0) { curGrid = startGrid; curX = curY = 0; } centreOf(curGrid, curX, curY); }
#endif
}

void LceContainerScreen::slotRect(int i, float* x, float* y, float* cell) const {
    for (int k = 0; k < ngrids; ++k) {
        const LceGrid& g = grids[k];
        int j = i - g.first;
#if defined(PLATFORM_3DS)
        j -= topOf(k) * g.cols;
#endif
        if (j < 0 || j >= g.cols * g.rows) continue;
        *x = px0 + g.x + g.cell * (j % g.cols);
        *y = py0 + g.y + g.cell * (j / g.cols);
        if (cell) *cell = g.cell;
        return;
    }
    *x = *y = -100.0f; if (cell) *cell = 0.0f;
}

void LceContainerScreen::centreOf(int grid, int cx, int cy) {
    const LceGrid& g = grids[grid];
    ptrX = px0 + g.x + g.cell * cx + floorf(g.cell / 2.0f);
    ptrY = py0 + g.y + g.cell * cy + floorf(g.cell / 2.0f);
}

int LceContainerScreen::slotUnder(float x, float y, int* grid, int* sx, int* sy) const {
    for (int k = 0; k < ngrids; ++k) {
        const LceGrid& g = grids[k];
        float gx = px0 + g.x, gy = py0 + g.y;
        if (x < gx || y < gy || x > gx + g.cell * g.cols || y > gy + g.cell * g.rows) continue;
        int cx = (int)((x - gx) / g.cell), cy = (int)((y - gy) / g.cell);
        if (cx >= g.cols) cx = g.cols - 1;
        if (cy >= g.rows) cy = g.rows - 1;
        if (grid) { *grid = k; *sx = cx; *sy = cy; }
#if defined(PLATFORM_3DS)
        cy += topOf(k);
#endif
        return g.first + cy * g.cols + cx;
    }
    return -1;
}

bool LceContainerScreen::outsidePanel(float x, float y) const {
    return x < px0 || x > px0 + panelW || y < py0 || y > py0 + panelH;
}

bool LceContainerScreen::isPlayerSlot(int i) const {
    const LceGrid& b = grids[useGrid];
    if (i >= b.first && i < b.first + 9) return true;
    if (invGrid < 0) return false;
    const LceGrid& a = grids[invGrid];
    return i >= a.first && i < a.first + 27;
}
int LceContainerScreen::storageIndex(int i) const {
    int first = g_level.player->inventory->firstGridSlot();
    const LceGrid& use = grids[useGrid];
    if (i >= use.first && i < use.first + 9) return first + (i - use.first);
    return first + 9 + (i - grids[invGrid].first);
}

void LceContainerScreen::load() {
    Inventory* inv = g_level.player->inventory;
    for (int i = 0; i < menu.count; ++i) {
        if (!isPlayerSlot(i)) continue;
        ItemInstance* it = inv->getItem(storageIndex(i));
        menu.slots[i] = it ? *it : ItemInstance();
        if (menu.slots[i].isNull()) menu.slots[i].setNull();
    }
    loadOwn();
    for (int i = 0; i < menu.count; ++i) loaded[i] = menu.slots[i];
}

void LceContainerScreen::writeBack() {
    Inventory* inv = g_level.player->inventory;
    for (int i = 0; i < menu.count; ++i) {
        ItemInstance& now = menu.slots[i];
        const ItemInstance& was = loaded[i];
        if (now.matches(&was) && now.count == was.count) continue;
        if (isPlayerSlot(i)) inv->setItem(storageIndex(i), now.isNull() ? nullptr : &now);
        else                 writeOwn(i);
    }
    for (int i = 0; i < menu.count; ++i) loaded[i] = menu.slots[i];
}

LceContainerScreen* LceContainerScreen::s_open = 0;
PLAYER_STATE_AS(s_open, LceContainerScreen::s_open)

void LceContainerScreen::removed() {
    if (g_level.player && !menu.carried.isNull())
        g_level.player->drop(new ItemInstance(menu.carried));
    menu.carried.setNull();
    active = false;
}

void LceContainerScreen::open() {
    fit();
    if (active) return;
    active = true;
    initMenu(menu);
#if defined(PLATFORM_3DS)
    gridTop[0] = gridTop[1] = 0;
#endif

    curGrid = startGrid; curX = 0; curY = 0;
    centreOf(startGrid, 0, 0);
    inputTicks = 0; idleSteps = 0; tap = TAP_NO_INPUT;
#if defined(PLATFORM_ANDROID)
    dragging = dragged = dragOver = false;
#endif
}

void LceContainerScreen::pointAt(int grid, int cx, int cy) {
    curGrid = grid; curX = cx; curY = cy;
    centreOf(grid, cx, cy);
    idleSteps = SNAP_IDLE_STEPS;
}

void LceContainerScreen::click(int slot, int button, bool quick) {
    const bool valid = slot >= 0 && slot < menu.count;
    const int colour = valid ? menu.slots[slot].customColor : -1, id = valid ? menu.slots[slot].id : 0;
    menu.clicked(slot, button, quick);
    if (valid && menu.slots[slot].id == id && menu.slots[slot].customColor != colour) achievementsOnDyed(id);
    writeBack();
}

void LceContainerScreen::drawPanel(MenuState& s) {
#if defined(PLATFORM_3DS)
    (void)s;
    ctrPanel(px0, py0, hasTabs() ? 203 : 240);
    return;
#endif
    const float U = UI_SCALE;
    float y = py0, h = panelH;
#if defined(PLATFORM_ANDROID)
    if (h > glesUiTall()) { h = glesUiTall(); y += floorf((panelH - h) / 2.0f); }
#endif
    drawNinePatch(s, LA_PANEL, LA_PANEL_CORNER, px0 / U, y / U, panelW / U, h / U,
                  LA_PANEL_DRAW / U, 0xFFFFFFFFu, &s.guiAtlas);
}

void LceContainerScreen::close() {
    removed();

    uiSound(UI_SFX_BACK);
    setClosed();
    if (s_open == this) s_open = 0;
}

static LceContainerScreen::Tap tapInputType(float x, float y) {
    const float T = TAP_THRESHOLD;
    if (fabsf(x) < T && fabsf(y) < T) return LceContainerScreen::TAP_NO_INPUT;
    if (x < -T && fabsf(y) < T)       return LceContainerScreen::TAP_LEFT;
    if (x >  T && fabsf(y) < T)       return LceContainerScreen::TAP_RIGHT;
    if (y < -T && fabsf(x) < T)       return LceContainerScreen::TAP_DOWN;
    if (y >  T && fabsf(x) < T)       return LceContainerScreen::TAP_UP;
    return LceContainerScreen::TAP_NONE;
}

void LceContainerScreen::updateSlotPosition(int grid, int newGrid, Tap dir, int* tx, int* ty,
                                            int xOffset) {
    const int cols = grids[newGrid].cols, rows = grids[newGrid].rows;
    int off = *tx - xOffset;
    if (newGrid != grid) {
        if (dir == TAP_UP)   *ty = rows - 1;
        if (dir == TAP_DOWN) *ty = 0;
        if (*ty < 0) *ty = 0;
        *tx = off < 0 ? 0 : off >= cols ? cols - 1 : off;
    } else {
        *tx = off < 0 ? cols - 1 : off >= cols ? 0 : off;
    }
}

static float stickAxis(float v) {
    float a = fabsf(v);
    if (a < STICK_DEADZONE) return 0.0f;
    a = (a - STICK_DEADZONE) / (1.0f - STICK_DEADZONE);
    if (a > 1.0f) a = 1.0f;
    return v < 0.0f ? -a : a;
}

#if defined(PLATFORM_3DS)
bool LceContainerScreen::scrollGrid(int grid, int rows) {
    if (grid > 1) return false;
    const int most = gridRows(grid) - grids[grid].rows, was = gridTop[grid];
    int to = was + rows;
    to = to > most ? most : to;
    gridTop[grid] = to < 0 ? 0 : to;
    return gridTop[grid] != was;
}

int LceContainerScreen::nextGrid(Tap dir, int* tx, int* ty) const {
    const bool upDown = dir == TAP_UP || dir == TAP_DOWN;
    const float sign = dir == TAP_UP || dir == TAP_LEFT ? -1.0f : 1.0f;
    float best = 1e9f;
    int grid = curGrid;
    const LceGrid& c = grids[curGrid];
    const float x0 = c.x + c.cell * (curX + 0.5f), y0 = c.y + c.cell * (curY + 0.5f);
    for (int k = 0; k < ngrids; ++k)
        for (int j = 0; j < grids[k].cols * grids[k].rows; ++j) {
            const LceGrid& g = grids[k];
            const int cx = j % g.cols, cy = j / g.cols;
            const float dx = g.x + g.cell * (cx + 0.5f) - x0, dy = g.y + g.cell * (cy + 0.5f) - y0;
            float along = (upDown ? dy : dx) * sign;
            const float off = fabsf(upDown ? dx : dy);
            if ((k == curGrid && cx == curX && cy == curY) || fabsf(along) < 6.0f || (!upDown && off > 40.0f)) continue;
            if (along < 0.0f) along += 1000.0f;
            const float d = along + off * (upDown ? 0.5f : 4.0f);
            if (d < best) { best = d; grid = k; *tx = cx; *ty = cy; }
        }
    if (best == 1e9f) { *tx = curX; *ty = curY; }
    return grid;
}
void LceContainerScreen::stowCarried() {
    if (menu.carried.isNull()) return;
    ItemInstance left = menu.carried;
    menu.carried.setNull();
    if (!g_level.player->inventory->add(left)) g_level.player->drop(new ItemInstance(left));
}
#endif

void LceContainerScreen::pointerTick() {
    InputPad pad; inputSticks(&pad);
    float ix = stickAxis(((int)pad.lx - 128) / 128.0f);
    float iy = -stickAxis(((int)pad.ly - 128) / 128.0f);
    bool stickInput = false;
#if defined(PLATFORM_3DS)

    {
        static int held = 0;
        PLAYER_STATE(held)
        static Tap way = TAP_NO_INPUT;
        PLAYER_STATE(way)
        const Tap now = fabsf(ix) < 0.4f && fabsf(iy) < 0.4f ? TAP_NO_INPUT
                      : fabsf(ix) > fabsf(iy) ? (ix < 0 ? TAP_LEFT : TAP_RIGHT) : (iy < 0 ? TAP_DOWN : TAP_UP);
        if (now != way) { way = now; held = 0; }
        if (now != TAP_NO_INPUT && (held == 0 || (held >= 18 && (held - 18) % 6 == 0))) tap = now;
        held++;
        ix = iy = 0.0f;
    }
#endif

    if (ix != 0.0f || iy != 0.0f) {
        float dirX = ix > 0.0f ? 1.0f : ix < 0.0f ? -1.0f : 0.0f;
        float dirY = iy > 0.0f ? 1.0f : iy < 0.0f ? -1.0f : 0.0f;
        Tap t = tapInputType(ix, iy);
        if (tap == TAP_NO_INPUT) tap = t;
        else if (tap >= TAP_UP && t != tap && t != TAP_NO_INPUT) tap = TAP_NONE;

        float fx = ix * ix * dirX * POINTER_STEP, fy = iy * iy * dirY * POINTER_STEP;
        float scale = 1.0f;
        if (inputTicks < RAMP_TICKS) { ++inputTicks; scale = (float)inputTicks / RAMP_TICKS; }
        else if (inputTicks < TAP_TICKS) ++inputTicks;
        else tap = TAP_NONE;
        ptrX += fx * scale;
        ptrY -= fy * scale;

        if (dirX != 0.0f) ptrX += dirX * 0.999999f;
        if (dirY != 0.0f) ptrY -= dirY * 0.999999f;
        ptrX = floorf(ptrX); ptrY = floorf(ptrY);
        idleSteps = 0;
        stickInput = true;
    } else {
        inputTicks = 0;
        ++idleSteps;
    }

#if defined(MENU_POINTER)

    {
        float mx, my;
        if (inputPcPointer(&mx, &my)) { ptrX = floorf(mx); ptrY = floorf(my); idleSteps = 0; }
    }
#endif

    const float minX = px0 - POINTER_SIZE, maxX = px0 + panelW + POINTER_SIZE;
    const float minY = py0 - POINTER_SIZE, maxY = py0 + panelH + POINTER_SIZE / 2.0f;
    if (ptrX < minX) ptrX = minX; else if (ptrX > maxX) ptrX = maxX;
    if (ptrY < minY) ptrY = minY; else if (ptrY > maxY) ptrY = maxY;

    int g, sx, sy;
    if (slotUnder(ptrX, ptrY, &g, &sx, &sy) < 0) {
#if defined(PLATFORM_3DS)
        if (tap >= TAP_UP) { pointAt(startGrid, 0, 0); tap = TAP_NO_INPUT; return; }
#endif
        tap = TAP_NONE; curGrid = -1; curX = curY = -1;
        return;
    }
    if (g != curGrid || sx != curX || sy != curY) {
        if (stickInput) tap = TAP_NONE;
        curGrid = g; curX = sx; curY = sy;
    }
    if (stickInput) return;

    int dx = curX, dy = curY;
    switch (tap) {
        case TAP_UP:    dy -= 1; break;
        case TAP_DOWN:  dy += 1; break;
        case TAP_LEFT:  dx -= 1; break;
        case TAP_RIGHT: dx += 1; break;
        default: break;
    }
    if (tap >= TAP_UP) {
        int ng = curGrid;
        if (dx < 0 || dx >= grids[ng].cols || dy < 0 || dy >= grids[ng].rows)
#if defined(PLATFORM_3DS)
        {
            if (scrollGrid(ng, dy < 0 ? -1 : dy >= grids[ng].rows ? 1 : 0)) dy = curY;
            else ng = nextGrid(tap, &dx, &dy);
        }
#else
            ng = sectionInDirection(ng, tap, &dx, &dy);
#endif
        curGrid = ng; curX = dx; curY = dy;
        centreOf(ng, dx, dy);
        idleSteps = SNAP_IDLE_STEPS;
    } else if (idleSteps >= SNAP_IDLE_STEPS) {
        centreOf(curGrid, curX, curY);
    }
    tap = TAP_NO_INPUT;
}

#if defined(PLATFORM_ANDROID)
void LceContainerScreen::dragBack(int from) {
    if (menu.carried.isNull() || from < 0 || !menu.mayPlace(from, menu.carried)) return;
    if (menu.slots[from].isNull() || menu.slots[from].matches(&menu.carried)) click(from, 0, false);
}

void LceContainerScreen::touchPointer() {
    if (dragOver) dragging = dragged = dragOver = false;
    inputPcPointer(&ptrX, &ptrY);
    const int phase = inputTouchDrag(&dragX, &dragY);
    if (phase & 1) {
        dragged = true;
        dragFrom = -1;
        const int from = slotUnder(dragX, dragY, 0, 0, 0);
        if (menu.carried.isNull() && from >= 0 && !menu.slots[from].isNull()) {
            uiSound(UI_SFX_PRESS);
            dragTake(from);
            dragFrom = from;
        }
        dragging = !menu.carried.isNull();
    }
    if (dragged && !dragging) dragPanel(dragX, dragY, ptrX, ptrY);
    if (phase & 2) {
        if (dragging && !menu.carried.isNull()) {
            const int to = slotUnder(ptrX, ptrY, 0, 0, 0);
            uiSound(UI_SFX_PRESS);
            if (to >= 0) dragDrop(to);
            else if (outsidePanel(ptrX, ptrY)) {
                ItemInstance d = menu.clickedOutside(0);
                if (!d.isNull()) g_level.player->drop(new ItemInstance(d));
                writeBack();
            }
            dragBack(dragFrom);
        }
        dragOver = true;
    }
}
#endif

void LceContainerScreen::handleInput(MenuState& s, unsigned int pressed, unsigned int ) {
    (void)s;

    if (!g_level.player || !valid()) { removed(); setClosed(); if (s_open == this) s_open = 0; return; }
    open();
    load();

    if (pressed & BTN_UP)    tap = TAP_UP;
    if (pressed & BTN_DOWN)  tap = TAP_DOWN;
    if (pressed & BTN_LEFT)  tap = TAP_LEFT;
    if (pressed & BTN_RIGHT) tap = TAP_RIGHT;
#if defined(PLATFORM_3DS)
    {
        float x, y;
        int g, cx, cy;
        const int rows = ctrDragRows(&x, &y);
        if (rows && slotUnder(x, y, &g, &cx, &cy) >= 0) {
            const bool moved = scrollGrid(g, rows);
            if (moved || scrollGrid(g, -1)) { if (!moved) scrollGrid(g, 1); ctrDragTake(); }
        }
    }
#endif
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) touchPointer();
    else
#endif
    for (int i = 0; i < g_renderer.FrameSteps(); ++i) pointerTick();

    int button = -1; bool quick = false;
    if (pressed & BTN_CROSS)    button = 0;
    if (pressed & BTN_SQUARE)   button = 1;
    if (pressed & BTN_TRIANGLE) { button = 0; quick = true; }
    if (button >= 0) {
        uiSound(UI_SFX_PRESS);
        int under = slotUnder(ptrX, ptrY, 0, 0, 0);
        if (preClick(button, quick)) {

        } else if (outsidePanel(ptrX, ptrY)) {
            ItemInstance d = menu.clickedOutside(button);
            if (!d.isNull()) g_level.player->drop(new ItemInstance(d));
            writeBack();
        } else if (under >= 0) {
            click(under, button, quick);
        } else {
            clickPanel(ptrX, ptrY, button, quick);
        }
    }

    if (extraInput(pressed)) return;

    if ((pressed & BTN_RTRIGGER) && whatsThisOn() && !sideBySide()) {
        const int under = slotUnder(ptrX, ptrY, 0, 0, 0);
        if (under >= 0 && !menu.slots[under].isNull()) {
            hintsWhatsThis(menu.slots[under].id, menu.slots[under].data);
            uiSound(UI_SFX_PRESS);
        }
    }

    if (pressed & (BTN_CIRCLE | BTN_SELECT)) close();
}

const char* LceContainerScreen::quickMoveLabel(int) { return "Quick Move"; }

int LceContainerScreen::hints(ButtonHint* h) {
    int n = 0;
    const char *a = 0, *x = 0, *y = 0;
    if (active && g_level.player) {
        const ItemInstance& car = menu.carried;
        int under = slotUnder(ptrX, ptrY, 0, 0, 0);
        if (under >= 0) {
            const ItemInstance& it = menu.slots[under];
            bool may = car.isNull() || menu.mayPlace(under, car);
            if (!car.isNull()) {

                int cap = menu.slotMax(under);
                if (car.getMaxStackSize() < cap) cap = car.getMaxStackSize();
                int room = it.isNull() ? menu.slotMax(under) : cap - it.count;
                bool placeOne = may && room > 0, placeAll = may && room > 1 && car.count > 1;
                if (!it.isNull()) {
                    if (it.matches(&car)) {
                        if (room == 1) a = "Place";
                        else if (room > 1) {
                            if (placeAll)      { a = "Place All"; x = "Place One"; }
                            else if (placeOne) a = car.count > 1 ? "Place One" : "Place";
                        }
                    } else if (may) {
                        a = "Swap";
                    }

                    if (menu.mayCombine(under, car)) x = ArmorItem::asArmor(it) ? "Dye" : "Repair";
                } else if (car.count == 1) {
                    if (may) a = "Place";
                } else if (placeAll) {
                    a = "Place All"; x = "Place One";
                } else if (placeOne) {
                    a = "Place One";
                }
            } else if (!it.isNull()) {
                if (it.count == 1) a = "Take";
                else { a = "Take All"; x = "Take Half"; }
            }
            if (!it.isNull()) y = quickMoveLabel(under);
        } else if (outsidePanel(ptrX, ptrY) && !car.isNull()) {
            if (car.count > 1) { a = "Drop All"; x = "Drop One"; }
            else a = "Drop";
        }
    }
    if (a) h[n++] = menuFaceHint(true, a);
    h[n++] = menuFaceHint(false, "Exit");
    if (x) h[n++] = (ButtonHint){ BTN_ICON_SQUARE,   BTN_SQUARE,   x };
    if (y) h[n++] = (ButtonHint){ BTN_ICON_TRIANGLE, BTN_TRIANGLE, y };
    n += extraHints(&h[n]);

    if (active && g_level.player && whatsThisOn() && !sideBySide()) {
        const int under = slotUnder(ptrX, ptrY, 0, 0, 0);
        if (under >= 0 && !menu.slots[under].isNull())
            h[n++] = (ButtonHint){ menuShoulderIcon(true), BTN_RTRIGGER, "What's This?" };
    }
    return n;
}

void LceContainerScreen::renderBackground(MenuState& s) {
    (void)s;
    g_renderer.StateSetDepthTestEnable(false);
}

void LceContainerScreen::drawLabel(MenuState& s, float x, float y, float w, float h,
                                   const char* text, bool right) {
#if defined(PLATFORM_3DS)
    (void)s; (void)x; (void)y; (void)w; (void)h; (void)text; (void)right;
    return;
#endif
    lceDrawLabel(s, px0 + x, py0 + y, w, h, text, right ? LCE_ALIGN_RIGHT : LCE_ALIGN_LEFT);
}

void LceContainerScreen::drawTitle(MenuState& s, const char* text) {
#if defined(PLATFORM_3DS)
    (void)s;
    title = text;
    return;
#endif
    lceDrawLabel(s, px0 + grids[invGrid].x, py0 + LCE_TITLE_Y, panelW, 8.0f, text, LCE_ALIGN_LEFT);
}

void LceContainerScreen::drawGridLabel(MenuState& s, int grid, const char* text) {
#if defined(PLATFORM_3DS)
    (void)s; (void)grid; (void)text;
    return;
#endif
    const LceGrid& g = grids[grid];
    lceDrawLabel(s, px0 + g.x, py0 + g.y - LCE_LABEL_GAP, panelW, 8.0f, text, LCE_ALIGN_LEFT);
}

void lceDrawLabel(MenuState& s, float x, float y, float w, float h, const char* text, int align) {
    if (!s.haveFont || !text) return;
    float tw = (float)fontTextWidth(&s.font, text), tx = x;
    if (align == LCE_ALIGN_RIGHT)  tx = x + w - tw;
    if (align == LCE_ALIGN_CENTRE) tx = x + (w - tw) / 2.0f;
    tx = floorf(tx);
    float ty = floorf(y + (h - 8.0f) / 2.0f);

    fontDrawText(&s.font, tx, ty, text, 0xFF323232u, 1.0f);
}

void LceContainerScreen::renderContent(MenuState& s) {
    if (!g_level.player || !s.haveGui) return;

    if (!valid()) return;
    fit();
#if defined(PLATFORM_ANDROID)

    const float TALL = 245.0f;
    guiPanelFocus(py0, panelW, panelH);
    if (!g_panelSize && inputTouchActive() && bigPanels())
        glesUiFocus(panelW, py0 + floorf(panelH / 2.0f), panelH == TALL ? 240.0f : panelH);
#endif

#if !defined(PLATFORM_3DS)
    {
        const float centre = floorf((480.0f - panelW) / 2.0f);
        const float left   = floorf(HINT_POPUP_X - 8.0f - panelW);
#if defined(PLATFORM_ANDROID)
        const bool room = guiPanelMakesRoom(panelW);
#else
        const bool room = left >= (UI_BIG ? 80.0f : 4.0f);
#endif
        const float target = (hintsPopupUp() && room) ? left : centre;
        const float d = target - px0;
        const float step = d > 24.0f ? 24.0f : d < -24.0f ? -24.0f : d;
        px0 += step;
        ptrX += step;
    }
#endif
    open();
    load();
    Font& font = s.font;
    const float U = UI_SCALE;

    drawPanel(s);
#if defined(PLATFORM_3DS)
    ctrItemsScreen();
#endif
    drawUnder(s);

    const int hover = slotUnder(ptrX, ptrY, 0, 0, 0);
#if defined(PLATFORM_ANDROID)
    if (slideUp > 0.0f) {
        const LceGrid& g = grids[0];
        inputTouchClip(px0 + g.x, py0 + g.y, g.cell * g.cols, g.cell * g.rows, slideUp);
        for (int j = 0; j < g.cols; ++j) {
            const float x = px0 + g.x + g.cell * j, y = py0 + g.y + g.cell * g.rows, icon = g.cell >= 34.0f ? 32.0f : 16.0f;
            drawNinePatch(s, LA_SLOT, LA_SLOT_CORNER, x / U, y / U, g.cell / U, g.cell / U, (g.big ? 2.0f : 1.0f) / U, 0xFFFFFFFFu, &s.guiAtlas);
            const ItemInstance it = rowBelow(j);
            if (!it.isNull()) drawGuiItem(font, it, floorf(x + (g.cell - icon) / 2.0f), floorf(y + (g.cell - icon) / 2.0f), icon);
        }
    }
#endif
    for (int k = 0; k < ngrids; ++k) {
        const LceGrid& g = grids[k];
        const float bevel = g.big ? 2.0f : 1.0f;
        const float icon = g.cell >= 34.0f ? 32.0f : 16.0f;
        for (int j = 0; j < g.cols * g.rows; ++j) {
            int i = g.first + j;
#if defined(PLATFORM_3DS)
            i += topOf(k) * g.cols;
            {
                float x, y; slotRect(i, &x, &y, 0);
                if (!g.frameless) ctrSlot(x, y, g.cell - 1.0f);
                const float in = floorf((g.cell - 1.0f - icon) / 2.0f);
                if (!menu.slots[i].isNull()) drawGuiItem(font, menu.slots[i], x + in, y + in, icon);
                else                         drawEmptySlot(s, i, x + in, y + in);
                continue;
            }
#endif
            float x, y; slotRect(i, &x, &y, 0);
            if (!g.frameless)
                drawNinePatch(s, LA_SLOT, LA_SLOT_CORNER, x / U, y / U, g.cell / U, g.cell / U,
                              bevel / U, 0xFFFFFFFFu, &s.guiAtlas);
            if (i == hover && slotHighlights(i))
                guiFill(x + bevel, y + bevel, g.cell - 2.0f * bevel, g.cell - 2.0f * bevel, 0xB4EBEBEBu);
            float ix = floorf(x + (g.cell - icon) / 2.0f), iy = floorf(y + (g.cell - icon) / 2.0f);
            if (!menu.slots[i].isNull()) drawGuiItem(font, menu.slots[i], ix, iy, icon);
            else                         drawEmptySlot(s, i, ix, iy);
        }
#if defined(PLATFORM_ANDROID)
        if (k == 0 && slideUp > 0.0f) inputTouchClipEnd();
#endif
    }

#if defined(PLATFORM_3DS)
    if (hover >= 0 && slotHighlights(hover)) {
        float x, y, cell; slotRect(hover, &x, &y, &cell);
        ctrCursor(x, y, cell - 1.0f);
    }
    if (!menu.carried.isNull())
        drawGuiItem(font, menu.carried, fminf(ptrX - 8.0f, px0 + 288.0f), fmaxf(ptrY - 24.0f, py0), 32.0f);
    {
        CtrTop up;
        ctrTopBack(s);
        const ItemInstance under = hover >= 0 && !menu.slots[hover].isNull() ? menu.slots[hover] : menu.carried;
        const ItemInstance block = topItem();
        if (topShowsItem()) ctrTopItem(s, block.isNull() ? under : block, title);
        drawTop(s);
        Item* item = under.isNull() ? 0 : under.getItem();
        const int rgb = under.isNull() ? 0xFFFFFF : under.hasCustomHoverName() ? 0xFFB82E : item ? item->getRarityColor(under) : Item::RARITY_COMMON;
        ctrTopName(s, !under.isNull() ? getHoverName(under) : hover >= 0 ? slotName(hover) : "", rgbToAbgr(rgb));
        if (!under.isNull()) drawItemTooltip(s, font, under, 0, 0);
    }
#else

    const float ctlX = ptrX - floorf(POINTER_SIZE / 2.0f), ctlY = ptrY - floorf(POINTER_SIZE / 2.0f);
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive()) {
        const float size = ngrids && grids[0].cell >= 34.0f ? 48.0f : 32.0f;
        if (!menu.carried.isNull()) drawGuiItem(font, menu.carried, floorf(ptrX - size / 2.0f), floorf(ptrY - size / 2.0f), size);
    } else
#endif
    if (!menu.carried.isNull())
        drawGuiItem(font, menu.carried, floorf(ctlX + 7.0f * LCE_K + 3.0f),
                    floorf(ctlY + 3.0f * LCE_K + 3.0f), 16.0f);

#if defined(PLATFORM_PC) || defined(REMOTE_POINTER)
    inputPcOwnCursor();
#endif
#if defined(PLATFORM_ANDROID)
    if (!inputTouchActive())
#endif
    {
        const struct { float x, y, w, h; } p = { LA_POINTER };
        textureBind(&s.guiAtlas);
        spriteDraw(&s.guiAtlas, floorf(ptrX - p.w / 2.0f), floorf(ptrY - p.h / 2.0f), p.w, p.h,
                   p.x, p.y, p.w, p.h, 0xFFFFFFFFu);
    }
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive() && !menu.carried.isNull()) {}
    else
#endif
    if (hover >= 0 && !menu.slots[hover].isNull() && s.haveFont)
        drawItemTooltip(s, font, menu.slots[hover], floorf(ctlX + 24.0f * LCE_K), floorf(ctlY - 12.0f * LCE_K));
#endif

    g_renderer.StateSetDepthTestEnable(true);
}
