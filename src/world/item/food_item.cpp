
#include "world/item/food_item.h"
#include "world/entity/player.h"
#include "world/level/level.h"
#include "client/gamemode/gamemode.h"
#include "client/gui/strings.h"
#include <stdlib.h>

extern Level g_level;

void FoodItem::use(ItemInstance* item, Player* player, World*) {
    if (player->canEat(canAlwaysEat)) {
        player->startUsingItem(*item, getMaxUseDuration());
    }
}

bool FoodItem::canEat(Player* player) const {
    return player->canEat(canAlwaysEat);
}

void FoodItem::useTimeDepleted(ItemInstance* item, Player* player) {
    --item->count;
    player->getFoodData()->eat(nutrition, saturationModifier);
    g_level.playSound(player, "random.burp", 0.5f, (rand() / (float)RAND_MAX) * 0.1f + 0.9f);
    addEatEffect(item, player);
}

void FoodItem::addEatEffect(ItemInstance*, Player* player) {
    if (effectId > 0 && Entity::sharedRandom.nextFloat() < effectProbability)
        player->addEffect(MobEffectInstance(effectId, effectDurationSeconds * 20, effectAmplifier));
}

void GoldenAppleItem::addEatEffect(ItemInstance* item, Player* player) {
    if (item->data > 0) {
        player->addEffect(MobEffectInstance(MobEffect::REGENERATION, 30 * 20, 3));
        player->addEffect(MobEffectInstance(MobEffect::DAMAGE_RESISTANCE, 300 * 20, 0));
        player->addEffect(MobEffectInstance(MobEffect::FIRE_RESISTANCE, 300 * 20, 0));
    } else {
        FoodItem::addEatEffect(item, player);
    }
}

void BowlFoodItem::useTimeDepleted(ItemInstance* item, Player* player) {
    FoodItem::useTimeDepleted(item, player);
    *item = ItemInstance(ITEM_BOWL, 1, 0);
}

unsigned short GoldenAppleItem::getUseDescriptionId(const ItemInstance* item) const {
    return (item && item->data != 0) ? IDS_DESC_ENCHANTED_GOLDENAPPLE : IDS_DESC_GOLDENAPPLE;
}
