
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_TRADE_WITH_PLAYER_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_TRADE_WITH_PLAYER_GOAL_H

#include "world/entity/ai/goal.h"

class Villager;

class TradeWithPlayerGoal : public Goal {
public:
    explicit TradeWithPlayerGoal(Villager* mob);
    virtual bool canUse();
    virtual void start();
    virtual void stop();
private:
    Villager* mob;
};

#endif
