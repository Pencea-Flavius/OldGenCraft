
#ifndef MCPSP_WORLD_ITEM_FISHING_ROD_ITEM_H
#define MCPSP_WORLD_ITEM_FISHING_ROD_ITEM_H

#include "world/item/item.h"

class FishingRodItem : public Item {
public:
    explicit FishingRodItem(short id) : Item(id) {
        maxDamage = 64;
        maxStackSize = 1;
    }
    virtual bool isHandEquipped() const { return true; }
    virtual bool isMirroredArt() const { return true; }
    virtual void use(ItemInstance* item, Player* player, World* world);
};

class CarrotOnAStickItem : public Item {
public:
    explicit CarrotOnAStickItem(short id) : Item(id) {
        maxStackSize = 1;
        maxDamage = 25;
    }
    virtual bool isHandEquipped() const { return true; }
    virtual bool isMirroredArt() const { return true; }
    virtual void use(ItemInstance* item, Player* player, World* world);

    static void hurtAndReplace(Player* player, int amount);
};

#endif
