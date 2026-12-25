
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_BEG_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_BEG_GOAL_H

#include "world/entity/ai/goal.h"

class Wolf;
class Player;

class BegGoal : public Goal {
public:
    BegGoal(Wolf* wolf, float lookDistance);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
private:
    bool playerHoldingInteresting(Player* player);
    Wolf*   wolf;
    Player* player;
    float   lookDistance;
    int     lookTime;
};

#endif
