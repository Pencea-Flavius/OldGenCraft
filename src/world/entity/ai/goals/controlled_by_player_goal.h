
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_CONTROLLED_BY_PLAYER_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_CONTROLLED_BY_PLAYER_GOAL_H

#include "world/entity/ai/goal.h"

class Mob;

class ControlledByPlayerGoal : public Goal {
public:

    static const int MIN_BOOST_TIME = 20 * 7;
    static const int MAX_BOOST_TIME = 20 * 35;

    ControlledByPlayerGoal(Mob* mob, float maxSpeed, float walkSpeed);
    virtual void start();
    virtual void stop();
    virtual bool canUse();
    virtual void tick();

    bool isBoosting();
    void boost();
    bool canBoost();

private:
    Mob*  mob;
    float maxSpeed;
    float walkSpeed;
    float speed;
    bool  boosting;
    int   boostTime;
    int   boostTimeTotal;
};

#endif
