#include "world/entity/ai/goals/follow_owner_goal.h"
#include "world/entity/animal/tamable_animal.h"
#include "world/entity/ai/goals/sit_goal.h"
#include "world/entity/ai/look_control.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include <cmath>

FollowOwnerGoal::FollowOwnerGoal(TamableAnimal* tamable, float speed, float startDistance, float stopDistance)
:   tamable(tamable), ownerId(0), speed(speed), timeToRecalcPath(0),
    stopDistance(stopDistance), startDistance(startDistance), oldAvoidWater(false) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

Mob* FollowOwnerGoal::owner() const {
    if (!ownerId) return 0;
    Entity* e = tamable->level->getEntity(ownerId);
    return (e && e->isAlive() && e->isMob()) ? (Mob*)e : 0;
}

bool FollowOwnerGoal::canUse() {
    Mob* o = tamable->getOwner();
    if (!o) return false;
    if (tamable->isSitting()) return false;
    if (tamable->distanceToSqr(o) < startDistance * startDistance) return false;
    ownerId = o->entityId;
    return true;
}

bool FollowOwnerGoal::canContinueToUse() {
    Mob* o = owner();
    return o && (!tamable->getNavigation()->isDone() || tamable->level->pathOnHold(tamable)) &&
           tamable->distanceToSqr(o) > stopDistance * stopDistance && !tamable->isSitting();
}

void FollowOwnerGoal::start() {
    timeToRecalcPath = 0;
    oldAvoidWater = tamable->getNavigation()->getAvoidWater();
    tamable->getNavigation()->setAvoidWater(false);
}

void FollowOwnerGoal::stop() {
    ownerId = 0;
    tamable->getNavigation()->stop();
    tamable->getNavigation()->setAvoidWater(oldAvoidWater);
}

void FollowOwnerGoal::tick() {
    Mob* o = owner();
    if (!o) return;
    tamable->getLookControl()->setLookAt(o, 10, tamable->getMaxHeadXRot());
    if (tamable->isSitting()) return;

    if (--timeToRecalcPath > 0) return;
    timeToRecalcPath = 10;

    const bool held = tamable->level->pathOnHold(tamable);
    if (tamable->getNavigation()->moveTo(o, speed) || held) return;
    if (tamable->distanceToSqr(o) < TeleportDistance * TeleportDistance) return;
    teleportNearOwner(tamable, o);
}

bool FollowOwnerGoal::teleportNearOwner(TamableAnimal* tamable, Mob* o) {

    if (tamable->getSitGoal()->wantsToSit()) return false;

    Level* level = tamable->level;
    int sx = (int)floorf(o->x) - 2;
    int sz = (int)floorf(o->z) - 2;
    int y  = (int)floorf(o->bb.y0);
    for (int x = 0; x <= 4; x++) {
        for (int z = 0; z <= 4; z++) {
            if (x >= 1 && z >= 1 && x <= 3 && z <= 3) continue;
            if (level->isTopSolidBlocking(sx + x, y - 1, sz + z) &&
                !level->isSolidBlockingTile(sx + x, y, sz + z) &&
                !level->isSolidBlockingTile(sx + x, y + 1, sz + z)) {
                tamable->moveTo(sx + x + .5f, (float)y, sz + z + .5f, tamable->yRot, tamable->xRot);
                tamable->getNavigation()->stop();
                return true;
            }
        }
    }
    return false;
}
