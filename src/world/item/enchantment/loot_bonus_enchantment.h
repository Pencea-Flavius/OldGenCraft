#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class LootBonusEnchantment : public Enchantment {
public:
    LootBonusEnchantment(int id, int frequency, const EnchantmentCategory* cat)
        : Enchantment(id, frequency, cat) {
        setDescriptionId(IDS_ENCHANTMENT_LOOT_BONUS);
        if (cat == &EnchantmentCategory::digger) setDescriptionId(IDS_ENCHANTMENT_LOOT_BONUS_DIGGER);
    }
    virtual int getMinCost(int level) const { return 15 + (level - 1) * 9; }
    virtual int getMaxCost(int level) const { return Enchantment::getMinCost(level) + 50; }
    virtual int getMaxLevel() const { return 3; }
    virtual bool isCompatibleWith(const Enchantment* other) const {
        return Enchantment::isCompatibleWith(other) && other->id != UNTOUCHING;
    }
};
