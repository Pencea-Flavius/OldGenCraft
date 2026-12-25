#include "world/entity/ai/goals/owner_hurt_by_target_goal.h"
#include "world/entity/animal/tamable_animal.h"
#include "world/level/level.h"

OwnerHurtByTargetGoal::OwnerHurtByTargetGoal(TamableAnimal* tameAnimal)
:   TargetGoal(tameAnimal, 32, false), tameAnimal(tameAnimal), ownerLastHurtById(0) {
    setRequiredControlFlags(CONTROL_MOVE);
}

bool OwnerHurtByTargetGoal::canUse() {
    if (!tameAnimal->isTame()) return false;
    Mob* owner = tameAnimal->getOwner();
    if (!owner) return false;
    Mob* by = owner->getLastHurtByMob();
    ownerLastHurtById = by ? by->entityId : 0;
    return canAttack(by, true);
}

void OwnerHurtByTargetGoal::start() {
    mob->setTarget(mob->level->getEntity(ownerLastHurtById));
    unseenTicks = 0;
}
