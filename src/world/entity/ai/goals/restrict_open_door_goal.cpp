#include "world/entity/ai/goals/restrict_open_door_goal.h"
#include "world/entity/ai/village/villages.h"
#include "world/entity/path_finder_mob.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include "util/mth.h"

bool RestrictOpenDoorGoal::canUse() {
    if (mob->level->isDay()) return false;
    std::shared_ptr<Village> village = mob->level->getVillages()->getClosestVillage(Mth::floor(mob->x), Mth::floor(mob->y), Mth::floor(mob->z), 16);
    if (!village) return false;
    std::shared_ptr<DoorInfo> _doorInfo = village->getClosestDoorInfo(Mth::floor(mob->x), Mth::floor(mob->y), Mth::floor(mob->z));
    if (!_doorInfo) return false;
    doorInfo = _doorInfo;
    return _doorInfo->distanceToInsideSqr(Mth::floor(mob->x), Mth::floor(mob->y), Mth::floor(mob->z)) < 1.5 * 1.5;
}

bool RestrictOpenDoorGoal::canContinueToUse() {
    if (mob->level->isDay()) return false;
    std::shared_ptr<DoorInfo> _doorInfo = doorInfo.lock();
    if (!_doorInfo) return false;
    return !_doorInfo->removed && _doorInfo->isInsideSide(Mth::floor(mob->x), Mth::floor(mob->z));
}

void RestrictOpenDoorGoal::start() {
    mob->getNavigation()->setCanOpenDoors(false);
    mob->getNavigation()->setCanPassDoors(false);
}

void RestrictOpenDoorGoal::stop() {
    mob->getNavigation()->setCanOpenDoors(true);
    mob->getNavigation()->setCanPassDoors(true);
    doorInfo.reset();
}

void RestrictOpenDoorGoal::tick() {
    std::shared_ptr<DoorInfo> _doorInfo = doorInfo.lock();
    if (_doorInfo) _doorInfo->incBookingCount();
}
