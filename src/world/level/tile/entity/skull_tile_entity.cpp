
#include "world/level/tile/entity/skull_tile_entity.h"
#include "nbt/compound_tag.h"

SkullTileEntity::SkullTileEntity() : TileEntity(TE_SKULL), skullType(0), rotation(0) {
    rendererId = TR_SKULL_RENDERER;
}

bool SkullTileEntity::save(CompoundTag* tag) {
    if (!super::save(tag)) return false;
    tag->putByte("SkullType", (char)(skullType & 0xff));
    tag->putByte("Rot", (char)(rotation & 0xff));
    return true;
}

void SkullTileEntity::load(CompoundTag* tag) {
    super::load(tag);
    skullType = tag->getByte("SkullType");
    rotation = tag->getByte("Rot");
}
