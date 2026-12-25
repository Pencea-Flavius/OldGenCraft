#include "world/entity/ai/goals/leap_at_target_goal.h"
#include "world/entity/mob.h"
#include "world/level/level.h"
#include <cmath>

LeapAtTargetGoal::LeapAtTargetGoal(Mob* mob, float yd) : mob(mob), targetId(0), yd(yd) {
    setRequiredControlFlags(CONTROL_JUMP | CONTROL_MOVE);
}

bool LeapAtTargetGoal::canUse() {
    Entity* t = mob->getTarget();
    targetId = t ? t->entityId : 0;
    if (!t) return false;
    float d = mob->distanceToSqr(t);
    if (d < 2 * 2 || d > 4 * 4) return false;
    if (!mob->onGround) return false;
    if (Entity::sharedRandom.nextInt(5) != 0) return false;
    return true;
}

bool LeapAtTargetGoal::canContinueToUse() {
    Entity* t = targetId ? mob->level->getEntity(targetId) : 0;
    return t && t->isAlive() && !mob->onGround;
}

void LeapAtTargetGoal::start() {
    Entity* t = mob->level->getEntity(targetId);
    if (!t) return;
    float xdd = t->x - mob->x;
    float zdd = t->z - mob->z;
    float dd = sqrtf(xdd * xdd + zdd * zdd);
    if (dd < 0.0001f) dd = 0.0001f;
    mob->xd += (xdd / dd * 0.5f) * 0.8f + mob->xd * 0.2f;
    mob->zd += (zdd / dd * 0.5f) * 0.8f + mob->zd * 0.2f;
    mob->yd = yd;
}
