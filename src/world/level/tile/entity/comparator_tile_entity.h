
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_COMPARATOR_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_COMPARATOR_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"
#include "nbt/compound_tag.h"

struct World;

class ComparatorTileEntity : public TileEntity {
public:
    ComparatorTileEntity() : TileEntity(TE_COMPARATOR), output(0) { count++; }
    virtual ~ComparatorTileEntity() { count--; }
    virtual bool save(CompoundTag* tag) {
        if (!TileEntity::save(tag)) return false;
        tag->putInt("OutputSignal", output);
        return true;
    }
    virtual void load(CompoundTag* tag) {
        TileEntity::load(tag);
        output = tag->getInt("OutputSignal");
    }
    int output;
    static inline int count = 0;
};

void comparatorSourceChanged(World* w, int x, int y, int z);

#endif
