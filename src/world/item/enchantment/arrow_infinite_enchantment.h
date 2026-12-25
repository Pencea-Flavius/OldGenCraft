#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class ArrowInfiniteEnchantment : public Enchantment {
public:
    ArrowInfiniteEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::bow) {
        setDescriptionId(IDS_ENCHANTMENT_ARROW_INFINITE);
    }
    virtual int getMinCost(int level) const { return 20; }
    virtual int getMaxCost(int level) const { return 50; }
    virtual int getMaxLevel() const { return 1; }
};
