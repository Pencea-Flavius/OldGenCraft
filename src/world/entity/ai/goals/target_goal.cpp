#include "world/entity/ai/goals/target_goal.h"
#include "world/entity/ai/sensing.h"
#include "world/entity/mob.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"

#include "world/level/pathfinder/path_navigation.h"
#include "world/level/pathfinder/path.h"
#include "world/level/pathfinder/node.h"
#include <math.h>

TargetGoal::TargetGoal(Mob* mob, float radius, bool needsSight, bool mustReach)
:   mob(mob), radius(radius), needsSight(needsSight), unseenTicks(0),
    mustReach(mustReach), reachCache(0), reachCacheTime(0) {}

bool TargetGoal::canReach(Entity* target) {
    reachCacheTime = 10 + Entity::sharedRandom.nextInt(5);
    static Path path;
    if (!target->isMob() || !mob->getNavigation()->createPath(&path, (Mob*)target)) return false;
    Node* last = path.last();
    if (!last) return false;
    int xx = last->x - (int)floorf(target->x);
    int zz = last->z - (int)floorf(target->z);
    return xx * xx + zz * zz <= 1.5 * 1.5;
}

bool TargetGoal::canAttack(Entity* candidate, bool ignoreSight) {
    if (!candidate || candidate == mob || !candidate->isAlive()) return false;

    if (!mob->canAttackType(candidate->getEntityTypeId())) return false;

    if (mob->isTame()) {
        if (candidate->isMob() && ((Mob*)candidate)->isTame()) return false;
        if (candidate == (Entity*)mob->getOwner()) return false;
    }

    if (candidate->isPlayer() &&
        ((Player*)candidate)->inventory->isCreative()) return false;

    if (!mob->isWithinRestriction((int)floorf(candidate->x), (int)floorf(candidate->y),
                                  (int)floorf(candidate->z))) return false;
    if (needsSight && !mob->getSensing()->canSee(candidate)) return false;
    if (mustReach) {
        if (--reachCacheTime <= 0) reachCache = 0;
        if (reachCache == 0) reachCache = canReach(candidate) ? 1 : 2;
        if (reachCache == 2) return false;
    }
    return true;
}

bool TargetGoal::canContinueToUse() {
    Entity* t = mob->getTarget();
    if (!t || !t->isAlive()) return false;
    if (mob->distanceToSqr(t) > radius * radius) return false;
    if (!needsSight) return true;

    if (mob->getSensing()->canSee(t)) { unseenTicks = 0; return true; }
    return ++unseenTicks <= UNSEEN_MEMORY;
}

void TargetGoal::stop() { mob->setTarget(0); unseenTicks = 0; }
