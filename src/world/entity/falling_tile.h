
#ifndef MCPSP_WORLD_ENTITY_FALLING_TILE_H
#define MCPSP_WORLD_ENTITY_FALLING_TILE_H

#include "world/entity/entity.h"

class FallingTile : public Entity {
    typedef Entity super;
public:
    FallingTile(Level* level);
    FallingTile(Level* level, float x, float y, float z, int tile, int data);
    virtual ~FallingTile();

    static const int MAX_FALLING_TILE = 20;
    static int  liveCount;
    static bool newFallingTileAllowed() { return liveCount < MAX_FALLING_TILE; }

    virtual void tick();
    virtual int  getEntityTypeId() const;
    virtual float getShadowHeightOffs() { return 0.0f; }
    virtual bool  isPickable() { return !removed; }

    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
    virtual void causeFallDamage(float distance);
    void setHurtsEntities(bool value) { hurtEntities = value; }

    int tile;
    int data;
    int time;
    bool  dropItem;
    bool  cancelDrop;
    bool  hurtEntities;
    int   fallDamageMax;
    float fallDamageAmount;

private:
    void init();
    bool landingMayPlace(int x, int y, int z);
};

#endif
