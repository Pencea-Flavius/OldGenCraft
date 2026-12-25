#include "world/entity/ai/goals/nearest_type_target_goal.h"
#include "world/entity/mob.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"

NearestTypeTargetGoal::NearestTypeTargetGoal(Mob* mob, int targetType, float within,
                                             int randomInterval, bool mustSee, bool mustReach)
:   TargetGoal(mob, within, mustSee, mustReach), targetType(targetType),
    randomInterval(randomInterval), targetId(0) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool NearestTypeTargetGoal::canUse() {
    if (randomInterval > 0 && Entity::sharedRandom.nextInt(randomInterval) != 0) return false;
    static EntityList entities;
    AABB box = mob->bb.grow(radius, 4, radius);
    if (targetType == TARGET_MONSTER) mob->level->getEntitiesOfClass(EntityTypes::BaseEnemy, box, entities);
    else                              mob->level->getEntitiesOfType(targetType, box, entities);

    Entity* best = 0;
    float bestDist = 0;
    for (unsigned int i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (targetType == TARGET_MONSTER && !(e->isMob() && ((Mob*)e)->isMonsterClass())) continue;
        float d = mob->distanceToSqr(e);
        if (best && d >= bestDist) continue;
        if (!canAttack(e, false)) continue;
        best = e; bestDist = d;
    }
    if (!best) return false;
    targetId = best->entityId;
    return true;
}

void NearestTypeTargetGoal::start() {
    mob->setTarget(mob->level->getEntity(targetId));
    TargetGoal::start();
}
