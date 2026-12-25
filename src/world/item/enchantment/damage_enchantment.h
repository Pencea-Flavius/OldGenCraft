#pragma once

#include "world/item/enchantment/enchantment.h"

class DamageEnchantment : public Enchantment {
public:
    enum { ALL = 0, UNDEAD = 1, ARTHROPODS = 2 };
    const int type;
    DamageEnchantment(int id, int frequency, int type)
        : Enchantment(id, frequency, &EnchantmentCategory::weapon), type(type) {}
    virtual int getMinCost(int level) const;
    virtual int getMaxCost(int level) const;
    virtual int getMaxLevel() const { return 5; }
    virtual int getDamageBonus(int level, Mob* target) const;
    virtual int getDescriptionId() const;
    virtual bool isCompatibleWith(const Enchantment* other) const;
    virtual bool canEnchant(const ItemInstance& item) const;
};
