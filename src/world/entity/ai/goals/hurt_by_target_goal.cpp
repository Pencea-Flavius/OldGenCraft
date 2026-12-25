#include "world/entity/ai/goals/hurt_by_target_goal.h"
#include "world/entity/mob.h"

#include "world/level/level.h"

HurtByTargetGoal::HurtByTargetGoal(Mob* mob, float radius, bool alertSameType)
:   TargetGoal(mob, radius, false), alertSameType(alertSameType), oldHurtByMobId(0) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool HurtByTargetGoal::canUse() { return canAttack(mob->getLastHurtByMob(), true); }
void HurtByTargetGoal::start() {
    Mob* by = mob->getLastHurtByMob();
    mob->setTarget(by);
    oldHurtByMobId = by ? by->entityId : 0;
    if (!alertSameType) return;
    static EntityList nearby;
    AABB box = AABB(mob->x, mob->y, mob->z, mob->x + 1, mob->y + 1, mob->z + 1).grow(radius, 4, radius);
    mob->level->getEntitiesOfType(mob->getEntityTypeId(), box, nearby);
    for (unsigned int i = 0; i < nearby.size(); i++) {
        Mob* other = (Mob*)nearby[i];
        if (other == mob) continue;
        if (other->getTarget() != 0) continue;
        other->setTarget(by);
    }
}

void HurtByTargetGoal::tick() {
    Mob* by = mob->getLastHurtByMob();
    if (by && by->entityId != oldHurtByMobId) start();
}
