
#ifndef MCPSP_WORLD_ENTITY_LIGHTNING_BOLT_H
#define MCPSP_WORLD_ENTITY_LIGHTNING_BOLT_H

#include "world/entity/entity.h"

struct World;

class LightningBolt : public Entity {
    typedef Entity super;
public:
    static const int START_LIFE = 2;

    LightningBolt(Level* level, float x, float y, float z);

    virtual void tick();
    virtual int  getEntityTypeId() const { return 0; }
    virtual bool shouldAlwaysRender() { return true; }
    virtual bool shouldRender(float, float, float) { return life >= 0; }
    virtual void addAdditonalSaveData(CompoundTag*) {}
    virtual void readAdditionalSaveData(CompoundTag*) {}

    int  life;
    long seed;
    int  flashes;

private:
    void placeFire(int xt, int yt, int zt);
};

void lightningStrike(World* w, int x, int y, int z);

#endif
