
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_TAKE_FLOWER_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_TAKE_FLOWER_GOAL_H

#include "world/entity/ai/goal.h"

class Villager;
class VillagerGolem;

class TakeFlowerGoal : public Goal {
public:
    explicit TakeFlowerGoal(Villager* villager);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
private:
    VillagerGolem* golem() const;
    Villager* villager;
    int  golemId = 0;
    int  pickupTick = 0;
    bool takeFlower = false;
};

#endif
