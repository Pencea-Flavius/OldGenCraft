
#ifndef MCPSP_WORLD_ENTITY_EYE_OF_ENDER_SIGNAL_H
#define MCPSP_WORLD_ENTITY_EYE_OF_ENDER_SIGNAL_H

#include "world/entity/entity.h"

class EyeOfEnderSignal : public Entity {
    typedef Entity super;
public:
    explicit EyeOfEnderSignal(Level* level);
    EyeOfEnderSignal(Level* level, float x, float y, float z);

    void signalTo(float tx, int ty, float tz);

    virtual void tick();
    virtual void lerpMotion(float xd, float yd, float zd);
    virtual int  getEntityTypeId() const;
    virtual void addAdditonalSaveData(CompoundTag*) {}
    virtual void readAdditionalSaveData(CompoundTag*) {}
    virtual float getBrightness(float) { return 1.0f; }
    virtual bool isFullBright() { return true; }
    virtual bool isAttackable() { return false; }
    virtual bool getSpriteItem(short* id, short* data) const;

private:
    float tx, ty, tz;
    int life;
    bool surviveAfterDeath;
};

void eyeOfEnderDeathParticles(int x, int y, int z);

#endif
