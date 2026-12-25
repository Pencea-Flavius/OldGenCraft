#pragma once

#include "world/item/enchantment/enchantment.h"

class Random;

class DigDurabilityEnchantment : public Enchantment {
public:
    DigDurabilityEnchantment(int id, int frequency);
    virtual int getMinCost(int level) const { return 5 + (level - 1) * 8; }
    virtual int getMaxCost(int level) const { return Enchantment::getMinCost(level) + 50; }
    virtual int getMaxLevel() const { return 3; }
    virtual bool canEnchant(const ItemInstance& item) const;

    static bool shouldIgnoreDurabilityDrop(const ItemInstance& item, int level, Random& random);
};
