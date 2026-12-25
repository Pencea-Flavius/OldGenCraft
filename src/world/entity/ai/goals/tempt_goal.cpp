#include "world/entity/ai/goals/tempt_goal.h"
#include "world/entity/ai/look_control.h"
#include "world/entity/path_finder_mob.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item_instance.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"

#include <cmath>

TemptGoal::TemptGoal(PathfinderMob* mob, float speed, const int* items, int count, bool canScare)
:   mob(mob), speedMultiplier(speed), items(items), itemCount(count),
    playerId(0), timeout(0), offTicks(0), repathDelay(0), running(false),
    prevAvoidWater(false), canScare(canScare), px(0), py(0), pz(0), pRotX(0), pRotY(0) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

Entity* TemptGoal::player() const {
    return playerId ? mob->level->getEntity(playerId) : 0;
}

bool TemptGoal::canUse() {

    if (itemCount == 0) return false;
    if (timeout > 0) { timeout--; return false; }

    LocalPlayer* p = mob->level->getNearestPlayer(mob, 10.0f);
    playerId = p ? p->entityId : 0;
    if (!p) return false;

    ItemInstance* held = p->inventory->getSelected();
    if (!held) return false;
    for (int i = 0; i < itemCount; i++)
        if (held->id == items[i]) return true;
    return false;
}

bool TemptGoal::canContinueToUse() {
    if (canScare) {
        Entity* p = player();
        if (!p) return false;
        if (mob->distanceToSqr(p) < 6 * 6) {
            if (p->distanceToSqr(px, py, pz) > 0.1f * 0.1f) return false;
            if (fabsf(p->xRot - pRotX) > 5 || fabsf(p->yRot - pRotY) > 5) return false;
        } else {
            px = p->x; py = p->y; pz = p->z;
        }
        pRotX = p->xRot;
        pRotY = p->yRot;
    }
    if (canUse()) { offTicks = 0; return true; }
    return ++offTicks <= OFF_GRACE;
}

void TemptGoal::start() {

    if (Entity* p = player()) { px = p->x; py = p->y; pz = p->z; pRotX = p->xRot; pRotY = p->yRot; }
    running = true;
    offTicks = 0;
    prevAvoidWater = mob->getNavigation()->getAvoidWater();
    mob->getNavigation()->setAvoidWater(false);
}

void TemptGoal::stop() {
    playerId = 0;
    offTicks = 0;
    mob->getNavigation()->stop();
    mob->getNavigation()->setAvoidWater(prevAvoidWater);
    timeout = 100;
    running = false;
}

void TemptGoal::tick() {
    Entity* p = player();
    if (!p) return;
    mob->getLookControl()->setLookAt(p, 30.0f, mob->getMaxHeadXRot());

    if (mob->distanceToSqr(p) < 6.25f) {
        mob->getNavigation()->stop();
        return;
    }
    if (--repathDelay <= 0) {
        mob->getNavigation()->moveTo((Mob*)p, speedMultiplier);

        repathDelay = 10;
    }
}
