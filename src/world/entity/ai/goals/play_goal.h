
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_PLAY_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_PLAY_GOAL_H

#include "world/entity/ai/goal.h"

class Villager;
class Mob;

class PlayGoal : public Goal {
public:
    PlayGoal(Villager* mob, float speed);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();
private:
    Mob* followFriend() const;
    Villager* mob;
    int   followFriendId = 0;
    float speed;
    int   playTime = 0;
};

#endif
