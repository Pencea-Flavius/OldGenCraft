
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_TOWARDS_RESTRICTION_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_TOWARDS_RESTRICTION_GOAL_H

#include "world/entity/ai/goal.h"
#include "world/level/pathfinder/vec3.h"

class PathfinderMob;

class MoveTowardsRestrictionGoal : public Goal {
public:
    MoveTowardsRestrictionGoal(PathfinderMob* mob, float speed);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
private:
    PathfinderMob* mob;
    Vec3  wanted;
    float speed;
};

#endif
