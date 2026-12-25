
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_DEFEND_VILLAGE_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_DEFEND_VILLAGE_TARGET_GOAL_H

#include "world/entity/ai/goals/target_goal.h"

class VillagerGolem;

class DefendVillageTargetGoal : public TargetGoal {
public:
    DefendVillageTargetGoal(VillagerGolem* golem);
    virtual bool canUse();
    virtual void start();
private:
    VillagerGolem* golem;
    int potentialTargetId;
};

#endif
