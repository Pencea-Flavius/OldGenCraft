#include "world/item/enchantment/thorns_enchantment.h"
#include "world/item/enchantment/enchantment_helper.h"
#include "world/item/item_instance.h"
#include "world/item/item.h"
#include "world/entity/mob.h"
#include "world/level/level.h"
#include "world/level/levelgen/Random.h"
#include "client/gui/strings.h"

static const float CHANCE_PER_LEVEL = 0.15f;

ThornsEnchantment::ThornsEnchantment(int id, int freq)
    : Enchantment(id, freq, &EnchantmentCategory::armor_torso) {
    setDescriptionId(IDS_ENCHANTMENT_THORNS);
}

bool ThornsEnchantment::canEnchant(const ItemInstance& item) const {
    Item* it = item.getItem();
    if (it && it->isArmor()) return true;
    return Enchantment::canEnchant(item);
}

bool ThornsEnchantment::shouldHit(int level, Random& random) {
    if (level <= 0) return false;
    return random.nextFloat() < CHANCE_PER_LEVEL * level;
}

int ThornsEnchantment::getDamage(int level, Random& random) {
    if (level > 10) return level - 10;
    return 1 + random.nextInt(4);
}

void ThornsEnchantment::doThornsAfterAttack(Entity* source, Mob* target, Random& random) {
    int level = EnchantmentHelper::getArmorThorns(target);
    ItemInstance* item = EnchantmentHelper::getRandomItemWith(Enchantment::THORNS, target);
    if (shouldHit(level, random)) {
        source->hurt(DamageSource::thorns(target), getDamage(level, random));
        source->level->playSound(source, "damage.thorns", .5f, 1.0f);
        if (item) item->hurt(3, target);
    } else {
        if (item) item->hurt(1, target);
    }
}
