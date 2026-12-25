
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_THROUGH_VILLAGE_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_MOVE_THROUGH_VILLAGE_GOAL_H

#include "world/entity/ai/goal.h"
#include "world/entity/ai/village/village.h"
#include <vector>

class PathfinderMob;

class MoveThroughVillageGoal : public Goal {
public:
    MoveThroughVillageGoal(PathfinderMob* mob, float speed, bool onlyAtNight);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
private:
    std::shared_ptr<DoorInfo> getNextDoorInfo(Village* village);
    bool hasVisited(const std::shared_ptr<DoorInfo>& di);
    void updateVisited();

    PathfinderMob* mob;
    float speed;
    std::weak_ptr<DoorInfo> doorInfo;
    bool  onlyAtNight;
    std::vector<std::weak_ptr<DoorInfo> > visited;
};

#endif
