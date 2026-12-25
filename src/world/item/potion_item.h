
#ifndef MCPSP_WORLD_ITEM_POTION_ITEM_H
#define MCPSP_WORLD_ITEM_POTION_ITEM_H

#include "world/item/item.h"

class MobEffectInstance;

class PotionItem : public Item {
public:
    static const int DRINK_DURATION = (int)(20 * 1.6);
    explicit PotionItem(short id) : Item(id) { maxStackSize = 1; maxDamage = 0; }

    virtual void use(ItemInstance* item, Player* player, World* world);
    virtual int  getMaxUseDuration() const { return DRINK_DURATION; }
    virtual void useTimeDepleted(ItemInstance* item, Player* player);
    virtual int  getUseAnimation() const { return 2; }
    virtual bool isFoil(const ItemInstance* item) const;
    virtual unsigned short getUseDescriptionId(const ItemInstance* item) const;

    static bool isThrowable(int auxValue);

    static int  getMobEffects(int auxValue, MobEffectInstance* out);
    static bool hasInstantenousEffects(int auxValue);

    static const char* hoverName(int auxValue);

    static int  hoverText(int auxValue, char* out, int outSize);

    static int  getColor(int auxValue);
};

class BottleItem : public Item {
public:
    explicit BottleItem(short id) : Item(id) {}

    virtual bool isLiquidClipItem(short) const { return true; }
    virtual bool useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int face,
                       float clickX, float clickY, float clickZ);
};

#endif
