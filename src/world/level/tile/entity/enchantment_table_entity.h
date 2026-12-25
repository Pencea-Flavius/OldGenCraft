
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_ENCHANTMENT_TABLE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_ENCHANTMENT_TABLE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"
#include "world/level/levelgen/Random.h"

class EnchantmentTableEntity : public TileEntity {
public:
    EnchantmentTableEntity();
    virtual void tick();

    int time;
    float flip, oFlip, flipT, flipA;
    float open, oOpen;
    float rot, oRot, tRot;
private:
    Random random;
};

#endif
