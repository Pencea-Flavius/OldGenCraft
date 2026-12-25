#ifndef MCPSP_WORLD_ITEM_MINECART_ITEM_H
#define MCPSP_WORLD_ITEM_MINECART_ITEM_H

#include "world/item/item.h"

class MinecartItem : public Item {
public:
    MinecartItem(short id, int type) : Item(id), type(type) { maxStackSize = 1; }
    int type;
    virtual bool useOn(ItemInstance* item, Player* player, World* world,
                       int x, int y, int z, int face,
                       float clickX, float clickY, float clickZ);
};

#endif
