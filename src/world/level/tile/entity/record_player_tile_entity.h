
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_RECORD_PLAYER_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_RECORD_PLAYER_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"
#include "nbt/compound_tag.h"

class RecordPlayerTileEntity : public TileEntity {
public:
    RecordPlayerTileEntity() : TileEntity(TE_RECORD_PLAYER), record(0) {}
    virtual bool save(CompoundTag* tag) {
        if (!TileEntity::save(tag)) return false;
        if (record > 0) tag->putInt("Record", record);
        return true;
    }
    virtual void load(CompoundTag* tag) {
        TileEntity::load(tag);
        record = tag->getInt("Record");
    }
    int record;
};

#endif
