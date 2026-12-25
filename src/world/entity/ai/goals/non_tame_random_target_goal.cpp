#include "world/entity/ai/goals/non_tame_random_target_goal.h"
#include "world/entity/animal/tamable_animal.h"

NonTameRandomTargetGoal::NonTameRandomTargetGoal(TamableAnimal* mob, int targetType,
                                                 float within, int randomInterval, bool mustSee)
:   NearestTypeTargetGoal(mob, targetType, within, randomInterval, mustSee), tamableMob(mob) {}

bool NonTameRandomTargetGoal::canUse() {
    if (tamableMob->isTame()) return false;
    return NearestTypeTargetGoal::canUse();
}
