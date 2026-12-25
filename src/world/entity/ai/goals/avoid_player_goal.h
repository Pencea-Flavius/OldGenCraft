
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_AVOID_PLAYER_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_AVOID_PLAYER_GOAL_H

#include "world/entity/ai/goal.h"
#include "world/level/pathfinder/vec3.h"

class PathfinderMob;
class Entity;

class AvoidPlayerGoal : public Goal {
public:

    AvoidPlayerGoal(PathfinderMob* mob, int avoidType, float maxDist, float walkSpeed, float sprintSpeed);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
private:
    Entity* toAvoid() const;
    PathfinderMob* mob;
    int   avoidType;
    float maxDist, walkSpeed, sprintSpeed;
    int   toAvoidId;
    Vec3  pos;
};

#endif
