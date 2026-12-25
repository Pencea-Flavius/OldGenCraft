#include "world/entity/ai/goals/melee_attack_goal.h"
#include "world/entity/ai/look_control.h"
#include "world/entity/ai/sensing.h"
#include "world/entity/mob.h"
#include "world/entity/entity_types.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/level/pathfinder/path.h"
#include "world/level/level.h"

MeleeAttackGoal::MeleeAttackGoal(Mob* attacker, float speed, bool persistent)
:   attacker(attacker), attackType(0), speedMultiplier(speed), persistent(persistent),
    attackCooldown(0), repathDelay(0) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

MeleeAttackGoal::MeleeAttackGoal(Mob* attacker, int attackType, float speed, bool persistent)
:   attacker(attacker), attackType(attackType), speedMultiplier(speed), persistent(persistent),
    attackCooldown(0), repathDelay(0) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

static Path s_route;

bool MeleeAttackGoal::canUse() {
    Entity* t = attacker->getTarget();
    if (!t || !t->isAlive()) return false;
    if (attackType && t->getEntityTypeId() != attackType) return false;

    if (!t->isMob()) return false;
    if (attacker->getNavigation()->createPath(&s_route, (Mob*)t)) return true;

    if (attacker->level->pathOnHold(attacker)) { s_route.setSize(0); return true; }
    return false;
}

bool MeleeAttackGoal::canContinueToUse() {
    Entity* t = attacker->getTarget();
    if (!t || !t->isAlive()) return false;

    if (!persistent) return !attacker->getNavigation()->isDone() ||
                            attacker->level->pathOnHold(attacker);
    return attacker->isWithinRestriction((int)floorf(t->x), (int)floorf(t->y), (int)floorf(t->z));
}

void MeleeAttackGoal::start() {
    repathDelay = 0;
    if (s_route.getSize() > 0) attacker->getNavigation()->moveTo(s_route, speedMultiplier);
}

void MeleeAttackGoal::stop() { attacker->getNavigation()->stop(); }

void MeleeAttackGoal::tick() {
    Entity* t = attacker->getTarget();
    if (!t) return;
    attacker->getLookControl()->setLookAt(t, 30.0f, 30.0f);

    if (persistent || attacker->getSensing()->canSee(t)) {
        if (--repathDelay <= 0) {
            repathDelay = 4 + Entity::sharedRandom.nextInt(7);
            attacker->getNavigation()->moveTo((Mob*)t, speedMultiplier);
        }
    }

    if (attackCooldown > 0) attackCooldown--;
    float reachSqr = attacker->bbWidth * 2.0f * attacker->bbWidth * 2.0f;

    if (attacker->isBaby() && attacker->getEntityTypeId() == EntityTypes::IdZombie)
        reachSqr += t->bbWidth;
    if (attackCooldown <= 0 &&
        attacker->distanceToSqr(t->x, t->bb.y0, t->z) <= reachSqr) {
        attackCooldown = 20;
        attacker->doHurtTarget(t);
    }
}
