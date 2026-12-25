#pragma once

#include "world/item/enchantment/enchantment.h"

class Entity;

class ProtectionEnchantment : public Enchantment {
public:
    enum { ALL = 0, FIRE = 1, FALL = 2, EXPLOSION = 3, PROJECTILE = 4 };
    const int type;
    ProtectionEnchantment(int id, int frequency, int type);
    virtual int getMinCost(int level) const;
    virtual int getMaxCost(int level) const;
    virtual int getMaxLevel() const { return 4; }
    virtual int getDamageProtection(int level, const DamageSource& source) const;
    virtual int getDescriptionId() const;
    virtual bool isCompatibleWith(const Enchantment* other) const;

    static int   getFireAfterDampener(Entity* entity, int time);
    static float getExplosionKnockbackAfterDampener(Entity* entity, float power);
};
