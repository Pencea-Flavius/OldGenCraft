
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_BEACON_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_BEACON_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"

class BeaconTileEntity : public TileEntity {
public:
    BeaconTileEntity();
    virtual void tick();
    virtual bool worksUnloaded() const { return active; }
    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);

    static const unsigned char POWERS[4][2];
    void setPrimary(int effect);
    void setSecondary(int effect);
    static bool isPayment(int itemId);

    void  updateShape();
    float beam();

    int  levels;
    bool active;
    int  primary, secondary;
private:
    void applyEffects();
    void applyEffects(class Player* p);
    float grown;
    long  grownAt;
};

#endif
