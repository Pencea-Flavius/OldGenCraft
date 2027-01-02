
#include "net/net_game.h"
#include "world/level/local_players.h"
#include "client/achievements.h"
#include "render/render_manager.h"
#include "platform/input.h"
#include <cmath>
#include <string>
#include <vector>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#include "render/c3d/ctr_screens.h"
#endif
#include "client/player/player.h"
#include "client/gui/hud.h"
#include "client/gui/strings.h"
#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#include "platform/audio/sound.h"
#include "world/entity/npc/villager.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/trading/merchant_recipe.h"
#include "world/level/level.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "client/gui/game_hints.h"

extern Level g_level;

bool g_tradingOpen = false;
PLAYER_STATE(g_tradingOpen)

struct Cell { float x, y, w, h; };

static const int   DISPLAY_TRADES_COUNT = 7;
UI_DIM(SCENE_W, UI_BIG ? 300.0f : 364.0f);
UI_DIM(SCENE_H, UI_BIG ? 155.0f : 243.0f);
UI_DIM(HK, UI_BIG ? 0.5f : 1.0f);
UI_DIM(BAR_X, UI_BIG ? 73.0f : 48.0f);
UI_DIM(BAR_Y, UI_BIG ? 21.0f : 50.0f);
UI_DIM(ROW_BOX, UI_BIG ? 22.0f : 38.0f);
UI_DIM(ROW_ICON, UI_BIG ? 16.0f : 32.0f);
UI_DIM(INV_CELL, UI_BIG ? 18.0f : 22.0f);

static int s_villagerId = 0;
PLAYER_STATE(s_villagerId)
static int s_selectedSlot = 0, s_offersStartIndex = 0;
PLAYER_STATE(s_selectedSlot) PLAYER_STATE(s_offersStartIndex)

static std::vector<std::pair<MerchantRecipe*, int> > s_activeOffers;
PLAYER_STATE(s_activeOffers)

static float P(float v) { return UI_BIG ? v : floorf(v * LCE_K + 0.5f); }
static float panelW() { return 2.0f * P(BAR_X) + DISPLAY_TRADES_COUNT * ROW_BOX; }
[[maybe_unused]] static float PX(float v) { return floorf(v * panelW() / SCENE_W + 0.5f); }
UI_DIM(ROW_DY, UI_BIG ? 0.0f : ROW_BOX - 32.0f);
static float panelH() { return P(SCENE_H) + ROW_DY; }
[[maybe_unused]] static float panelX() { return floorf((480.0f - panelW()) / 2.0f); }
[[maybe_unused]] static float panelY() { return fminf(floorf((272.0f - panelH()) / 2.0f), UI_PANEL_BOTTOM - panelH()); }

static Villager* merchant() {
    Entity* e = s_villagerId ? g_level.getEntity(s_villagerId) : 0;
    return e ? (Villager*)e : 0;
}

static int countMatches(const ItemInstance& it) {
    if (it.isNull() || !g_level.player) return 0;
    Inventory* inv = g_level.player->inventory;
    int count = 0;
    for (int i = inv->firstGridSlot(); i < inv->getContainerSize(); ++i) {
        ItemInstance* s = inv->getItem(i);
        if (s && !s->isNull() && s->matches(&it)) count += s->count;
    }
    return count;
}

static bool canMake(const MerchantRecipe* recipe) {
    if (!recipe || recipe->isDeprecated()) return false;
    const ItemInstance& a = recipe->getBuyAItem();
    const ItemInstance& b = recipe->getBuyBItem();
    int am = countMatches(a), bm = countMatches(b);
    bool ok = am > 0 ? am >= a.count : a.isNull();
    return bm > 0 ? ok && bm >= b.count : ok && b.isNull();
}

static void refresh() {
    s_activeOffers.clear();
    Villager* v = merchant();
    if (!v) return;
    MerchantRecipeList* offers = v->getOffers(g_level.player);
    if (!offers) return;
    for (size_t i = 0; i < offers->size(); ++i)
        if (!offers->at(i)->isDeprecated()) s_activeOffers.push_back(std::make_pair(offers->at(i), (int)i));
    if (s_offersStartIndex + DISPLAY_TRADES_COUNT > (int)s_activeOffers.size()) {
        s_offersStartIndex = (int)s_activeOffers.size() - DISPLAY_TRADES_COUNT;
        if (s_offersStartIndex < 0) s_offersStartIndex = 0;
    }
}

#if defined(PLATFORM_3DS)
static CtrList s_list;
static ItemInstance offerAt(int i, bool* can) {
    *can = canMake(s_activeOffers[i].first);
    return s_activeOffers[i].first->getSellItem();
}
#endif
static MerchantRecipe* selectedRecipe() {
#if defined(PLATFORM_3DS)
    s_list.show((int)s_activeOffers.size());
    return s_activeOffers.empty() ? 0 : s_activeOffers[s_list.pick].first;
#endif
    int i = s_selectedSlot + s_offersStartIndex;
    return i < (int)s_activeOffers.size() ? s_activeOffers[i].first : 0;
}

void lceTradingRemoved() {
    if (Villager* v = merchant()) {
        v->setTradingPlayer(0);
        if (g_netClient) netTraded(v, -1);
    }
    g_tradingOpen = false;
    s_villagerId = 0;
    s_activeOffers.clear();
}

static void close() {
    lceTradingRemoved();
    uiSound(UI_SFX_BACK);
}

static void trade() {
    LocalPlayer* p = g_level.player;
    Villager* v = merchant();
    MerchantRecipe* r = selectedRecipe();
    if (!p || !v || !r || r->isDeprecated()) return;

    const ItemInstance a = r->getBuyAItem(), b = r->getBuyBItem();
    if (!(!a.isNull() && countMatches(a) >= a.count) || !(b.isNull() || countMatches(b) >= b.count)) return;
    if (g_netClient) {
        MerchantRecipeList* all = v->getOffers(p);
        for (int i = 0; i < (int)all->size(); i++) if (all->at(i) == r) netTraded(v, i);
    }
    v->notifyTrade(r);

    Inventory* inv = p->inventory;
    inv->removeResource(a, true);
    if (!b.isNull()) inv->removeResource(b, true);

    ItemInstance result = r->getSellItem();
    if (result.id == ITEM_EMERALD) achievementsOnEmeralds(result.count);
    if (!inv->add(result) && !result.isNull()) p->drop(new ItemInstance(result));
}

struct LceTradingScreen : Screen {
    int tutorialState() const { return HINT_STATE_TRADING; }
    void renderBackground(MenuState&) { g_renderer.StateSetDepthTestEnable(false); }
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

void LceTradingScreen::handleInput(MenuState&, unsigned int pressed, unsigned int) {

    Villager* v = merchant();
    if (!g_level.player || !v || !v->isAlive() || v->getTradingPlayer() != (Player*)g_level.player) {
        close();
        return;
    }
    refresh();

    if (pressed & (BTN_CIRCLE | BTN_SELECT)) { close(); return; }
#if defined(PLATFORM_ANDROID)

    static int shownFor = 0, shown = 0;
    PLAYER_STATE(shownFor) PLAYER_STATE(shown)
    const int offer = s_selectedSlot + s_offersStartIndex;
    if (shownFor != s_villagerId) { shownFor = s_villagerId; shown = 0; }
    if (inputTouchActive() && (pressed & BTN_CROSS) && offer != shown) { shown = offer; pressed &= ~BTN_CROSS; }
    if ((pressed & BTN_LTRIGGER) && s_offersStartIndex > 0) --s_offersStartIndex;
    if ((pressed & BTN_RTRIGGER) && s_offersStartIndex + DISPLAY_TRADES_COUNT < (int)s_activeOffers.size()) ++s_offersStartIndex;
#endif
#if defined(PLATFORM_3DS)
    static bool tapped = false;
    float mx, my;
    const int n = (int)s_activeOffers.size();
    if (inputPcPointer(&mx, &my)) tapped = true;
    s_list.drag(n);
    if (pressed & BTN_SQUARE) tapped = false;
    if (tapped && (pressed & BTN_CROSS)) {
        tapped = false;
        if (s_list.tap(mx, my, n) != CtrList::MAKE) pressed &= ~BTN_CROSS;
    }
    s_list.keys(pressed, n);
    if (pressed & BTN_CROSS) trade();
    return;
#endif
    if (pressed & BTN_CROSS) trade();
    if (pressed & BTN_LEFT) {
        if (s_selectedSlot == 0) { if (s_offersStartIndex > 0) --s_offersStartIndex; }
        else --s_selectedSlot;
    }
    if (pressed & BTN_RIGHT) {
        if (s_selectedSlot == DISPLAY_TRADES_COUNT - 1) {
            if (s_offersStartIndex + DISPLAY_TRADES_COUNT < (int)s_activeOffers.size()) ++s_offersStartIndex;
        } else ++s_selectedSlot;
    }
}

#if !defined(PLATFORM_3DS)
static void nine(MenuState& s, const Cell& c, float corner, float x, float y, float w, float h, float destCorner) {
    const float U = UI_SCALE;
    drawNinePatch(s, c.x, c.y, c.w, c.h, corner, x / U, y / U, w / U, h / U, destCorner / U, 0xFFFFFFFFu, &s.guiAtlas);
}

static void exclaim(MenuState& s, float x, float y, float box) {
    static const Cell k2 = { LA_C_EXCLAIM_2X2 };
    const float o = P(box / 38.0f);
    textureBind(&s.guiAtlas);
    spriteDraw(&s.guiAtlas, floorf(x + o), floorf(y + o), k2.w * HK, k2.h * HK, k2.x, k2.y, k2.w, k2.h, 0xFFFFFFFFu);
}

static void item(MenuState& s, const ItemInstance& it, float x, float y, float box, float icon) {
    if (it.isNull()) return;
    drawGuiItem(s.font, it, floorf(x + (box - icon) / 2.0f), floorf(y + (box - icon) / 2.0f), icon, 0xFFFFFFFFu, true);
}

static void wrapped(MenuState& s, const char* text, float x, float y, float w, float h, int align = LCE_ALIGN_CENTRE) {
    if (!s.haveFont || !text) return;
    std::string lines[4]; int n = 0;
    std::string cur;
    const char* p = text;
    while (*p && n < 4) {
        while (*p == ' ') ++p;
        const char* e = p; while (*e && *e != ' ') ++e;
        std::string word(p, e - p);
        std::string trial = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && (float)fontTextWidth(&s.font, trial.c_str()) > w) { lines[n++] = cur; cur = word; }
        else cur = trial;
        p = e;
    }
    if (!cur.empty() && n < 4) lines[n++] = cur;
    const float lh = (float)s.font.lineHeight + 1.0f;
    float ly = floorf(y + (h - n * lh) / 2.0f);
    for (int i = 0; i < n; ++i, ly += lh) lceDrawLabel(s, x, ly, w, lh, lines[i].c_str(), align);
}

static std::string offersTitle(const Villager* v, const ItemInstance& sell) {
    std::string t = getString(IDS_VILLAGER_OFFERS_ITEM);
    const std::string key = "{*VILLAGER_TYPE*}";
    size_t k = t.find(key);
    if (k != std::string::npos) t.replace(k, key.size(), getString(v->getDisplayName()));
    size_t pct = t.find("%s");
    if (pct != std::string::npos) t.replace(pct, 2, getBlockName(sell.id, (unsigned char)sell.data));
    return t;
}

#endif
#if defined(PLATFORM_3DS)
void LceTradingScreen::renderContent(MenuState& s) {
    refresh();
    Villager* v = merchant();
    if (!g_level.player || !v || !s.haveGui) return;
    ctrPanel(CTR_X0, CTR_Y0, 240);
    ctrItemsScreen();
    ctrHotbar(s, CTR_X0, CTR_Y0, -1);
    MerchantRecipe* sel = selectedRecipe();
    s_list.draw(s, getString(v->getDisplayName()), (int)s_activeOffers.size(), offerAt);
    CtrTop up;
    ctrTopBack(s);
    if (sel) {
        CtrRecipe c;
        c.in[0] = sel->getBuyAItem(); c.in[1] = sel->getBuyBItem();
        c.out = sel->getSellItem();
        c.missing = 0;
        for (int i = 0; i < 2; i++) if (!c.in[i].isNull() && countMatches(c.in[i]) < c.in[i].count) c.missing |= 1 << i;
        c.can = canMake(sel); c.cols = c.in[1].isNull() ? 1 : 2; c.rows = 1;
        ctrTopRecipe(s, &c, getBlockName(c.out.id, (unsigned char)c.out.data));
    } else ctrTopRecipe(s, 0, 0);
    g_renderer.StateSetDepthTestEnable(true);
}
#else
void LceTradingScreen::renderContent(MenuState& s) {
    refresh();
    Villager* v = merchant();
    if (!g_level.player || !v || !s.haveGui) return;
    static const Cell kSlot = { LA_SLOT }, kRed = { LA_C_SLOT_RED }, kInset = { LA_C_INSET }, kHi = { LA_C_HIGHLIGHT };
    const float X = panelX(), Y = panelY(), W = panelW(), H = panelH();
    const float U = UI_SCALE;
#if defined(PLATFORM_ANDROID)
    guiPanelFocus(Y, W, H);
#endif
    drawNinePatch(s, LA_PANEL, LA_PANEL_CORNER, X / U, Y / U, W / U, H / U, LA_PANEL_DRAW / U, 0xFFFFFFFFu, &s.guiAtlas);

    MerchantRecipe* sel = selectedRecipe();
    std::string title = sel ? offersTitle(v, sel->getSellItem()) : std::string(getString(v->getDisplayName()));
    lceDrawLabel(s, X, Y + LCE_TITLE_Y, W, 8.0f, title.c_str(), LCE_ALIGN_CENTRE);

    const float rowX = X + P(BAR_X), rowY = Y + P(BAR_Y);
    for (int i = 0; i < DISPLAY_TRADES_COUNT; ++i) {
        const float bx = rowX + ROW_BOX * i;
        int offerIndex = i + s_offersStartIndex;
        bool red = offerIndex < (int)s_activeOffers.size() && !canMake(s_activeOffers[offerIndex].first);
        nine(s, red ? kRed : kSlot, LA_SLOT_CORNER, bx, rowY, ROW_BOX, ROW_BOX, 2 * HK);
        if (offerIndex < (int)s_activeOffers.size())
            item(s, s_activeOffers[offerIndex].first->getSellItem(), bx, rowY, ROW_BOX, ROW_ICON);
        if (red) exclaim(s, bx, rowY, ROW_BOX);
#if defined(MENU_POINTER)
        inputPcWidget(bx, rowY, ROW_BOX, ROW_BOX, i == s_selectedSlot, PC_WIDGET_BUTTON);
#endif
    }

    nine(s, kHi, 4, rowX + ROW_BOX * s_selectedSlot - 2.0f, rowY - 2.0f, ROW_BOX + 4.0f, ROW_BOX + 4.0f, 4);

    {
        static const Cell kUp = { LA_C_CSCROLL_UP }, kDown = { LA_C_CSCROLL_DOWN };
        textureBind(&s.guiAtlas);
        const float aw = kUp.h * HK, ah = kUp.w * HK;
        const float ay = floorf(rowY + (ROW_BOX - ah) / 2.0f);

        if (s_offersStartIndex > 0)
            spriteDrawRot(&s.guiAtlas, floorf(rowX - 2.0f - aw), ay + ah, 0.0f, -1.0f,
                          0, 0, kUp.w * HK, kUp.h * HK, kUp.x, kUp.y, kUp.w, kUp.h, 0xFFFFFFFFu);
        if (s_offersStartIndex + DISPLAY_TRADES_COUNT < (int)s_activeOffers.size())
            spriteDrawRot(&s.guiAtlas, floorf(rowX + ROW_BOX * DISPLAY_TRADES_COUNT + 2.0f), ay + ah, 0.0f, -1.0f,
                          0, 0, kDown.w * HK, kDown.h * HK, kDown.x, kDown.y, kDown.w, kDown.h, 0xFFFFFFFFu);
#if defined(PLATFORM_ANDROID)
        if (s_offersStartIndex > 0) inputTouchHint(rowX - 14.0f - aw, rowY, aw + 14.0f, ROW_BOX, BTN_LTRIGGER);
        if (s_offersStartIndex + DISPLAY_TRADES_COUNT < (int)s_activeOffers.size())
            inputTouchHint(rowX + ROW_BOX * DISPLAY_TRADES_COUNT, rowY, aw + 14.0f, ROW_BOX, BTN_RTRIGGER);
#endif
    }

    const float boxY = Y + P(UI_BIG ? 50 : 113) + ROW_DY, boxH = P(UI_BIG ? 98 : 121);
    nine(s, kInset, 2, X + PX(UI_BIG ? 7 : 10), boxY, PX(UI_BIG ? 117 : 126.8f), boxH, 2 * HK);
    nine(s, kInset, 2, X + PX(UI_BIG ? 127 : 139.6f), boxY, PX(UI_BIG ? 166 : 215.7f), boxH, 2 * HK);

    wrapped(s, getString(IDS_REQUIRED_ITEMS_FOR_TRADE), X + PX(UI_BIG ? 7 : 10) + 4.0f, Y + P(UI_BIG ? 53 : 116) + ROW_DY,
            PX(UI_BIG ? 117 : 126.8f) - 8.0f, UI_BIG ? 20.0f : P(151) - P(UI_BIG ? 53 : 116) - 2.0f);
    const float reqBox = P(UI_BIG ? 22 : 38), reqIcon = P(UI_BIG ? 16 : 38 - 6);
    for (int r = 0; r < 2; ++r) {
        const float rx = X + PX(UI_BIG ? 11 : 15), ry = Y + P(UI_BIG ? 77 + 28 * r : r == 0 ? 151 : 192) + ROW_DY;
        const ItemInstance want = !sel ? ItemInstance() : (r == 0 ? sel->getBuyAItem() : sel->getBuyBItem());

        int matches = countMatches(want);
        bool red = sel && !want.isNull() && matches < want.count;
        nine(s, red ? kRed : kSlot, LA_SLOT_CORNER, rx, ry, reqBox, reqBox, 2 * HK);
        if (want.isNull()) continue;
        item(s, want, rx, ry, reqBox, reqIcon);
        if (red) exclaim(s, rx, ry, reqBox);

        const float nx = X + PX(UI_BIG ? 37 : 57);
        wrapped(s, getBlockName(want.id, (unsigned char)want.data), nx, ry,
                X + PX(UI_BIG ? 7 : 10) + PX(UI_BIG ? 117 : 126.8f) - 2.0f - nx, reqBox, LCE_ALIGN_LEFT);
    }

    const float c = P(INV_CELL);
    const float gx = X + PX(UI_BIG ? 127 : 139.6f) + floorf((PX(UI_BIG ? 166 : 215.7f) - 9.0f * c) / 2.0f);
    const float gy = Y + P(UI_BIG ? 66 : 131) + ROW_DY;

    lceDrawLabel(s, X + PX(UI_BIG ? 127 : 141), floorf((Y + P(UI_BIG ? 50 : 113) + ROW_DY + gy) / 2.0f) - 4.0f, PX(UI_BIG ? 166 : 212), 8.0f,
                 getString(IDS_INVENTORY), LCE_ALIGN_CENTRE);
    Inventory* inv = g_level.player->inventory;
    for (int i = 0; i < 36; ++i) {
        int storage = i < 27 ? 9 + i : i - 27;
        float cx = gx + c * ((i < 27 ? i : i - 27) % 9);
        float cy = i < 27 ? gy + c * (i / 9) : Y + P(UI_BIG ? 124 : 131 + 76) + ROW_DY;
        nine(s, kSlot, LA_SLOT_CORNER, cx, cy, c, c, 1);
        ItemInstance* it = inv->getItem(inv->firstGridSlot() + storage);
        if (it && !it->isNull()) item(s, *it, cx, cy, c, 16.0f);
    }

    g_renderer.StateSetDepthTestEnable(true);
}
#endif

int lceTradingHints(ButtonHint* h) {
    refresh();
    int n = 0;
    if (MerchantRecipe* r = selectedRecipe()) {
        const ItemInstance& a = r->getBuyAItem();
        const ItemInstance& b = r->getBuyBItem();
        int am = countMatches(a), bm = countMatches(b);
        bool ok = am > 0 && am > a.count;
        ok = bm > 0 ? ok && bm > b.count : ok && b.isNull();
        if (ok) h[n++] = menuFaceHint(true, getString(IDS_TOOLTIPS_TRADE));
    }
    h[n++] = menuFaceHint(false, "Exit");
    return n;
}

static LceTradingScreen s_screen;
PLAYER_STATE(s_screen)
Screen& lceTradingScreen() { return s_screen; }

void guiOpenTrading(Villager* v) {
    if (!v) return;
    s_villagerId = v->entityId;
    s_selectedSlot = 0;
    s_offersStartIndex = 0;
#if defined(PLATFORM_3DS)
    s_list = CtrList();
#endif
    s_activeOffers.clear();
    g_tradingOpen = true;
    uiSound(UI_SFX_PRESS);
}

bool guiContainerMenuOpen() {
    extern bool g_craftOpen, g_furnaceOpen, g_chestOpen;
    return g_craftOpen || g_furnaceOpen || LceContainerScreen::s_open || g_chestOpen || g_tradingOpen;
}

const char* playerShownName(int slot);
const char* guiPlayerName(const void* who) {
#if MAX_LOCAL_PLAYERS > 1
    for (int i = 1; i < g_level.playerCount; i++) if (who == g_level.players[i]) return playerShownName(i);
#endif
    return playerShownName(0);
}
