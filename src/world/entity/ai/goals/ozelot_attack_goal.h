
#ifndef MCPSP_WORLD_ENTITY_AI_GOALS_OZELOT_ATTACK_GOAL_H
#define MCPSP_WORLD_ENTITY_AI_GOALS_OZELOT_ATTACK_GOAL_H

#include "world/entity/ai/goal.h"

class Mob;
class Entity;

class OzelotAttackGoal : public Goal {
public:
    OzelotAttackGoal(Mob* mob);
    virtual bool canUse();
    virtual bool canContinueToUse();
    virtual void stop();
    virtual void tick();
private:
    Entity* target() const;
    Mob* mob;
    int  targetId;
    int  attackTime;
};

#endif
