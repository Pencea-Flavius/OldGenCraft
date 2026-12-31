#include "world/entity/ai/goals/beg_goal.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/player.h"
#include "world/entity/local_player.h"
#include "world/entity/ai/look_control.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"

BegGoal::BegGoal(Wolf* wolf, float lookDistance)
:   wolf(wolf), player(0), lookDistance(lookDistance), lookTime(0) {
    setRequiredControlFlags(CONTROL_LOOK);
}

bool BegGoal::canUse() {
    player = (Player*)wolf->level->getNearestPlayer(wolf, lookDistance);
    if (!player) return false;
    wolf->setDespawnProtected();
    return playerHoldingInteresting(player);
}

bool BegGoal::canContinueToUse() {
    if (!player || !wolf->level->isLocalPlayer(player) || !player->isAlive()) return false;
    if (wolf->distanceToSqr(player) > lookDistance * lookDistance) return false;
    wolf->setDespawnProtected();
    return lookTime > 0 && playerHoldingInteresting(player);
}

void BegGoal::start() {
    wolf->setIsInterested(true);
    lookTime = 40 + Entity::sharedRandom.nextInt(40);
}

void BegGoal::stop() {
    wolf->setIsInterested(false);
    player = 0;
}

void BegGoal::tick() {
    if (!wolf->level->isLocalPlayer(player)) return;

    wolf->getLookControl()->setLookAt(player->x, player->y + player->getHeadHeight(), player->z,
                                      10, wolf->getMaxHeadXRot());
    --lookTime;
}

bool BegGoal::playerHoldingInteresting(Player* p) {
    ItemInstance* item = p->inventory->getSelected();
    if (!item || item->isNull()) return false;
    if (!wolf->isTame() && item->id == ITEM_BONE) return true;
    return wolf->isFood(item);
}
