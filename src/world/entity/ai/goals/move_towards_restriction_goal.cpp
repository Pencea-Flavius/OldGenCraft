#include "world/entity/ai/goals/move_towards_restriction_goal.h"
#include "world/entity/path_finder_mob.h"
#include "world/level/pathfinder/path_navigation.h"
#include "util/random_pos.h"

MoveTowardsRestrictionGoal::MoveTowardsRestrictionGoal(PathfinderMob* mob, float speed)
:   mob(mob), wanted(0, 0, 0), speed(speed) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool MoveTowardsRestrictionGoal::canUse() {
    if (mob->isWithinRestriction()) return false;

    Vec3 dir(mob->restrictX - mob->x, mob->restrictY - mob->y, mob->restrictZ - mob->z);
    return RandomPos::generateRandomPos(wanted, mob, 16, 7, &dir);
}

bool MoveTowardsRestrictionGoal::canContinueToUse() { return !mob->getNavigation()->isDone(); }

void MoveTowardsRestrictionGoal::start() {
    mob->getNavigation()->moveTo(wanted.x, wanted.y, wanted.z, speed);
}
