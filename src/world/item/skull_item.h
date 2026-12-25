
#ifndef MCPSP_WORLD_ITEM_SKULL_ITEM_H
#define MCPSP_WORLD_ITEM_SKULL_ITEM_H

#include "world/item/item.h"

class SkullItem : public Item {
public:
    explicit SkullItem(short id);
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face, float, float, float);
    virtual bool placesTile() const { return true; }
};

#endif
