#ifndef MCPSP_WORLD_ITEM_SADDLE_ITEM_H
#define MCPSP_WORLD_ITEM_SADDLE_ITEM_H

#include "world/item/item.h"

class SaddleItem : public Item {
public:
    explicit SaddleItem(short id);
    virtual int  getIcon(short) const { return 8 + 6 * 16; }
    virtual bool interactEnemy(ItemInstance* item, Mob* mob);
    virtual void hurtEnemy(ItemInstance* item, Mob* target, Player* attacker);
};

#endif
