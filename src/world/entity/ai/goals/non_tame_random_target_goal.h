
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_NON_TAME_RANDOM_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_NON_TAME_RANDOM_TARGET_GOAL_H

#include "world/entity/ai/goals/nearest_type_target_goal.h"

class TamableAnimal;

class NonTameRandomTargetGoal : public NearestTypeTargetGoal {
public:
    NonTameRandomTargetGoal(TamableAnimal* mob, int targetType, float within,
                            int randomInterval, bool mustSee);
    virtual bool canUse();
private:
    TamableAnimal* tamableMob;
};

#endif
