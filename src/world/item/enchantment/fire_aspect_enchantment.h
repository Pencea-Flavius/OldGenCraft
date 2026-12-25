#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class FireAspectEnchantment : public Enchantment {
public:
    FireAspectEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::weapon) {
        setDescriptionId(IDS_ENCHANTMENT_FIRE);
    }
    virtual int getMinCost(int level) const { return 10 + 20 * (level - 1); }
    virtual int getMaxCost(int level) const { return Enchantment::getMinCost(level) + 50; }
    virtual int getMaxLevel() const { return 2; }
};
