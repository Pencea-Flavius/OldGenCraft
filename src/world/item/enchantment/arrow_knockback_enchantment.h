#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class ArrowKnockbackEnchantment : public Enchantment {
public:
    ArrowKnockbackEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::bow) {
        setDescriptionId(IDS_ENCHANTMENT_ARROW_KNOCKBACK);
    }
    virtual int getMinCost(int level) const { return 12 + (level - 1) * 20; }
    virtual int getMaxCost(int level) const { return getMinCost(level) + 25; }
    virtual int getMaxLevel() const { return 2; }
};
