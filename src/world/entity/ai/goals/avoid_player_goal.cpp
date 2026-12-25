#include "world/entity/ai/goals/avoid_player_goal.h"
#include "world/entity/path_finder_mob.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/entity/ai/sensing.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/level/pathfinder/path.h"
#include "util/random_pos.h"

AvoidPlayerGoal::AvoidPlayerGoal(PathfinderMob* mob, int avoidType, float maxDist,
                                 float walkSpeed, float sprintSpeed)
:   mob(mob), avoidType(avoidType), maxDist(maxDist), walkSpeed(walkSpeed),
    sprintSpeed(sprintSpeed), toAvoidId(0), pos(0, 0, 0) {
    setRequiredControlFlags(CONTROL_MOVE);
}

Entity* AvoidPlayerGoal::toAvoid() const {
    Entity* e = toAvoidId ? mob->level->getEntity(toAvoidId) : 0;
    return (e && e->isAlive()) ? e : 0;
}

static Path s_route;

bool AvoidPlayerGoal::canUse() {
    Entity* avoid = 0;
    if (avoidType == EntityTypes::IdLocalPlayer) {
        if (mob->isTame()) return false;
        avoid = mob->level->getNearestPlayer(mob, maxDist);
        if (!avoid) return false;
    } else {
        static EntityList entities;
        mob->level->getEntitiesOfType(avoidType, mob->bb.grow(maxDist, 3, maxDist), entities);
        if (entities.empty()) return false;
        avoid = entities[0];
    }
    toAvoidId = avoid->entityId;

    if (!mob->getSensing()->canSee(avoid)) return false;

    Vec3 dir(mob->x - avoid->x, mob->y - avoid->y, mob->z - avoid->z);
    if (!RandomPos::generateRandomPos(pos, mob, 16, 7, &dir)) return false;
    if (avoid->distanceToSqr(pos.x, pos.y, pos.z) < avoid->distanceToSqr(mob)) return false;

    return mob->getNavigation()->createPathEndingAt(&s_route, pos.x, pos.y, pos.z);
}

bool AvoidPlayerGoal::canContinueToUse() {
    return toAvoid() && !mob->getNavigation()->isDone();
}

void AvoidPlayerGoal::start() {
    mob->getNavigation()->moveTo(s_route, walkSpeed);
}

void AvoidPlayerGoal::stop() { toAvoidId = 0; }

void AvoidPlayerGoal::tick() {
    Entity* a = toAvoid();
    if (a && mob->distanceToSqr(a) < 7 * 7) mob->getNavigation()->setSpeed(sprintSpeed);
    else mob->getNavigation()->setSpeed(walkSpeed);
}
