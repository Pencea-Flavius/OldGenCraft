#include "world/entity/ai/goals/owner_hurt_target_goal.h"
#include "world/entity/animal/tamable_animal.h"
#include "world/level/level.h"

OwnerHurtTargetGoal::OwnerHurtTargetGoal(TamableAnimal* tameAnimal)
:   TargetGoal(tameAnimal, 32, false), tameAnimal(tameAnimal), ownerLastHurtId(0) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool OwnerHurtTargetGoal::canUse() {
    if (!tameAnimal->isTame()) return false;
    Mob* owner = tameAnimal->getOwner();
    if (!owner) return false;
    Mob* by = owner->getLastHurtMob();
    ownerLastHurtId = by ? by->entityId : 0;
    return canAttack(by, true);
}

void OwnerHurtTargetGoal::start() {
    mob->setTarget(mob->level->getEntity(ownerLastHurtId));
    unseenTicks = 0;
}
