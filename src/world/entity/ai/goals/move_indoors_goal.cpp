#include "world/entity/ai/goals/move_indoors_goal.h"
#include "world/entity/ai/village/villages.h"
#include "world/entity/path_finder_mob.h"
#include "world/level/level.h"
#include "world/level/weather.h"
#include "world/level/pathfinder/path_navigation.h"
#include "util/random_pos.h"
#include "world/level/dimension.h"
#include "util/mth.h"

MoveIndoorsGoal::MoveIndoorsGoal(PathfinderMob* mob) : mob(mob) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool MoveIndoorsGoal::canUse() {
    if ((mob->level->isDay() && !weatherIsRaining(mob->level->w)) || dimHasCeiling()) return false;
    if (Entity::sharedRandom.nextInt(50) != 0) return false;
    if (insideX != -1 && mob->distanceToSqr((float)insideX, mob->y, (float)insideZ) < 2 * 2) return false;
    std::shared_ptr<Village> village = mob->level->getVillages()->getClosestVillage(Mth::floor(mob->x), Mth::floor(mob->y), Mth::floor(mob->z), 14);
    if (!village) return false;
    std::shared_ptr<DoorInfo> _doorInfo = village->getBestDoorInfo(Mth::floor(mob->x), Mth::floor(mob->y), Mth::floor(mob->z));
    doorInfo = _doorInfo;
    return _doorInfo != 0;
}

bool MoveIndoorsGoal::canContinueToUse() { return !mob->getNavigation()->isDone(); }

void MoveIndoorsGoal::start() {
    insideX = -1;
    std::shared_ptr<DoorInfo> _doorInfo = doorInfo.lock();
    if (!_doorInfo) { doorInfo.reset(); return; }
    if (mob->distanceToSqr((float)_doorInfo->getIndoorX(), (float)_doorInfo->y, (float)_doorInfo->getIndoorZ()) > 16 * 16) {

        Vec3 towards(_doorInfo->getIndoorX() + 0.5f - mob->x, _doorInfo->getIndoorY() - mob->y, _doorInfo->getIndoorZ() + 0.5f - mob->z);
        Vec3 pos(0, 0, 0);
        if (RandomPos::generateRandomPos(pos, mob, 14, 3, &towards))
            mob->getNavigation()->moveTo(pos.x, pos.y, pos.z, 0.3f);
    } else {
        mob->getNavigation()->moveTo(_doorInfo->getIndoorX() + 0.5f, (float)_doorInfo->getIndoorY(), _doorInfo->getIndoorZ() + 0.5f, 0.3f);
    }
}

void MoveIndoorsGoal::stop() {
    std::shared_ptr<DoorInfo> _doorInfo = doorInfo.lock();
    if (!_doorInfo) { doorInfo.reset(); return; }
    insideX = _doorInfo->getIndoorX();
    insideZ = _doorInfo->getIndoorZ();
    doorInfo.reset();
}
