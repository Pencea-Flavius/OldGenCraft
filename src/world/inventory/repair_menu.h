
#ifndef MCPSP_WORLD_INVENTORY_REPAIR_MENU_H
#define MCPSP_WORLD_INVENTORY_REPAIR_MENU_H

#include "world/item/item_instance.h"

struct World;
class Player;

struct RepairMenu {
    int x, y, z;
    int cost;
    int repairItemCountCost;
    unsigned short itemName[ItemInstance::MAX_NAME + 1];
    ItemInstance result;

    RepairMenu() : x(0), y(0), z(0), cost(0), repairItemCountCost(0) { itemName[0] = 0; }

    void createResult(const ItemInstance& input, const ItemInstance& addition, bool creative,
                      const unsigned short* inputHoverName);

    void setItemName(const unsigned short* name);

    bool mayPickup(int experienceLevel, bool creative) const {
        return (creative || experienceLevel >= cost) && (cost > 0 && !result.isNull());
    }

    void onTake(World* w, Player* player, bool creative, ItemInstance& input, ItemInstance& addition);
};

#endif
