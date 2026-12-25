#include "world/entity/ai/goals/sit_goal.h"
#include "world/entity/ai/goals/follow_owner_goal.h"
#include "world/entity/animal/tamable_animal.h"
#include "world/level/pathfinder/path_navigation.h"

SitGoal::SitGoal(TamableAnimal* mob) : mob(mob), _wantToSit(false) {
    setRequiredControlFlags(CONTROL_JUMP | CONTROL_MOVE);
}

bool SitGoal::canUse() {
    if (!mob->isTame()) return false;
    if (mob->isInWater()) return false;
    if (!mob->onGround) return false;

    Mob* owner = mob->getOwner();
    if (!owner) return true;

    const float T = FollowOwnerGoal::TeleportDistance;
    if (mob->distanceToSqr(owner) < T * T && owner->getLastHurtByMob() != 0) return false;

    return _wantToSit;
}

void SitGoal::start() {
    mob->getNavigation()->stop();
    mob->setSitting(true);
}

void SitGoal::stop() { mob->setSitting(false); }
