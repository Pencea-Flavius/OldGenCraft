
#include "world/level/storage/chunk_entities.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/dimension.h"
#include "world/level/world.h"
#include "world/level/weather.h"
#include "world/level/storage/chunk_storage.h"
#include "net/net_game.h"
#include "world/level/chunk/chunk_cache.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/levelgen/world_gen.h"
#include "util/prof.h"
#include "world/level/levelgen/Random.h"

#include <stdlib.h>
#include <new>
#include <string.h>

#define WORLDGEN_PROFILE 0
#if WORLDGEN_PROFILE
#include <stdio.h>
#include <time.h>
#endif
#include <math.h>

static int g_meshBuildCursor = 0;
static long long g_worldSeed = 0;

long long worldSeed(void) { return g_worldSeed; }
void worldSetSeed(long long seed) { g_worldSeed = seed; }

int g_skyDarken = 0;

float worldTimeOfDay(long dayTime, float a) {
    int dayStep = (int)(dayTime % TICKS_PER_DAY);
    float td = (dayStep + a) / (float)TICKS_PER_DAY - 0.25f;
    if (td < 0.0f) td += 1.0f;
    if (td > 1.0f) td -= 1.0f;
    float tdo = td;
    td = 1.0f - (cosf(td * 3.14159265f) + 1.0f) * 0.5f;
    return tdo + (td - tdo) / 3.0f;
}

static int calcSkyDarken(const World* w) {

    if (g_dimSplit ? !dimIsLive(DIM_OVERWORLD) : dimHasCeiling()) { g_skyDarkenF = 0.0f; return 0; }
    float td = worldTimeOfDay(w->dayTime, 1.0f);
    float br = 1.0f - (cosf(td * 2.0f * 3.14159265f) * 2.0f + 0.5f);
    if (br < 0.0f) br = 0.0f;
    if (br > 1.0f) br = 1.0f;
    float lit = 1.0f - br;
    lit *= 1.0f - weatherRainLevel(w, 1) * 5.0f / 16.0f;
    lit *= 1.0f - weatherThunderLevel(w, 1) * 5.0f / 16.0f;
    br = 1.0f - lit;
    if (br > 0.80f) br = 0.80f;
    g_skyDarkenF = br * 11.0f;
    return (int)(br * 11.0f);
}

static float s_skyDarkenOutside = 0.0f;
void worldSkyLook() { g_skyDarkenF = dimHasCeiling() ? 0.0f : s_skyDarkenOutside; }
void worldUpdateSkyDarken(World* w) {
    g_skyDarken = calcSkyDarken(w);
    s_skyDarkenOutside = g_skyDarkenF;
    if (g_dimSplit) worldSkyLook();
}

volatile int g_terrainProgress = 0;
volatile bool g_terrainThreadDone = false;

bool worldAllocArrays(World* w) {

    const bool crowd = NET_GUESTS > 1 && g_netWanted;
    worldSetWindow(w, !crowd ? g_windowBits : netGuestsHere() > 1 ? g_windowBits + 1 : 4);
    memset(w->chunks, 0, sizeof(w->chunks));

    chunkStorageShutdown();

    worldGenWritesReset();
    censusReset();

    memset(w->slots, 0, sizeof(w->slots));
    worldSlotsReset(w);

    blockAlloc(w);

    w->cols = w->slotN * w->slotN * 256;
    w->dataCol = new (std::nothrow) unsigned char*[w->cols]();
    w->dataPages = 0;

    bool lightOk = lightAlloc(w);
    w->heightmap = new (std::nothrow) unsigned char[w->cols];
    w->rainHeight = new (std::nothrow) unsigned char[w->cols];
    if (!w->dataCol || !lightOk || !w->heightmap || !w->rainHeight) {

        worldFree(w);
        return false;
    }
    memset(w->heightmap, 0, (size_t)w->cols);
    memset(w->rainHeight, 255, (size_t)w->cols);

    w->time = 0;
    w->dayTime = 0;
    w->rainTime = w->thunderTime = 0;
    w->raining = w->thundering = false;
    w->oRainLevel = w->rainLevel = w->oThunderLevel = w->thunderLevel = 0.0f;
    w->lightningTime = w->lightningBoltTime = 0;
    g_skyDarken = 0;
    g_skyDarkenF = 0.0f;
    w->tickNextTickList.clear();
    w->tickSet.clear();
    worldClearTileEvents();
    w->tickC = 0;
    w->lightQueue.clear();
    lightQueuesReserve(w);
    w->lightReady = false;
    chunkInitBrightRamp();
    g_meshBuildCursor = 0;
    g_seaColumn = 0;
    return true;
}

bool worldInitTerrain(World* w, long long seed, int worldType) {
    g_terrainProgress = 0;
    g_terrainThreadDone = false;
    if (!worldAllocArrays(w)) return false;

    g_worldSeed = seed;
#if WORLDGEN_PROFILE
    clock_t t0 = clock();
#endif

    { ProfScope p(PROF_LGEN); levelSourceFor(worldType).buildTerrain(w, seed); }

    g_terrainProgress = 60;
    { ProfScope p(PROF_LLIGHT); worldInitLightAfterPipeline(w); }
    g_terrainProgress = 90;

    w->lightReady = true;

    g_terrainProgress = 100;
#if WORLDGEN_PROFILE
    printf("[WORLDGEN] noise gen: %d ms\n", (int)((clock() - t0) * 1000 / CLOCKS_PER_SEC));
#endif

    g_meshBuildCursor = 0;
    return true;
}

int worldBuildMeshesStep(World* w, int maxChunks) {

    extern float g_viewDist;
    const float maxD2 = g_viewDist * g_viewDist;
    const int total = w->slotN * w->slotN;

    ProfScope prof(PROF_LMESH);
    int budget = maxChunks;
    while (g_meshBuildCursor < total && budget-- > 0) {
        LevelChunk* lc = &w->slots[g_meshBuildCursor];
        ChunkMesh* c = &w->chunks[g_meshBuildCursor];
        g_meshBuildCursor++;
        if (!lc->resident) continue;
        int ox = lc->x * CHUNK_SX, oz = lc->z * CHUNK_SZ;
        const float mx = ox + CHUNK_SX * 0.5f, mz = oz + CHUNK_SZ * 0.5f;
        const LocalPlayer* p = g_level.nearestPlayer(mx, g_level.player ? g_level.player->y : 0.0f, mz);
        float dx = mx - (p ? p->x : 0.0f), dz = mz - (p ? p->z : 0.0f);

        if (dx * dx + dz * dz <= maxD2) chunkBuildMesh(c, w, ox, oz);
        else chunkInitLazy(c, ox, oz);
    }
    return g_meshBuildCursor;
}

static unsigned char columnTop(World* w, int x, int z, int* outY) {
    for (int y = WORLD_H - 1; y >= 0; y--) {
        unsigned char id = worldBlock(w, x, y, z);
        if (id != BLOCK_AIR) { *outY = y; return id; }
    }
    *outY = 0; return BLOCK_AIR;
}

static bool isValidSpawn(World* w, int x, int z) {

    if (!worldChunkSettled(w, x >> 4, z >> 4)) return false;
    int ty; unsigned char top = columnTop(w, x, z, &ty);
    return isSolidPhys(top) && top != BLOCK_LEAVES;
}

#define SPAWN_SEARCH_CHUNKS 2

static void clampToArea(int cx0, int cz0, int* x, int* z, int step) {
    const int lo = 4, hi = (SPAWN_SEARCH_CHUNKS * 2 + 1) * 16 - 4;
    int ox = (cx0 - SPAWN_SEARCH_CHUNKS) * 16, oz = (cz0 - SPAWN_SEARCH_CHUNKS) * 16;
    if (*x < ox + lo) *x += step;
    if (*x >= ox + hi) *x -= step;
    if (*z < oz + lo) *z += step;
    if (*z >= oz + hi) *z -= step;
}

static bool nearestValidSpawn(World* w, int* x, int* z) {
    const int maxR = w->slotN * 16;
    for (int r = 0; r <= maxR; r += 2)
        for (int dx = -r; dx <= r; dx += 2)
            for (int dz = -r; dz <= r; dz += 2) {
                if (dx != -r && dx != r && dz != -r && dz != r) continue;
                if (isValidSpawn(w, *x + dx, *z + dz)) { *x += dx; *z += dz; return true; }
            }
    return false;
}

static void spawnSearchArea(World* w, int x, int z) {
    worldEnsureArea(w, x >> 4, z >> 4, SPAWN_SEARCH_CHUNKS);
}

void worldValidateSpawn(World* w, int* x, int* y, int* z) {
    if (*y <= 0) *y = 64;

    spawnSearchArea(w, *x, *z);
    const int cx0 = *x >> 4, cz0 = *z >> 4;
    Random random((long)g_worldSeed);
    int xs = *x, zs = *z;
    int guard = 0;
    while (!isValidSpawn(w, xs, zs) && guard++ < 10000) {
        xs += random.nextInt(8) - random.nextInt(8);
        zs += random.nextInt(8) - random.nextInt(8);
        clampToArea(cx0, cz0, &xs, &zs, 8);
    }
    if (!isValidSpawn(w, xs, zs)) nearestValidSpawn(w, &xs, &zs);

    const bool standing = isSolidPhys(worldBlock(w, xs, *y - 2, zs)) &&
                          !isSolidPhys(worldBlock(w, xs, *y - 1, zs)) &&
                          !isSolidPhys(worldBlock(w, xs, *y, zs));
    if (xs != *x || zs != *z || !standing) {
        int ty; columnTop(w, xs, zs, &ty);
        *y = ty + 2;
    }
    *x = xs; *z = zs;
}

void worldFindSpawn(World* w, int* outX, int* outZ, int* outFeetY) {

    if (tutorial::active()) {
        int x, y, z;
        tutorial::spawn(&x, &y, &z);
        spawnSearchArea(w, x, z);
        int feet = gen::genTopSolidBlock(w, x, z);
        *outX = x; *outZ = z; *outFeetY = feet > 0 ? feet : y;
        return;
    }
    Random random((long)g_worldSeed);

    int xSpawn = 0, zSpawn = 0;

    spawnSearchArea(w, xSpawn, zSpawn);
    const int cx0 = xSpawn >> 4, cz0 = zSpawn >> 4;

    int guard = 0;
    while (!isValidSpawn(w, xSpawn, zSpawn) && guard++ < 10000) {
        xSpawn += random.nextInt(32) - random.nextInt(32);
        zSpawn += random.nextInt(32) - random.nextInt(32);
        clampToArea(cx0, cz0, &xSpawn, &zSpawn, 32);
    }

    guard = 0;
    while (!isValidSpawn(w, xSpawn, zSpawn) && guard++ < 10000) {
        xSpawn += random.nextInt(8) - random.nextInt(8);
        zSpawn += random.nextInt(8) - random.nextInt(8);
        clampToArea(cx0, cz0, &xSpawn, &zSpawn, 8);
    }

    if (!isValidSpawn(w, xSpawn, zSpawn)) nearestValidSpawn(w, &xSpawn, &zSpawn);
    int ty; columnTop(w, xSpawn, zSpawn, &ty);

    if (!isValidSpawn(w, xSpawn, zSpawn)) ty = 63;
    *outX = xSpawn; *outZ = zSpawn; *outFeetY = ty + 1;
}

void worldFree(World* w) {

    netFetchAbort(true);
    chunkStorageShutdown();

    worldGenWorkerStop();
    netFetchAbort(false);
    worldGenFree();
    for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) {
        chunkFreeMesh(&w->chunks[i]);

        delete[] w->slots[i].pendingTail;
        w->slots[i].pendingTail = 0; w->slots[i].pendingTailLen = 0; w->slots[i].hadTail = false;
    }
    blockFree(w);
    if (w->dataCol) {

        for (int i = 0; i < w->cols; i++)
            if (w->dataCol[i]) delete[] w->dataCol[i];
        delete[] w->dataCol; w->dataCol = 0; w->dataPages = 0;
    }
    lightFree(w);
    if (w->heightmap) { delete[] w->heightmap; w->heightmap = 0; }
    if (w->rainHeight) { delete[] w->rainHeight; w->rainHeight = 0; }
    w->tickNextTickList.clear();
    w->tickSet.clear();
    worldClearTileEvents();
    w->tickC = 0;
    w->lightQueue.clear();

}
