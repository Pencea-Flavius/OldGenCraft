
#ifndef MCPSP_WORLD_ENTITY_FIREBALL_H
#define MCPSP_WORLD_ENTITY_FIREBALL_H

#include "world/entity/entity.h"

class Mob;

class Fireball : public Entity {
public:
    Fireball(Level* level);
    Fireball(Level* level, float x, float y, float z, float xa, float ya, float za);
    Fireball(Level* level, Mob* mob, float xa, float ya, float za);

    virtual int  getEntityTypeId() const;
    virtual bool shouldRenderAtSqrDistance(float distance);

    virtual bool shouldAlwaysRender() { return true; }
    virtual bool shouldRender(float, float, float) { return !removed; }
    virtual void tick();

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
    virtual bool isPickable() { return true; }
    virtual float getPickRadius() { return 1; }
    virtual bool hurt(const DamageSource& source, int damage);
    virtual float getShadowHeightOffs() { return 0; }
    virtual float getBrightness(float ) { return 1.0f; }
    virtual bool isFullBright() { return true; }

    virtual bool shouldBurn() { return true; }

    virtual void addTrailParticle(float x, float y, float z, float xa, float ya, float za);

    Entity* getOwner() const;

    int   ownerId;
    float xPower, yPower, zPower;

protected:
    virtual void onHit(Entity* hitEntity, const struct BlockHit* tileHit);
    virtual float getInertia() { return 0.95f; }

private:
    void _init();
    void setPower(float xa, float ya, float za);

    int  xTile, yTile, zTile;
    int  lastTile;
    bool inGround;
    int  life;
    int  flightTime;
};

class SmallFireball : public Fireball {
public:
    SmallFireball(Level* level);
    SmallFireball(Level* level, Mob* mob, float xa, float ya, float za);
    SmallFireball(Level* level, float x, float y, float z, float xa, float ya, float za);

    virtual int  getEntityTypeId() const;
    virtual bool isPickable() { return false; }
    virtual bool hurt(const DamageSource&, int) { return false; }

protected:
    virtual void onHit(Entity* hitEntity, const struct BlockHit* tileHit);
};

#endif
