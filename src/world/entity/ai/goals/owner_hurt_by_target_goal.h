
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_OWNER_HURT_BY_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_OWNER_HURT_BY_TARGET_GOAL_H

#include "world/entity/ai/goals/target_goal.h"

class TamableAnimal;

class OwnerHurtByTargetGoal : public TargetGoal {
public:
    OwnerHurtByTargetGoal(TamableAnimal* tameAnimal);
    virtual bool canUse();
    virtual void start();
private:
    TamableAnimal* tameAnimal;
    int ownerLastHurtById;
};

#endif
