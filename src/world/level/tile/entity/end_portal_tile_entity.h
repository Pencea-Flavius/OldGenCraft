
#ifndef MCPSP_WORLD_LEVEL_TILE_ENTITY_END_PORTAL_TILE_ENTITY_H
#define MCPSP_WORLD_LEVEL_TILE_ENTITY_END_PORTAL_TILE_ENTITY_H

#include "world/level/tile/entity/tile_entity.h"

class TheEndPortalTileEntity : public TileEntity {
public:
    TheEndPortalTileEntity() : TileEntity(TE_END_PORTAL) { rendererId = TR_END_PORTAL_RENDERER; }
};

#endif
