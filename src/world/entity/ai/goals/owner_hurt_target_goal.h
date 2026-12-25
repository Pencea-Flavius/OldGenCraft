
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_OWNER_HURT_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_OWNER_HURT_TARGET_GOAL_H

#include "world/entity/ai/goals/target_goal.h"

class TamableAnimal;

class OwnerHurtTargetGoal : public TargetGoal {
public:
    OwnerHurtTargetGoal(TamableAnimal* tameAnimal);
    virtual bool canUse();
    virtual void start();
private:
    TamableAnimal* tameAnimal;
    int ownerLastHurtId;
};

#endif
