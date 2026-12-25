
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_TOWARDS_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_TOWARDS_TARGET_GOAL_H

#include "world/entity/ai/goal.h"
#include "world/level/pathfinder/vec3.h"

class PathfinderMob;
class Entity;

class MoveTowardsTargetGoal : public Goal {
public:
    MoveTowardsTargetGoal(PathfinderMob* mob, float speed, float within);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
private:
    PathfinderMob* mob;
    int   targetId;
    Vec3  wanted;
    float speed, within;
};

#endif
