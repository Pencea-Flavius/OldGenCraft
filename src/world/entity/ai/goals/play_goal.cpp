#include "world/entity/ai/goals/play_goal.h"
#include "world/entity/npc/villager.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include "util/random_pos.h"

PlayGoal::PlayGoal(Villager* mob, float speed) : mob(mob), speed(speed) {
    setRequiredControlFlags(CONTROL_MOVE);
}

Mob* PlayGoal::followFriend() const {
    Entity* e = followFriendId ? mob->level->getEntity(followFriendId) : 0;
    return e ? (Mob*)e : 0;
}

bool PlayGoal::canUse() {
    if (mob->getAge() >= 0) return false;
    if (Entity::sharedRandom.nextInt(400) != 0) return false;
    static EntityList children;
    mob->level->getEntitiesOfType(EntityTypes::IdVillager, mob->bb.grow(6, 3, 6), children);
    float closestDistSqr = 3.4028235e38f;
    for (size_t i = 0; i < children.size(); i++) {
        if (children[i] == (Entity*)mob) continue;
        Villager* friendV = (Villager*)children[i];
        if (friendV->isChasing()) continue;
        if (friendV->getAge() >= 0) continue;
        float distSqr = friendV->distanceToSqr(mob);
        if (distSqr > closestDistSqr) continue;
        closestDistSqr = distSqr;
        followFriendId = friendV->entityId;
    }
    if (!followFriend()) {
        Vec3 pos(0, 0, 0);
        if (!RandomPos::generateRandomPos(pos, mob, 16, 3, 0)) return false;
    }
    return true;
}

bool PlayGoal::canContinueToUse() { return playTime > 0 && followFriend() != 0; }

void PlayGoal::start() {
    if (followFriend()) mob->setChasing(true);
    playTime = 1000;
}

void PlayGoal::stop() {
    mob->setChasing(false);
    followFriendId = 0;
}

void PlayGoal::tick() {
    --playTime;
    if (Mob* f = followFriend()) {
        if (mob->distanceToSqr(f) > 2 * 2) mob->getNavigation()->moveTo(f, speed);
    } else {
        if (mob->getNavigation()->isDone()) {
            Vec3 pos(0, 0, 0);
            if (!RandomPos::generateRandomPos(pos, mob, 16, 3, 0)) return;
            mob->getNavigation()->moveTo(pos.x, pos.y, pos.z, speed);
        }
    }
}
