
#ifndef MCPSP_WORLD_ITEM_ENDER_EYE_ITEM_H
#define MCPSP_WORLD_ITEM_ENDER_EYE_ITEM_H

#include "world/item/item.h"

class EnderEyeItem : public Item {
public:
    EnderEyeItem(short id, int icon) : Item(id), icon(icon) {}
    virtual int  getIcon(short) const { return icon; }
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face,
                       float clickX, float clickY, float clickZ);
    virtual void use(ItemInstance* item, Player* player, World* world);
private:
    int icon;
};

#endif
