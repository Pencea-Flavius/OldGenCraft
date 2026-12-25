#include "world/entity/ai/goals/ozelot_attack_goal.h"
#include "world/entity/animal/ozelot.h"
#include "world/entity/ai/look_control.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"

OzelotAttackGoal::OzelotAttackGoal(Mob* mob) : mob(mob), targetId(0), attackTime(0) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

Entity* OzelotAttackGoal::target() const {
    Entity* e = targetId ? mob->level->getEntity(targetId) : 0;
    return (e && e->isAlive()) ? e : 0;
}

bool OzelotAttackGoal::canUse() {
    Entity* best = mob->getTarget();
    if (!best) return false;
    targetId = best->entityId;
    return true;
}

bool OzelotAttackGoal::canContinueToUse() {
    Entity* t = target();
    if (!t) return false;
    if (mob->distanceToSqr(t) > 15 * 15) return false;
    return !mob->getNavigation()->isDone() || canUse();
}

void OzelotAttackGoal::stop() {
    targetId = 0;
    mob->getNavigation()->stop();
}

void OzelotAttackGoal::tick() {
    Entity* t = target();
    if (!t) return;
    mob->getLookControl()->setLookAt(t, 30, 30);

    float meleeRadiusSqr = (mob->bbWidth * 2) * (mob->bbWidth * 2);
    float distSqr = mob->distanceToSqr(t->x, t->bb.y0, t->z);

    float speed = Ozelot::WALK_SPEED;
    if (distSqr > meleeRadiusSqr && distSqr < 4 * 4) speed = Ozelot::SPRINT_SPEED;
    else if (distSqr < 15 * 15) speed = Ozelot::SNEAK_SPEED;

    if (t->isMob()) mob->getNavigation()->moveTo((Mob*)t, speed);

    attackTime = attackTime - 1 > 0 ? attackTime - 1 : 0;

    if (distSqr > meleeRadiusSqr) return;
    if (attackTime > 0) return;
    attackTime = 20;
    mob->doHurtTarget(t);
}
