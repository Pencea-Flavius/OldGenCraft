
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_NEAREST_TYPE_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_NEAREST_TYPE_TARGET_GOAL_H

#include "world/entity/ai/goals/target_goal.h"

class NearestTypeTargetGoal : public TargetGoal {
public:
    enum { TARGET_MONSTER = -1 };
    NearestTypeTargetGoal(Mob* mob, int targetType, float within, int randomInterval,
                          bool mustSee, bool mustReach = false);
    virtual bool canUse();
    virtual void start();
private:
    int targetType, randomInterval, targetId;
};

#endif
