
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_INDOORS_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_INDOORS_GOAL_H

#include "world/entity/ai/goal.h"
#include "world/entity/ai/village/village.h"

class PathfinderMob;

class MoveIndoorsGoal : public Goal {
public:
    explicit MoveIndoorsGoal(PathfinderMob* mob);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
private:
    PathfinderMob* mob;
    std::weak_ptr<DoorInfo> doorInfo;
    int insideX = -1, insideZ = -1;
};

#endif
