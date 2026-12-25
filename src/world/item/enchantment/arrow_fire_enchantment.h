#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class ArrowFireEnchantment : public Enchantment {
public:
    ArrowFireEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::bow) {
        setDescriptionId(IDS_ENCHANTMENT_ARROW_FIRE);
    }
    virtual int getMinCost(int level) const { return 20; }
    virtual int getMaxCost(int level) const { return 50; }
    virtual int getMaxLevel() const { return 1; }
};
