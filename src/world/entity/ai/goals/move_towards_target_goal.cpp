#include "world/entity/ai/goals/move_towards_target_goal.h"
#include "world/entity/path_finder_mob.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include "util/random_pos.h"

MoveTowardsTargetGoal::MoveTowardsTargetGoal(PathfinderMob* mob, float speed, float within)
:   mob(mob), targetId(0), wanted(0, 0, 0), speed(speed), within(within) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool MoveTowardsTargetGoal::canUse() {
    Entity* t = mob->getTarget();
    targetId = t ? t->entityId : 0;
    if (!t) return false;
    if (t->distanceToSqr(mob) > within * within) return false;

    Vec3 dir(t->x - mob->x, t->y - mob->y, t->z - mob->z);
    return RandomPos::generateRandomPos(wanted, mob, 16, 7, &dir);
}

bool MoveTowardsTargetGoal::canContinueToUse() {
    Entity* t = targetId ? mob->level->getEntity(targetId) : 0;
    return t && !mob->getNavigation()->isDone() && t->isAlive() &&
           t->distanceToSqr(mob) < within * within;
}

void MoveTowardsTargetGoal::stop() { targetId = 0; }

void MoveTowardsTargetGoal::start() {
    mob->getNavigation()->moveTo(wanted.x, wanted.y, wanted.z, speed);
}
