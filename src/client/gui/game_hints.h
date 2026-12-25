
#ifndef MCPSP_CLIENT_GUI_GAME_HINTS_H
#define MCPSP_CLIENT_GUI_GAME_HINTS_H

extern int g_hints;

void hintsInit(bool fullTutorial);

struct HintsPlayer {
    float x, y, z, yRot, xRot;
    float xxa, yya;
    bool underWater, creative;
    int food;
    int heldItem;
    int slot = -1;
    int riding;
};

void hintsTick(const HintsPlayer& p);
void hintsOnLookAt(int tileId, int data);
void hintsOnLookAtEntity(int entityTypeId);

void hintsStartDestroyBlock(int itemId, int tileId, float speed);
void hintsDestroyBlock(int tileId);
void hintsItemDamaged();
void hintsAttack(int itemId, bool isMob);
void hintsCreateItemSelected(bool canMake);
void hintsWhatsThis(int itemId, int aux);
void hintsOnTake(int itemId, int aux, int countAnyAux, int countThisAux);
void hintsOnCrafted(int itemId, int aux);
void hintsUseItem(int itemId);
void hintsUseItemOn(int tileId);
void hintsCompleteUsingItem(int itemId);
void hintsOnEffectChanged(int effectId, bool removed);

unsigned int hintsGameplayInput(unsigned int pressed, unsigned int held);

bool hintsCanMoveTo(float ox, float oy, float oz, float x, float y, float z);

bool hintsFreezeTime();

enum {
    HINT_STATE_GAMEPLAY, HINT_STATE_CRAFTING , HINT_STATE_MENU ,
    HINT_STATE_CRAFTING_3X3, HINT_STATE_INVENTORY, HINT_STATE_CREATIVE_INV, HINT_STATE_FURNACE,
    HINT_STATE_BREWING, HINT_STATE_ENCHANTING, HINT_STATE_ANVIL, HINT_STATE_TRADING,

    HINT_STATE_RIDING_MINECART, HINT_STATE_RIDING_BOAT, HINT_STATE_FISHING, HINT_STATE_BED,
    HINT_STATE_FOOD_BAR,

    HINT_STATE_REDSTONE, HINT_STATE_PORTAL, HINT_STATE_BREWING_AREA, HINT_STATE_ENCHANTING_AREA,
    HINT_STATE_ANVIL_AREA, HINT_STATE_TRADING_AREA, HINT_STATE_ENDERCHESTS, HINT_STATE_FARMING,
    HINT_STATE_BREEDING, HINT_STATE_GOLEM,
    HINT_STATE_COUNT
};
void hintsChangeState(int state);

unsigned int hintsMenuInput(unsigned int pressed);

bool hintsPopupUp();
#if defined(PLATFORM_3DS)
#define HINT_POPUP_X 246.0f
#else
#define HINT_POPUP_X 255.0f
#endif
#define HINT_POPUP_W 188.0f

#include "gpu/button_icons.h"
struct MenuState;
void hintsDraw(MenuState& s);

int hintsButtons(const char* src, char* text, char* measure, int cap, ButtonIcon* icons, int max);

void hintsCompletionGet(char* out, int outSize);
void hintsCompletionSet(const char* hex);

#endif
