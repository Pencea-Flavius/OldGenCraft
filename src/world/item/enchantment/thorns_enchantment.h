#pragma once

#include "world/item/enchantment/enchantment.h"

class Entity;
class Random;

class ThornsEnchantment : public Enchantment {
public:
    ThornsEnchantment(int id, int freq);
    virtual int getMinCost(int level) const { return 10 + 20 * (level - 1); }
    virtual int getMaxCost(int level) const { return Enchantment::getMinCost(level) + 50; }
    virtual int getMaxLevel() const { return 3; }
    virtual bool canEnchant(const ItemInstance& item) const;
    static bool shouldHit(int level, Random& random);
    static int  getDamage(int level, Random& random);

    static void doThornsAfterAttack(Entity* source, Mob* target, Random& random);
};
