
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_LEAP_AT_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_LEAP_AT_TARGET_GOAL_H

#include "world/entity/ai/goal.h"

class Mob;

class LeapAtTargetGoal : public Goal {
public:
    LeapAtTargetGoal(Mob* mob, float yd);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
private:
    Mob*  mob;
    int   targetId;
    float yd;
};

#endif
