#ifndef MCPSP_WORLD_ITEM_BOAT_ITEM_H
#define MCPSP_WORLD_ITEM_BOAT_ITEM_H

#include "world/item/item.h"

class BoatItem : public Item {
public:
    explicit BoatItem(short id) : Item(id) { maxStackSize = 1; }
    virtual void use(ItemInstance* item, Player* player, World* world);
};

#endif
