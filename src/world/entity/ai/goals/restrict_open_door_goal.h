
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_RESTRICT_OPEN_DOOR_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_RESTRICT_OPEN_DOOR_GOAL_H

#include "world/entity/ai/goal.h"
#include "world/entity/ai/village/village.h"

class PathfinderMob;

class RestrictOpenDoorGoal : public Goal {
public:
    explicit RestrictOpenDoorGoal(PathfinderMob* mob) : mob(mob) {}
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
private:
    PathfinderMob* mob;
    std::weak_ptr<DoorInfo> doorInfo;
};

#endif
