
#ifndef MCPSP_WORLD_ENTITY_FLYING_MOB_H
#define MCPSP_WORLD_ENTITY_FLYING_MOB_H

#include "world/entity/mob.h"

class FlyingMob : public Mob {
public:
    FlyingMob(Level* level) : Mob(level) {}

    virtual void causeFallDamage(float ) {}
    virtual void travel(float xa, float ya);
    virtual bool onLadder() { return false; }
};

#endif
