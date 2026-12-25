
#ifndef MCPSP_WORLD_ENTITY_BOSS_WITHER_SKULL_H
#define MCPSP_WORLD_ENTITY_BOSS_WITHER_SKULL_H

#include "world/entity/fireball.h"

class WitherSkull : public Fireball {
public:
    WitherSkull(Level* level);
    WitherSkull(Level* level, Mob* mob, float xa, float ya, float za);
    virtual int  getEntityTypeId() const;
    virtual bool shouldBurn() { return false; }
    virtual bool isOnFire() { return false; }
    virtual bool isPickable() { return false; }
    virtual bool hurt(const DamageSource&, int) { return false; }
    bool dangerous;
protected:
    virtual float getInertia() { return dangerous ? 0.73f : Fireball::getInertia(); }
    virtual void onHit(Entity* hitEntity, const struct BlockHit* tileHit);
};

#endif
