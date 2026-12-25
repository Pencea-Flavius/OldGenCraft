
#ifndef MCPSP_WORLD_INVENTORY_ENCHANTMENT_MENU_H
#define MCPSP_WORLD_INVENTORY_ENCHANTMENT_MENU_H

#include "world/item/item_instance.h"
#include "world/level/levelgen/Random.h"

struct World;
class Player;

struct EnchantmentMenu {
    int x, y, z;
    int costs[3];
    Random random;

    EnchantmentMenu() : x(0), y(0), z(0) { costs[0] = costs[1] = costs[2] = 0; }

    static int countBookcases(World* w, int x, int y, int z);

    void slotsChanged(World* w, const ItemInstance& item);

    bool clickMenuButton(Player* player, bool creative, ItemInstance& item, int i);
};

#endif
