#include "world/entity/ai/goals/defend_village_target_goal.h"
#include "world/entity/animal/villager_golem.h"
#include "world/entity/ai/village/village.h"
#include "world/level/level.h"

DefendVillageTargetGoal::DefendVillageTargetGoal(VillagerGolem* golem)
:   TargetGoal(golem, 16, false, true), golem(golem), potentialTargetId(0) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool DefendVillageTargetGoal::canUse() {
    std::shared_ptr<Village> village = golem->getVillage();
    if (!village) return false;
    Mob* t = village->getClosestAggressor(golem);
    potentialTargetId = t ? t->entityId : 0;
    return canAttack(t, false);
}

void DefendVillageTargetGoal::start() {
    golem->setTarget(golem->level->getEntity(potentialTargetId));
    TargetGoal::start();
}
