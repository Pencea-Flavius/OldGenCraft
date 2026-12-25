
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_TARGET_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_TARGET_GOAL_H

#include "world/entity/ai/goal.h"

class Mob;
class Entity;

class TargetGoal : public Goal {
public:

    TargetGoal(Mob* mob, float radius, bool needsSight, bool mustReach = false);
    virtual void start() { unseenTicks = 0; reachCache = 0; reachCacheTime = 0; }
    virtual bool canContinueToUse();
    virtual void stop();

    static const int UNSEEN_MEMORY = 60;
protected:

    bool canAttack(Entity* candidate, bool ignoreSight);

    Mob*  mob;
    float radius;
    bool  needsSight;
    int   unseenTicks;
    bool  mustReach;
    int   reachCache, reachCacheTime;
private:
    bool canReach(Entity* target);
};

#endif
