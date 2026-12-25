
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_MUSIC_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_MUSIC_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"

struct World;

class MusicTileEntity : public TileEntity {
    typedef TileEntity super;
public:
    MusicTileEntity() : TileEntity(TE_MUSIC), note(0), on(false) {}
    virtual bool save(CompoundTag* tag);
    virtual void load(CompoundTag* tag);
    void tune() { note = (unsigned char)((note + 1) % 25); }

    void playNote(World* w, int x, int y, int z);

    unsigned char note;
    bool on;
};

#endif
