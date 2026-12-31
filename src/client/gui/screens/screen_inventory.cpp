
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include "client/achievements.h"
#include "platform/input.h"
#include "client/gui/screens/control_scheme.h"
#include <cmath>

#include "client/gui/screens/abstract_container_screen.h"
#if defined(PLATFORM_3DS)
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/player/player.h"
#include "client/gui/hud.h"
#include "client/renderer/entity/player_model.h"
#include "gpu/sprite.h"
#include "gpu/gui_atlas.h"
#include "platform/audio/sound.h"
#include "world/inventory/inventory.h"
#include "world/item/armor_item.h"
#include "world/item/crafting/recipe.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/effect/mob_effect.h"
#include "client/gui/strings.h"
#include "client/gui/screens/menu.h"
#include <stdio.h>
#include <string.h>
#include "client/gui/game_hints.h"

extern Level g_level;
extern float g_timerAlpha;

static const float K = LCE_K;
enum { G_ARMOR, G_INV, G_USE };
#if defined(PLATFORM_3DS)
static const LceGrid kGrids[] = {
    { INV_ARMOR_START, 4, 1, 93.0f, 52.0f, CTR_CELL, false },
    { INV_SLOT_START,  9, 3, CTR_BAR_X, 95.0f, CTR_CELL, false },
    { INV_USE_START,   9, 1, CTR_BAR_X, CTR_BAR_Y, CTR_CELL, false },
};
#else
static const LceGrid kGrids[] = {
    { INV_ARMOR_START, 1, 4, 63.0f,  15.0f, 22.0f, false },

    { INV_SLOT_START,  9, 3, 11.0f, 135.0f, 22.0f, false },
    { INV_USE_START,   9, 1, 11.0f, 212.0f, 22.0f, false },
};
LARGE_GRIDS(kGridsLarge,
    { INV_ARMOR_START, 1, 4, 34.0f, 8.0f, 18.0f, false },
    { INV_SLOT_START, 9, 3, 7.0f, 96.0f, 18.0f, false },
    { INV_USE_START, 9, 1, 7.0f, 154.0f, 18.0f, false });
#endif
UI_DIM(CHAR_X, UI_BIG ? 60.0f : 91.0f);
UI_DIM(CHAR_Y, UI_BIG ? 8.0f : 15.0f);
UI_DIM(CHAR_W, UI_BIG ? 56.0f : 66.0f);
UI_DIM(CHAR_H, UI_BIG ? 72.0f : 88.0f);

UI_DIM(DOLL_SS, UI_BIG ? 28.0f : 34.0f);
static const float DOLL_FEET = 3.5f * 2.0f * K;
static const float LOOK_DIST = 40.0f * K;

UI_DIM(DOLL_EYE, 28.0f / 16.0f * DOLL_SS);

struct LceInventoryScreen : LceContainerScreen {
    LceInventoryScreen()
        : LceContainerScreen(220.0f, 245.0f, kGrids, 3, G_INV, G_USE, G_USE) { LARGE(176.0f, 179.0f, kGridsLarge); }

    void initMenu(ContainerMenu& m) { inventoryMenuInit(m); }
    int tutorialState() const { return HINT_STATE_INVENTORY; }
    void setClosed() { g_invOpen = false; }

    int sectionInDirection(int g, Tap dir, int* tx, int* ty) {
        int ng = g;
        if (dir == TAP_DOWN) ng = g == G_ARMOR ? G_INV : g == G_INV ? G_USE : G_ARMOR;
        if (dir == TAP_UP)   ng = g == G_ARMOR ? G_USE : g == G_INV ? G_ARMOR : G_INV;
        updateSlotPosition(g, ng, dir, tx, ty, 0);
        return ng;
    }

    void loadOwn() {
        for (int i = INV_ARMOR_START; i < INV_ARMOR_END; ++i) {
            ItemInstance* it = g_level.player->getArmor(i);
            menu.slots[i] = it ? *it : ItemInstance();
            if (menu.slots[i].isNull()) menu.slots[i].setNull();
        }
    }
    void writeOwn(int i) {
        const ItemInstance& now = menu.slots[i];
        g_level.player->setArmor(i, now.isNull() ? nullptr : &now);
    }

    const char* quickMoveLabel(int i) {
        if (i < INV_SLOT_START) return "Quick Move";
        Item* item = menu.slots[i].getItem();
        int armor = (item && item->isArmor()) ? ((ArmorItem*)item)->getSlot() : -1;
        return (armor >= 0 && menu.slots[INV_ARMOR_START + armor].isNull()) ? "Equip" : "Quick Move";
    }

#if defined(PLATFORM_3DS)
    bool hasTabs() const { return true; }
    bool topShowsItem() const { return false; }
    bool whatsThisOn() const { return false; }
    void goTab(int t) { stowCarried(); removed(); ctrGoTab(t); }
    void clickPanel(float x, float y, int button, bool) {
        const int t = ctrTabAt(x, y);
        if (button == 0 && t >= 0) goTab(t);
    }
    void drawTop(MenuState& s) {
        playerModelRenderInventory(180, (int)CTR_Y0, 120, 152, 240, CTR_Y0 + 150, 56,
                                   (px0 + 160 - ptrX) / 2, -20, LOOK_DIST, g_timerAlpha);
        g_renderer.StateSetDepthTestEnable(false);
        ctrText(s, 240, CTR_Y0 + 153, "Inventory", 0xFFFFFFFFu, 390, LCE_ALIGN_CENTRE);
        drawEffects(s);
    }
    void drawUnder(MenuState& s) { ctrTabs(s, -1); }
#else
    void drawUnder(MenuState& s) {

        const float bx = px0 + CHAR_X, by = py0 + CHAR_Y, e = 2.0f;
        guiFill(bx, by, CHAR_W - 1.0f, CHAR_H - 1.0f, 0xFF0F0F0Fu);
        guiFill(bx, by + CHAR_H - e, CHAR_W, e, 0xFFEBEBEBu);
        guiFill(bx, by, e, CHAR_H, 0xFF373737u);
        guiFill(bx + CHAR_W - e, by, e, CHAR_H - 1.0f, 0xFFEBEBEBu);
        guiFill(bx, by, CHAR_W, e, 0xFF373737u);
        float xd = (bx + CHAR_W / 2.0f) - ptrX;
        float yd = (by + CHAR_H - DOLL_FEET - DOLL_EYE) - ptrY;
        playerModelRenderInventory((int)bx, (int)by, (int)CHAR_W, (int)CHAR_H,
                                   bx + CHAR_W / 2.0f, by + CHAR_H - DOLL_FEET, DOLL_SS,
                                   xd, yd, LOOK_DIST, g_timerAlpha);
        g_renderer.StateSetDepthTestEnable(false);
        drawGridLabel(s, G_INV, "Inventory");
        drawEffects(s);
    }
#endif

    void drawEffects(MenuState& s) {
        LocalPlayer* p = g_level.player;
        if (!p || p->activeEffects.empty() || !s.haveFont) return;
        const int MAX_EFFECTS = 10;
        const float gx = px0 + (455.0f - 190.0f) * K, gy = py0 + (105.0f - 96.0f) * K;
        float bw = 160.0f * K;
        if (gx + bw > 478.0f) bw = 478.0f - gx;
        const float bh = floorf(36.0f * K), areaH = 280.0f * K;
        const int n = (int)p->activeEffects.size() < MAX_EFFECTS ? (int)p->activeEffects.size() : MAX_EFFECTS;
        float step = 40.0f * K;
        const float fHeight = n * step - (step - bh);
        if (fHeight > areaH) step = floorf((areaH + 1) / n);
        const float U = UI_SCALE;
        float y = gy + 244.0f * K;
#if defined(PLATFORM_3DS)
        y = CTR_Y0 + 138.0f;
        if (n > 4) step = floorf(136.0f / n);
#endif
        int i = 0;
        for (std::map<int, MobEffectInstance>::iterator it = p->activeEffects.begin();
             it != p->activeEffects.end() && i < n; ++it, ++i, y -= step) {
            const MobEffectInstance& e = it->second;
            const float bx = floorf(gx), by = floorf(y);
            drawNinePatch(s, LA_TIP, LA_TIP_CORNER, bx / U, by / U, bw / U, bh / U,
                          LA_TIP_CORNER / U, 0xFFFFFFFFu, &s.guiAtlas);
            if (e.id >= 0 && e.id < 32 && kMobEffectIcon[e.id][0] >= 0) {
                textureBind(&s.guiAtlas);
                const float isz = floorf(18.0f * K);
                spriteDraw(&s.guiAtlas, bx + floorf(6.0f * K), by + floorf(8.0f * K), isz, isz,
                           (float)kMobEffectIcon[e.id][0], (float)kMobEffectIcon[e.id][1],
                           (float)FX_CELL, (float)FX_CELL, 0xFFFFFFFFu);
            }

            char name[64];
            const MobEffect* fx = MobEffect::get(e.id);
            const char* base = fx ? getString(fx->descriptionId) : 0;
            snprintf(name, sizeof name, "%s", base ? base : "");
            if (e.amplifier > 0) {
                const char* pot = getString(e.amplifier == 1 ? IDS_POTION_POTENCY_1 :
                                            e.amplifier == 2 ? IDS_POTION_POTENCY_2 :
                                            e.amplifier == 3 ? IDS_POTION_POTENCY_3 : IDS_POTION_POTENCY_0);
                if (pot && pot[0] && e.amplifier <= 3) {
                    strncat(name, " ", sizeof name - strlen(name) - 1);
                    strncat(name, pot, sizeof name - strlen(name) - 1);
                } else if (pot) {
                    strncat(name, pot, sizeof name - strlen(name) - 1);
                }
            }

            char dur[16];
            int seconds = e.duration / 20, minutes = seconds / 60;
            seconds %= 60;
            snprintf(dur, sizeof dur, seconds < 10 ? "%d:0%d" : "%d:%d", minutes, seconds);
            const float tx = bx + floorf(27.0f * K), tw = bw - 27.0f * K - 2.0f;
            fontDrawTextClipped(&s.font, tx + 1.0f, by + 4.0f, name, 0xFF606060u, 1.0f, tw);
            fontDrawTextClipped(&s.font, tx, by + 3.0f, name, 0xFFEBEBEBu, 1.0f, tw);
            fontDrawText(&s.font, tx + 1.0f, by + 16.0f, dur, 0xFF0F0F0Fu, 1.0f);
            fontDrawText(&s.font, tx, by + 15.0f, dur, 0xFFA0A0A0u, 1.0f);
        }
    }

    void drawEmptySlot(MenuState& s, int i, float x, float y) {
        static const float kGhost[4][4] = {
            { LA_ARMOR_HEAD }, { LA_ARMOR_BODY }, { LA_ARMOR_LEGS }, { LA_ARMOR_FEET } };
        if (i >= INV_ARMOR_END) return;
        textureBind(&s.guiAtlas);
#if defined(PLATFORM_3DS)
        const float size = 32.0f;
#else
        const float size = 16.0f;
#endif
        spriteDraw(&s.guiAtlas, x, y, size, size,
                   kGhost[i][0], kGhost[i][1], kGhost[i][2], kGhost[i][3], 0xFFFFFFFFu);
    }

    bool extraInput(unsigned int pressed) {
#if defined(PLATFORM_3DS)
        if (pressed & BTN_LTRIGGER) { goTab(ctrTabCount() - 1); return true; }
        if (pressed & BTN_RTRIGGER) { goTab(0); return true; }
#endif
        if (!(pressed & BTN_LTRIGGER) || controlSchemeHasCraftButton()) return false;
        if (!menu.carried.isNull()) {
            ItemInstance left = menu.carried;
            menu.carried.setNull();
            if (!g_level.player->inventory->add(left)) g_level.player->drop(new ItemInstance(left));
        }
        removed();
        g_invOpen = false;
        g_uiParentIsInventory = true;
        if (g_level.player->inventory->isCreative()) {
            g_creativeOpen = true;
            lceCreativeOpen();
        } else {
            craftOpen(Recipe::SIZE_2X2);
        }
        return true;
    }
    int extraHints(ButtonHint* h) {
#if defined(PLATFORM_3DS)
        h[0] = (ButtonHint){ menuShoulderIcon(false), BTN_LTRIGGER, "" };
        h[1] = (ButtonHint){ menuShoulderIcon(true),  BTN_RTRIGGER, "Group" };
        return 2;
#endif
        if (controlSchemeHasCraftButton()) return 0;
        h[0] = (ButtonHint){ menuShoulderIcon(false), BTN_LTRIGGER,
                             g_level.player->inventory->isCreative() ? "Creative" : "Crafting" };
        return 1;
    }
};

static LceInventoryScreen s_screen;
PLAYER_STATE(s_screen)
Screen& lceInventoryScreen() { return s_screen; }

void lceInventoryOpen()    { s_screen.reopen(); achievementAward(ACH_OPEN_INVENTORY); }
void lceInventoryRemoved() { s_screen.removed(); }
int  lceInventoryHints(ButtonHint* h) { return s_screen.hints(h); }
