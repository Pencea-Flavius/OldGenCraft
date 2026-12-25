
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_OFFER_FLOWER_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_OFFER_FLOWER_GOAL_H

#include "world/entity/ai/goal.h"

class VillagerGolem;

class OfferFlowerGoal : public Goal {
public:
    static const int OFFER_TICKS = 400;
    OfferFlowerGoal(VillagerGolem* golem);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
private:
    VillagerGolem* golem;
    int villagerId;
    int _tick;
};

#endif
