#include "world/entity/ai/goals/move_through_village_goal.h"
#include "world/entity/path_finder_mob.h"
#include "world/level/level.h"
#include "world/entity/ai/village/villages.h"
#include "world/level/pathfinder/path_navigation.h"
#include "util/random_pos.h"
#include <cmath>

MoveThroughVillageGoal::MoveThroughVillageGoal(PathfinderMob* mob, float speed, bool onlyAtNight)
:   mob(mob), speed(speed), onlyAtNight(onlyAtNight) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool MoveThroughVillageGoal::canUse() {
    updateVisited();

    if (onlyAtNight && mob->level->isDay()) return false;

    std::shared_ptr<Village> village = mob->level->getVillages()->getClosestVillage(
        (int)floorf(mob->x), (int)floorf(mob->y), (int)floorf(mob->z), 0);
    if (!village) return false;

    std::shared_ptr<DoorInfo> di = getNextDoorInfo(village.get());
    if (!di) return false;
    doorInfo = di;
    const DoorInfo& door = *di;

    PathNavigation* nav = mob->getNavigation();
    bool oldCanOpenDoors = nav->canOpenDoors();
    nav->setCanOpenDoors(false);
    bool ok = nav->moveTo((float)door.x, (float)door.y, (float)door.z, speed);
    nav->setCanOpenDoors(oldCanOpenDoors);
    if (ok) return true;

    Vec3 pos(0, 0, 0);
    Vec3 dir(door.x - mob->x, door.y - mob->y, door.z - mob->z);
    if (!RandomPos::generateRandomPos(pos, mob, 10, 7, &dir)) return false;
    nav->setCanOpenDoors(false);
    ok = nav->moveTo(pos.x, pos.y, pos.z, speed);
    nav->setCanOpenDoors(oldCanOpenDoors);
    return ok;
}

bool MoveThroughVillageGoal::canContinueToUse() {
    if (mob->getNavigation()->isDone()) return false;
    float dist = mob->bbWidth + 4.f;
    std::shared_ptr<DoorInfo> di = doorInfo.lock();
    if (!di) return false;
    return mob->distanceToSqr(di->x, di->y, di->z) > dist * dist;
}

void MoveThroughVillageGoal::start() { mob->getNavigation()->setSpeed(speed); }

void MoveThroughVillageGoal::stop() {
    std::shared_ptr<DoorInfo> di = doorInfo.lock();
    if (!di) return;
    if (mob->getNavigation()->isDone() || mob->distanceToSqr(di->x, di->y, di->z) < 4 * 4)
        visited.push_back(doorInfo);
}

std::shared_ptr<DoorInfo> MoveThroughVillageGoal::getNextDoorInfo(Village* village) {
    std::shared_ptr<DoorInfo> closest;
    int closestDistSqr = 0x7fffffff;
    std::vector<std::shared_ptr<DoorInfo> >& doorInfos = village->getDoorInfos();
    for (size_t i = 0; i < doorInfos.size(); i++) {
        const std::shared_ptr<DoorInfo>& di = doorInfos[i];
        int distSqr = di->distanceToSqr((int)floorf(mob->x), (int)floorf(mob->y), (int)floorf(mob->z));
        if (distSqr < closestDistSqr) {
            if (hasVisited(di)) continue;
            closest = di;
            closestDistSqr = distSqr;
        }
    }
    return closest;
}

bool MoveThroughVillageGoal::hasVisited(const std::shared_ptr<DoorInfo>& di) {
    for (std::vector<std::weak_ptr<DoorInfo> >::iterator it = visited.begin(); it != visited.end();) {
        std::shared_ptr<DoorInfo> di2 = it->lock();
        if (!di2) { it = visited.erase(it); continue; }
        if (di->x == di2->x && di->y == di2->y && di->z == di2->z) return true;
        ++it;
    }
    return false;
}

void MoveThroughVillageGoal::updateVisited() {
    if (visited.size() > 15) visited.erase(visited.begin());
}
