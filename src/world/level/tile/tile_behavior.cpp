
#include <string.h>
#include "world/level/weather.h"
#include "world/level/tile/tile_behavior.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/heavy_tile.h"
#include "world/level/tile/random_tick_pick.h"
#include "world/level/level.h"
#include "world/entity/falling_tile.h"
#include "world/entity/local_player.h"
#include <stdlib.h>
#include <math.h>

void HeavyTile::onPlace(World* w, int x, int y, int z) {
    if (g_genLitCapture) return;
    worldScheduleTick(w, x, y, z, id, HEAVY_TILE_TICK_DELAY);
}
void HeavyTile::neighborChanged(World* w, int x, int y, int z) { worldScheduleTick(w, x, y, z, id, HEAVY_TILE_TICK_DELAY); }

bool HeavyTile::isFree(World* w, int x, int y, int z) {
    unsigned char t = worldBlock(w, x, y, z);
    return t == BLOCK_AIR || t == BLOCK_FIRE || isLiquidId(t);
}

bool HeavyTile::dropsInstantly(World* w, int x, int y, int z, int id) {
    if (g_level.canTickAt(x + 0.5f, z + 0.5f)) return false;
    worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
    while (isFree(w, x, y - 1, z) && y > 0) y--;
    if (y > 0) worldSetTileUpdate(w, x, y, z, (unsigned char)id, 0);
    return true;
}

void HeavyTile::checkSlide(World* w, int x, int y, int z) {
    if (isFree(w, x, y - 1, z) && y >= 0) {
        if (dropsInstantly(w, x, y, z, id)) return;

        if (!FallingTile::newFallingTileAllowed()) {
            worldScheduleTick(w, x, y, z, id, HEAVY_TILE_TICK_DELAY);
            return;
        }
        FallingTile* e = new FallingTile(&g_level, x + 0.5f, y + 0.5f, z + 0.5f, id, worldData(w, x, y, z));
        falling(e);
        g_level.addEntity(e);
    }
}

bool tileUnobstructedAt(World* w, unsigned char id, int x, int y, int z) {
    Tile* t = Tile::tiles[id];
    BlockAABB boxes[TILE_MAX_BOXES];
    int n = t->getAABB(w, x, y, z, boxes);
    for (int i = 0; i < n; i++) {
        AABB box(boxes[i].x0, boxes[i].y0, boxes[i].z0,
                 boxes[i].x1, boxes[i].y1, boxes[i].z1);
        if (!g_level.isUnobstructed(box)) return false;
    }
    return true;
}

bool tileMayPlace(World* w, unsigned char id, int x, int y, int z, int face, int data) {
    if (!tileUnobstructedAt(w, id, x, y, z)) return false;

    if (id == BLOCK_TALLGRASS && !bushMayPlaceOn(w, id, data, x, y, z)) return false;
    return Tile::tiles[id]->mayPlace(w, x, y, z, face);
}

void tileNeighborChanged(World* w, int x, int y, int z, int type) {

    Tile::tiles[worldBlock(w, x, y, z)]->neighborChanged(w, x, y, z, type);
}

static unsigned int s_tick = 0;

static inline int simDistChunks() {
    extern float g_viewDist;
    int d = (int)(g_viewDist / (float)CHUNK_SX) + 1;
#if defined(PLATFORM_3DS)
    d--;
#endif
    return d < 2 ? 2 : d;
}

enum { MAX_UPDATES = 256, MAX_GRASS_TICKS = 100, MAX_LAVA_TICKS = 100 };

void tileRandomTick(World* w) {
    s_tick++;

    static bool s_ticks[256];
    static bool s_ticksInit = false;
    if (!s_ticksInit) {
        for (int i = 0; i < 256; i++) s_ticks[i] = Tile::tiles[i] && Tile::tiles[i]->randomTicks;
        s_ticksInit = true;
    }
    int updates = 0, grassTicks = 0, lavaTicks = 0;

    const int simD = simDistChunks();
    const int nP = g_level.playerCount;
    int pcx[MAX_LOCAL_PLAYERS], pcz[MAX_LOCAL_PLAYERS];
    for (int i = 0; i < nP; i++) {

        pcx[i] = (int)floorf(g_level.players[i]->x) >> 4;
        pcz[i] = (int)floorf(g_level.players[i]->z) >> 4;
    }

    const int nSlots = w->slotN * w->slotN;
    int slot = (int)(s_tick % (unsigned int)nSlots) - 1;
    for (int k = 0; k < nSlots; k++) {
        if (++slot == nSlots) slot = 0;
        LevelChunk* lc = &w->slots[slot];
        if (!lc->isAt(lc->x, lc->z) || lc->generating) continue;
        int cx = lc->x, cz = lc->z;

        bool inSim = nP == 0;
        for (int i = 0; i < nP && !inSim; i++) {
            int dx = cx - pcx[i], dz = cz - pcz[i];
            if (dx < 0) dx = -dx;
            if (dz < 0) dz = -dz;
            inSim = dx <= simD && dz <= simD;
        }
        if (!inSim) continue;
        int xo = cx * CHUNK_SX, zo = cz * CHUNK_SZ;
        dimensionAt((float)xo);
        weatherTickChunk(w, xo, zo);

        unsigned int chunkIndex = (unsigned int)slot;

        signed char mayTick[N_SECTIONS];
        memset(mayTick, -1, sizeof mayTick);
        for (unsigned int i = 0; i < SAMPLES_PER_CHUNK && updates < MAX_UPDATES; i++) {
            int lx, lz, y;
            randomTickPick(s_tick, chunkIndex, i, &lx, &lz, &y);
            int x = xo + lx, z = zo + lz;
            signed char& m = mayTick[y >> 4];
            if (m < 0) m = blockSectionMayHold(w, x, y, z, s_ticks);
            if (!m) continue;
            const unsigned char id = worldBlock(w, x, y, z);
            Tile* t = Tile::tiles[id];
            if (!t->randomTicks) continue;
            if ((id == BLOCK_GRASS && grassTicks >= MAX_GRASS_TICKS) ||
                (id == BLOCK_CALM_LAVA && lavaTicks >= MAX_LAVA_TICKS)) continue;
            if (!t->shouldTileTick(w, x, y, z)) continue;
            if (id == BLOCK_GRASS) grassTicks++;
            else if (id == BLOCK_CALM_LAVA) lavaTicks++;
            t->randomTick(w, x, y, z);
            memset(mayTick, -1, sizeof mayTick);
            updates++;
        }
    }
}
