#include "world/entity/ai/goals/open_door_goal.h"
#include "world/entity/mob.h"
#include "world/level/level.h"
#include "world/level/tile/tile.h"

bool OpenDoorGoal::canContinueToUse() {
    return closeDoor && forgetTime > 0 && DoorInteractGoal::canContinueToUse();
}

void OpenDoorGoal::start() {
    forgetTime = 20;
    doorSetOpen(mob->level->w, doorX, doorY, doorZ, true);
}

void OpenDoorGoal::stop() {
    if (closeDoor) doorSetOpen(mob->level->w, doorX, doorY, doorZ, false);
}

void OpenDoorGoal::tick() {
    --forgetTime;
    DoorInteractGoal::tick();
}
