
#include "world/item/bow_item.h"
#include "world/entity/player.h"
#include "world/entity/arrow.h"
#include "world/inventory/inventory.h"
#include "world/level/level.h"
#include "client/gamemode/gamemode.h"
#include "world/item/enchantment/enchantment.h"
#include "world/item/enchantment/enchantment_helper.h"
#include <stdlib.h>

extern Level g_level;

float BowItem::_getLaunchPower(int duration) const {
    float p = (float)(getMaxUseDuration() - duration) / 20.0f;
    p = ((p * p) + p * 2.0f) / 3.0f;
    return (p > 1.0f) ? 1.0f : p;
}

void BowItem::use(ItemInstance* item, Player* player, World*) {
    if (!hasArrow(player)) return;
    player->startUsingItem(*item, getMaxUseDuration());
}

bool BowItem::hasArrow(Player* player) {
    return player->inventory->isCreative() || player->inventory->hasResource(ITEM_ARROW);
}

void BowItem::releaseUsing(ItemInstance* item, Player* player, int duration) {
    const bool infiniteArrows = player->inventory->isCreative() ||
        EnchantmentHelper::getEnchantmentLevel(Enchantment::ARROW_INFINITE, *item) > 0;
    if (!infiniteArrows && !player->inventory->hasResource(ITEM_ARROW)) return;
    float pow = _getLaunchPower(duration);
    if (pow < 0.1f) return;

    Arrow* arrow = new Arrow(&g_level, player->x, player->y + player->getHeadHeight(),
                             player->z, player->yRot, player->xRot,
                             pow * 2.0f, pow == 1.0f, player);
    int damageBonus = EnchantmentHelper::getEnchantmentLevel(Enchantment::ARROW_DAMAGE, *item);
    if (damageBonus > 0) arrow->baseDamage += damageBonus * .5f + .5f;
    int knockbackBonus = EnchantmentHelper::getEnchantmentLevel(Enchantment::ARROW_KNOCKBACK, *item);
    if (knockbackBonus > 0) arrow->knockback = knockbackBonus;
    if (EnchantmentHelper::getEnchantmentLevel(Enchantment::ARROW_FIRE, *item) > 0) arrow->setOnFire(100);

    player->inventory->hurtSelected(1);
    g_level.playSound(player, "random.bow", 1.0f,
                      1.0f / ((rand() / (float)RAND_MAX) * 0.4f + 1.2f) + pow * 0.5f);
    if (infiniteArrows) arrow->pickup = Arrow::PICKUP_CREATIVE_ONLY;
    else player->inventory->removeResource(ITEM_ARROW);
    g_level.addEntity(arrow);
}
