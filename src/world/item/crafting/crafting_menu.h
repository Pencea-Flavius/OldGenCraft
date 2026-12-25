
#ifndef MCPSP_WORLD_ITEM_CRAFTING_CRAFTING_MENU_H
#define MCPSP_WORLD_ITEM_CRAFTING_CRAFTING_MENU_H

#include "world/item/crafting/recipe.h"
#include "world/item/crafting/craft_groups.h"
#include <vector>

class FillingContainer;
class Level;
class Player;

struct LceRecipeInfo {
    Recipe* recipe;
    int  size;
    int  group, base, order;
    int  n;
    short id[9], aux[9], need[9];
    ItemInstance grid[9];
    bool canMake;
    unsigned short missing;
};

enum { LCE_MAX_HSLOTS_3X3 = 12, LCE_MAX_HSLOTS_2X2 = 10, LCE_MAX_VSLOTS = 20 };

struct LceCraftSlot { int base; int n; short recipe[LCE_MAX_VSLOTS]; };
struct LceCraftTab  { int group; int nSlots; LceCraftSlot slot[LCE_MAX_HSLOTS_3X3]; int dropped; };

std::vector<LceRecipeInfo>& lceRecipes();

const LceCraftEntry* lceCraftEntry(const ItemInstance& result);

int  lceTabGroups(int size, int out[LCE_GROUP_COUNT]);

void lceBuildTab(int size, int group, LceCraftTab& out);

void lceRecheck(FillingContainer& inv);

bool lceCraft(int r, FillingContainer& inv, ItemInstance drop[2], int* nDrop,
              Level* level = 0, Player* crafter = 0);

#endif
