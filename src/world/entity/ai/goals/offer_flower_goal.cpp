#include "world/entity/ai/goals/offer_flower_goal.h"
#include "world/entity/animal/villager_golem.h"
#include "world/entity/entity_types.h"
#include "world/entity/ai/look_control.h"
#include "world/level/level.h"

OfferFlowerGoal::OfferFlowerGoal(VillagerGolem* golem) : golem(golem), villagerId(0), _tick(0) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

bool OfferFlowerGoal::canUse() {
    if (!golem->level->isDay()) return false;
    if (Entity::sharedRandom.nextInt(8000) != 0) return false;
    Entity* best = golem->level->getClosestEntityOfClass(EntityTypes::IdVillager, golem->bb.grow(6, 2, 6), golem);
    villagerId = best ? best->entityId : 0;
    return best != 0;
}

bool OfferFlowerGoal::canContinueToUse() {
    return _tick > 0 && villagerId && golem->level->getEntity(villagerId);
}

void OfferFlowerGoal::start() {
    _tick = OFFER_TICKS;
    golem->offerFlower(true);
}

void OfferFlowerGoal::stop() {
    golem->offerFlower(false);
    villagerId = 0;
}

void OfferFlowerGoal::tick() {
    Entity* v = golem->level->getEntity(villagerId);
    if (v) golem->getLookControl()->setLookAt(v, 30, 30);
    --_tick;
}
