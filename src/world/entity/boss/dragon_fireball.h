
#ifndef MCPSP_WORLD_ENTITY_BOSS_DRAGON_FIREBALL_H
#define MCPSP_WORLD_ENTITY_BOSS_DRAGON_FIREBALL_H

#include "world/entity/fireball.h"

class DragonFireball : public Fireball {
public:
    static const float SPLASH_RANGE;
    static const float SPLASH_RANGE_SQ;

    explicit DragonFireball(Level* level);
    DragonFireball(Level* level, Mob* mob, float xa, float ya, float za);
    DragonFireball(Level* level, float x, float y, float z, float xa, float ya, float za);

    virtual int  getEntityTypeId() const;
    virtual bool isPickable() { return false; }
    virtual bool hurt(const DamageSource&, int) { return false; }
    virtual bool shouldBurn() { return false; }
    virtual void addTrailParticle(float x, float y, float z, float xa, float ya, float za);

protected:
    virtual void onHit(Entity* hitEntity, const struct BlockHit* tileHit);
};

void dragonFireballSplash(float x, float y, float z);

#endif
