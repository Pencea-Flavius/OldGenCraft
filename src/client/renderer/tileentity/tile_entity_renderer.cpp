
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/level/near_patch_cut.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/world.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "gpu/texture.h"
#include "gpu/font.h"
#include "platform/dcache.h"
#include "client/renderer/level/frustum.h"
#include <malloc.h>
#include "platform/path.h"
#include "client/player/player_state.h"
#include <cmath>
#include <cstdio>
#include <cstring>
#include "world/level/tile/entity/enchantment_table_entity.h"
#include "world/level/tile/entity/end_portal_tile_entity.h"
#include "world/level/tile/entity/beacon_tile_entity.h"
#include "world/level/tile/entity/ender_chest_tile_entity.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "world/level/tile/entity/piston_piece_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/entity/local_player.h"
#include "util/prof.h"

extern World g_world;

void renderAllTileEntities(Level* level, float a) {
    if (!level) return;

    const float CULL2 = 64.0f * 64.0f;
    std::vector<TileEntity*>& list = level->tileEntities;
    profAdd(PROFC_TELIST, (int)list.size());
    for (size_t i = 0; i < list.size(); i++) {
        TileEntity* te = list[i];
        if (!te || te->removed) continue;

        if (!level->isLoadedAt((float)te->x, (float)te->z)) continue;

        int tile = level->getTile(te->x, te->y, te->z);
        switch (te->rendererId) {
            case TR_SIGN_RENDERER:
                if (!isSign(tile)) { te->setRemoved(); continue; }
                break;
            case TR_CHEST_RENDERER:
                if (tile != BLOCK_CHEST && tile != BLOCK_TRAPPED_CHEST) { te->setRemoved(); continue; }
                break;
            case TR_MOB_SPAWNER_RENDERER:
                if (tile != BLOCK_MOB_SPAWNER) { te->setRemoved(); continue; }
                break;
            case TR_SKULL_RENDERER:
                if (tile != BLOCK_SKULL) { te->setRemoved(); continue; }
                break;
            case TR_PISTON_RENDERER:
                if (tile != BLOCK_PISTON_MOVING) continue;
                break;
            case TR_ENCHANTMENT_TABLE_RENDERER:
                if (tile != BLOCK_ENCHANTMENT_TABLE) { te->setRemoved(); continue; }
                break;
            case TR_END_PORTAL_RENDERER:
                if (tile != BLOCK_END_PORTAL) { te->setRemoved(); continue; }
                break;
            case TR_ENDER_CHEST_RENDERER:
                if (tile != BLOCK_ENDER_CHEST) { te->setRemoved(); continue; }
                break;
            case TR_BEACON_RENDERER:
                if (tile != BLOCK_BEACON) { te->setRemoved(); continue; }
                break;
            default: continue;
        }
        if (!worldColumnDrawn(&g_world, (float)te->x + 0.5f, (float)te->z + 0.5f)) continue;
        if (!g_level.player) continue;
        float dx = (te->x + 0.5f) - g_level.player->x, dy = (te->y + 0.5f) - g_level.player->y, dz = (te->z + 0.5f) - g_level.player->z;
        if (te->rendererId == TR_BEACON_RENDERER) {
            if (boxInFrustum(te->x - 1.0f, te->y - 1.0f, te->z - 1.0f, te->x + 2.0f, te->y + 256.0f, te->z + 2.0f))
                renderBeacon((BeaconTileEntity*)te, a);
            continue;
        }
        if (dx*dx + dy*dy + dz*dz > CULL2) continue;

        if (!boxInFrustum(te->x - 1.0f, te->y - 1.0f, te->z - 1.0f, te->x + 2.0f, te->y + 2.0f, te->z + 2.0f)) continue;
        profAdd(PROFC_TEDRAWN, 1);
        if (te->rendererId == TR_SIGN_RENDERER) {
            profAdd(PROFC_SIGNS, 1);
            profBegin(PROF_XSIGN); renderSign((SignTileEntity*)te, a); profEnd(PROF_XSIGN);
        }
        else if (te->rendererId == TR_CHEST_RENDERER) { profBegin(PROF_XCHEST); renderChestTile((ChestTileEntity*)te, a); profEnd(PROF_XCHEST); }
        else if (te->rendererId == TR_SKULL_RENDERER) renderSkullTile((SkullTileEntity*)te, a);
        else if (te->rendererId == TR_PISTON_RENDERER) renderPistonPiece((PistonPieceEntity*)te, a);
        else if (te->rendererId == TR_ENCHANTMENT_TABLE_RENDERER) renderEnchantTable((EnchantmentTableEntity*)te, a);
        else if (te->rendererId == TR_END_PORTAL_RENDERER) renderEndPortalTile((TheEndPortalTileEntity*)te, a);
        else if (te->rendererId == TR_ENDER_CHEST_RENDERER) { profBegin(PROF_XCHEST); renderEnderChestTile((EnderChestTileEntity*)te, a); profEnd(PROF_XCHEST); }
        else                                          renderMobSpawner((MobSpawnerTileEntity*)te, a);
    }
    renderPistonLanded();

}
