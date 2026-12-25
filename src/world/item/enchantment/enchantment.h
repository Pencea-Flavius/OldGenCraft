#pragma once

#include "world/item/enchantment/enchantment_category.h"

struct ItemInstance;
struct DamageSource;
class Mob;

class Enchantment {
public:
    static const int FREQ_COMMON = 10;
    static const int FREQ_UNCOMMON = 5;
    static const int FREQ_RARE = 2;
    static const int FREQ_VERY_RARE = 1;

    enum {
        ALL_DAMAGE_PROTECTION = 0, FIRE_PROTECTION = 1, FALL_PROTECTION = 2,
        EXPLOSION_PROTECTION = 3, PROJECTILE_PROTECTION = 4, DROWN_PROTECTION = 5,
        WATER_WORKER = 6, THORNS = 7,
        DAMAGE_BONUS = 16, DAMAGE_BONUS_UNDEAD = 17, DAMAGE_BONUS_ARTHROPODS = 18,
        KNOCKBACK = 19, FIRE_ASPECT = 20, LOOT_BONUS = 21,
        DIGGING_BONUS = 32, UNTOUCHING = 33, DIG_DURABILITY = 34, RESOURCE_BONUS = 35,
        ARROW_DAMAGE = 48, ARROW_KNOCKBACK = 49, ARROW_FIRE = 50, ARROW_INFINITE = 51
    };

    static Enchantment* enchantments[256];
    static Enchantment* validEnchantments[32];
    static int validEnchantmentCount;
    static void staticCtor();
    static Enchantment* byId(int id) { return (id >= 0 && id < 256) ? enchantments[id] : 0; }

    const int id;
    virtual ~Enchantment() {}

    int getFrequency() const { return frequency; }
    virtual int getMinLevel() const { return 1; }
    virtual int getMaxLevel() const { return 1; }
    virtual int getMinCost(int level) const { return 1 + level * 10; }
    virtual int getMaxCost(int level) const { return getMinCost(level) + 5; }
    virtual int getDamageProtection(int level, const DamageSource& source) const { return 0; }
    virtual int getDamageBonus(int level, Mob* target) const { return 0; }
    virtual bool isCompatibleWith(const Enchantment* other) const { return this != other; }
    Enchantment* setDescriptionId(int id) { descriptionId = id; return this; }
    virtual int getDescriptionId() const { return descriptionId; }

    void getFullname(int level, char* out, int outSize) const;
    virtual bool canEnchant(const ItemInstance& item) const;

    static const char* getLevelString(int level);

    const EnchantmentCategory* category;

protected:
    Enchantment(int id, int frequency, const EnchantmentCategory* category);

private:
    const int frequency;
    int descriptionId = 0;
};
