
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_FOLLOW_OWNER_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_FOLLOW_OWNER_GOAL_H

#include "world/entity/ai/goal.h"

class TamableAnimal;
class Mob;

class FollowOwnerGoal : public Goal {
public:
    static const int TeleportDistance = 12;
    FollowOwnerGoal(TamableAnimal* tamable, float speed, float startDistance, float stopDistance);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void start();
    virtual void stop();
    virtual void tick();

    static bool teleportNearOwner(TamableAnimal* tamable, Mob* owner);
private:
    Mob* owner() const;
    TamableAnimal* tamable;
    int   ownerId;
    float speed;
    int   timeToRecalcPath;
    float stopDistance, startDistance;
    bool  oldAvoidWater;
};

#endif
