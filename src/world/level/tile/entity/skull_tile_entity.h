
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_SKULL_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_SKULL_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"

class SkullTileEntity : public TileEntity {
    typedef TileEntity super;
public:
    SkullTileEntity();

    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);

    void setSkullType(int t) { skullType = t; }
    int  getSkullType() const { return skullType; }
    void setRotation(int r) { rotation = r; }
    int  getRotation() const { return rotation; }

private:
    int skullType;
    int rotation;
};

#endif
