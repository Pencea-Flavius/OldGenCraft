#include "world/item/fishing_rod_item.h"
#include "net/net_game.h"
#include "world/item/item_instance.h"
#include "world/entity/fishing_hook.h"
#include "world/entity/player.h"
#include "world/entity/animal/pig.h"
#include "world/entity/entity_types.h"
#include "world/entity/ai/goals/controlled_by_player_goal.h"
#include "world/inventory/inventory.h"
#include "world/level/level.h"
#include "client/renderer/item_hand.h"

void FishingRodItem::use(ItemInstance*, Player* player, World*) {
    if (player->fishing != 0) {
        int dmg = player->fishing->retrieve();
        player->inventory->hurtSelected(dmg);
        playerSwing();
    } else {
        player->level->playSound(player, "random.bow", 0.5f,
                                 0.4f / (Entity::sharedRandom.nextFloat() * 0.4f + 0.8f));
        FishingHook* hook = new FishingHook(player->level, player);
        player->fishing = hook;
        player->level->addEntity(hook);
        playerSwing();
    }
}

void CarrotOnAStickItem::hurtAndReplace(Player* player, int amount) {
    ItemInstance* held = player->inventory->getSelected();

    const bool breaks = held && held->data + amount > Item::items[held->id]->maxDamage;
    if (player->inventory->hurtSelected(amount) && breaks) {
        ItemInstance replacement(ITEM_FISHING_ROD, 1, 0);
        player->inventory->setItem(player->inventory->getLinkedSlot(player->inventory->selected),
                                   &replacement);
    }
}

void CarrotOnAStickItem::use(ItemInstance* item, Player* player, World*) {
    if (g_netClient) { if (player->riding && player->riding->getEntityTypeId() == EntityTypes::IdPig) netUse(player->riding, false); return; }
    if (player->riding && player->riding->getEntityTypeId() == EntityTypes::IdPig) {
        Pig* pig = (Pig*)player->riding;
        if (pig->getControlGoal()->canBoost() && maxDamage - item->data >= 7) {
            pig->getControlGoal()->boost();
            hurtAndReplace(player, 7);
        }
    }
}
