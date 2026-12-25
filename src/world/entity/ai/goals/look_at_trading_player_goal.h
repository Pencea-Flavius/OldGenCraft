
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_LOOK_AT_TRADING_PLAYER_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_LOOK_AT_TRADING_PLAYER_GOAL_H

#include "world/entity/ai/goals/look_at_player_goal.h"

class Villager;

class LookAtTradingPlayerGoal : public LookAtPlayerGoal {
public:
    explicit LookAtTradingPlayerGoal(Villager* villager);
    virtual bool canUse();
private:
    Villager* villager;
};

#endif
