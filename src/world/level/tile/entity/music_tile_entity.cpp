#include "world/level/tile/entity/music_tile_entity.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"
#include "world/level/world.h"
#include "nbt/compound_tag.h"

bool MusicTileEntity::save(CompoundTag* tag) {
    if (!super::save(tag)) return false;
    tag->putByte("note", (char)note);
    return true;
}

void MusicTileEntity::load(CompoundTag* tag) {
    super::load(tag);
    int n = tag->getByte("note");
    if (n < 0) n = 0;
    if (n > 24) n = 24;
    note = (unsigned char)n;
}

void MusicTileEntity::playNote(World* w, int x, int y, int z) {
    if (&materialOf(worldBlock(w, x, y + 1, z)) != &Material::air) return;
    const Material* m = &materialOf(worldBlock(w, x, y - 1, z));
    int i = 0;
    if (m == &Material::stone) i = 1;
    if (m == &Material::sand)  i = 2;
    if (m == &Material::glass) i = 3;
    if (m == &Material::wood)  i = 4;
    Tile::tiles[BLOCK_NOTEBLOCK]->triggerEvent(w, x, y, z, i, note);
}
