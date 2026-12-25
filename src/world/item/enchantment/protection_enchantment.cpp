#include "world/item/enchantment/protection_enchantment.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/damagesource/damage_source.h"
#include "world/entity/entity.h"
#include "client/gui/strings.h"
#include "util/mth.h"

static const int names[] = { IDS_ENCHANTMENT_PROTECT_ALL, IDS_ENCHANTMENT_PROTECT_FIRE,
                             IDS_ENCHANTMENT_PROTECT_FALL, IDS_ENCHANTMENT_PROTECT_EXPLOSION,
                             IDS_ENCHANTMENT_PROTECT_PROJECTILE };
static const int minCost[] = { 1, 10, 5, 5, 3 };
static const int levelCost[] = { 11, 8, 6, 8, 6 };
static const int levelCostSpan[] = { 20, 12, 10, 12, 15 };

ProtectionEnchantment::ProtectionEnchantment(int id, int frequency, int type)
    : Enchantment(id, frequency, &EnchantmentCategory::armor), type(type) {
    if (type == FALL) category = &EnchantmentCategory::armor_feet;
}

int ProtectionEnchantment::getMinCost(int level) const { return minCost[type] + (level - 1) * levelCost[type]; }
int ProtectionEnchantment::getMaxCost(int level) const { return getMinCost(level) + levelCostSpan[type]; }
int ProtectionEnchantment::getDescriptionId() const { return names[type]; }

int ProtectionEnchantment::getDamageProtection(int level, const DamageSource& source) const {
    if (source.isBypassInvul()) return 0;
    float protect = (6 + level * level) / 3.0f;
    if (type == ALL) return Mth::floor(protect * 0.75f);
    if (type == FIRE && source.isFire()) return Mth::floor(protect * 1.25f);
    if (type == FALL && source.is(DamageSource::Fall)) return Mth::floor(protect * 2.5f);
    if (type == EXPLOSION && source.is(DamageSource::Explosion)) return Mth::floor(protect * 1.5f);
    if (type == PROJECTILE && source.isProjectile()) return Mth::floor(protect * 1.5f);
    return 0;
}

bool ProtectionEnchantment::isCompatibleWith(const Enchantment* other) const {
    if (other && other->id >= ALL_DAMAGE_PROTECTION && other->id <= PROJECTILE_PROTECTION) {
        const ProtectionEnchantment* pe = (const ProtectionEnchantment*)other;
        if (pe->type == type) return false;
        if (type == FALL || pe->type == FALL) return true;
        return false;
    }
    return Enchantment::isCompatibleWith(other);
}

int ProtectionEnchantment::getFireAfterDampener(Entity* entity, int time) {
    int level = EnchantmentHelper::getEquipmentLevel(Enchantment::FIRE_PROTECTION, entity);
    if (level > 0) time -= Mth::floor(time * (level * 0.15f));
    return time;
}

float ProtectionEnchantment::getExplosionKnockbackAfterDampener(Entity* entity, float power) {
    int level = EnchantmentHelper::getEquipmentLevel(Enchantment::EXPLOSION_PROTECTION, entity);
    if (level > 0) power -= Mth::floor(power * (level * 0.15f));
    return power;
}
