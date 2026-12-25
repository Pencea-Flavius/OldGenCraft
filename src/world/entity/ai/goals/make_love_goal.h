
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_MAKE_LOVE_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_MAKE_LOVE_GOAL_H

#include "world/entity/ai/goal.h"
#include "world/entity/ai/village/village.h"

class Villager;

class MakeLoveGoal : public Goal {
public:
    explicit MakeLoveGoal(Villager* villager);
    virtual bool canUse();
    virtual void start();
    virtual void stop();
    virtual bool canContinueToUse();
    virtual void tick();
private:
    bool villageNeedsMoreVillagers();
    void breed();
    Villager* partner() const;

    Villager* villager;
    int partnerId = 0;
    int loveMakingTime = 0;
    std::weak_ptr<Village> village;
};

#endif
