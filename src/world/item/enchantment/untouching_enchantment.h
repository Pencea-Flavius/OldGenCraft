#pragma once

#include "world/item/enchantment/enchantment.h"
#include "client/gui/strings.h"

class UntouchingEnchantment : public Enchantment {
public:
    UntouchingEnchantment(int id, int frequency) : Enchantment(id, frequency, &EnchantmentCategory::digger) {
        setDescriptionId(IDS_ENCHANTMENT_UNTOUCHING);
    }
    virtual int getMinCost(int level) const { return 15; }
    virtual int getMaxCost(int level) const { return Enchantment::getMinCost(level) + 50; }
    virtual int getMaxLevel() const { return 1; }

    virtual bool isCompatibleWith(const Enchantment* other) const {
        return Enchantment::isCompatibleWith(other) && other->id != RESOURCE_BONUS;
    }
    virtual bool canEnchant(const ItemInstance& item) const;
};
