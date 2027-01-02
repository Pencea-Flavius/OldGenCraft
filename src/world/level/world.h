
#ifndef MCPSP_WORLD_WORLD_H
#define MCPSP_WORLD_WORLD_H

#ifndef TILE_MAX_BOXES
#define TILE_MAX_BOXES 5
#endif

#include <new>
#include "world/level/dimension.h"
#include "world/level/local_players.h"
#include "world/level/levelgen/level_source.h"

#include "world/level/chunk/chunk.h"
#include "world/level/tile/material.h"
#include <stdlib.h>
#include <string.h>
#include <vector>
#include <algorithm>
#include <unordered_set>
#include <unordered_map>

struct TickNextTickData {
    int x, y, z;
    unsigned char tileId;
    long delay;
    unsigned int c;
    bool operator==(const TickNextTickData& t) const {
        return x == t.x && y == t.y && z == t.z && tileId == t.tileId;
    }
};

struct TickLater {
    bool operator()(const TickNextTickData& a, const TickNextTickData& b) const {
        return a.delay != b.delay ? a.delay > b.delay : (int)(a.c - b.c) > 0;
    }
};

#if defined(PLATFORM_PC)
#define WORLD_CHUNKS_X 32
#define WORLD_CHUNKS_Z 32
#else
#define WORLD_CHUNKS_X 16
#define WORLD_CHUNKS_Z 16
#endif
#define WORLD_W (WORLD_CHUNKS_X * CHUNK_SX)
#define WORLD_H CHUNK_SY
#define WORLD_D (WORLD_CHUNKS_Z * CHUNK_SZ)

#define WORLD_VIEW_DIST 64.0f

extern int g_windowBits;

static inline float worldViewMax() {
    return (float)((((1 << g_windowBits) - 1) / 2 - 1) * 16);
}

#ifndef WORLD_SIZE_CHUNKS
#define WORLD_SIZE_CHUNKS 54
#endif

inline int g_worldChunks = WORLD_SIZE_CHUNKS;

static inline int dimSizeChunks(int dim) {
#if WORLD_SIZE_CHUNKS
    return dim == DIM_NETHER ? (WORLD_SIZE_CHUNKS + HELL_SCALE - 1) / HELL_SCALE : dim == DIM_END ? END_LEVEL_WIDTH : WORLD_SIZE_CHUNKS;
#else
    (void)dim; return 0;
#endif
}
#define WORLD_MIN_CHUNK (-(g_worldChunks / 2))
#define WORLD_MAX_CHUNK (g_worldChunks + WORLD_MIN_CHUNK)
#define WORLD_MIN_BLOCK (WORLD_MIN_CHUNK * CHUNK_SX)
#define WORLD_MAX_BLOCK (WORLD_MAX_CHUNK * CHUNK_SX)

struct WorldBox { int x0, x1, z0, z1; };
static inline WorldBox worldBoxAt(int x) {
#if MAX_LOCAL_PLAYERS > 1
    if (__builtin_expect(g_dimSplit, 0)) {
        const int dim = dimAtX(x), n = dimSizeChunks(dim), lo = -(n / 2) * 16, at = dimShiftX(dim);
        return { at + lo, at + lo + n * 16, lo, lo + n * 16 };
    }
#endif
    (void)x;
    return { WORLD_MIN_BLOCK, WORLD_MAX_BLOCK, WORLD_MIN_BLOCK, WORLD_MAX_BLOCK };
}

static inline bool worldAtEdge(int x, int z) {
    const WorldBox in = worldBoxAt(x);
    return x <= in.x0 || z <= in.z0 || x >= in.x1 - 1 || z >= in.z1 - 1;
}

static inline bool worldChunkInBounds(int cx, int cz) {
#if WORLD_SIZE_CHUNKS
#if MAX_LOCAL_PLAYERS > 1
    if (__builtin_expect(g_dimSplit, 0)) {
        const int dim = dimAtX(cx * 16), n = dimSizeChunks(dim), lo = -(n / 2);
        cx -= dimShiftX(dim) >> 4;
        return cx >= lo && cz >= lo && cx < n + lo && cz < n + lo;
    }
#endif
    return cx >= WORLD_MIN_CHUNK && cz >= WORLD_MIN_CHUNK &&
           cx < WORLD_MAX_CHUNK && cz < WORLD_MAX_CHUNK;
#else
    (void)cx; (void)cz; return true;
#endif
}

#define LP_PAGE       128
#define LP_BLK_PAGES  256
#define LP_MAX_BLKS   256
#define LP_ALL0   0xFFFEu
#define LP_ALL15  0xFFFFu
#define LP_SENT   0xFFFEu

#define BS_SECTIONS   (WORLD_CHUNKS_X * WORLD_CHUNKS_Z * N_SECTIONS)
#define BS_CELLS      (16 * 16 * SECTION_SY)
#define BS_PAL_PAGE   (BS_CELLS / 2)
#define BS_PAL_MAX    16

struct BlockSection {
    unsigned char* page;
    unsigned char  pal[BS_PAL_MAX];
    unsigned char  palN;
    unsigned char  uniform;
};

struct LevelChunk {
    int  x, z;
    bool resident;

    bool unsaved;

    bool terrainPopulated;

    volatile bool generating;

    unsigned char stage;

    unsigned char* pendingTail;
    int pendingTailLen;
    bool hadTail;
    bool isAt(int cx, int cz) const { return resident && x == cx && z == cz; }
};

struct World {

    int slotBits;
    int slotMask;
    int slotN;
#if MAX_LOCAL_PLAYERS > 1

    int twoWay, twoStep;
#if NET_GUESTS > 1
    int ways;
#else
    enum { ways = 2 };
#endif
    int slotShift;
#endif

    BlockSection bsec[BS_SECTIONS];
    int blockPages;
    unsigned int blockPageBytes;

    unsigned char** dataCol;

    int cols;
    int dataPages;

    unsigned short* lightIdx;
    unsigned char*  lightPool[LP_MAX_BLKS];
    int             lightBlocksUsed;
    int             lightPagesUsed;
    int             lightPagesAlloced;
    unsigned short  lightFreeHead;
    unsigned int    lightOomDrops;
    unsigned char* heightmap;

    unsigned char biomes[WORLD_CHUNKS_X * WORLD_CHUNKS_Z * 256];
    ChunkMesh chunks[WORLD_CHUNKS_X * WORLD_CHUNKS_Z];

    LevelChunk slots[WORLD_CHUNKS_X * WORLD_CHUNKS_Z];

    long time;

    long dayTime;

    int rainTime, thunderTime;
    bool raining, thundering;
    float oRainLevel, rainLevel, oThunderLevel, thunderLevel;
    int lightningTime;
    int lightningBoltTime;

    unsigned char* rainHeight;
    std::vector<TickNextTickData> tickNextTickList;
    unsigned int tickC;

    std::unordered_set<unsigned int> tickSet;

    std::vector<unsigned int> lightQueue;
    bool lightReady;

    bool simTick;

};

extern volatile int g_terrainProgress;
extern volatile bool g_terrainThreadDone;

bool worldInitTerrain(World* w, long long seed, int worldType = WORLD_TYPE_OLD);

long long worldSeed(void);

void worldSetSeed(long long seed);

bool worldAllocArrays(World* w);

int worldBuildMeshesStep(World* w, int maxChunks);

void worldFindSpawn(World* w, int* outX, int* outZ, int* outFeetY);

void worldValidateSpawn(World* w, int* x, int* y, int* z);

void worldFree(World* w);

#ifndef WORLD_SLOT_BITS
#define WORLD_SLOT_BITS 4
#endif
static inline void worldSetWindow(World* w, int slotBits) {
    w->slotBits = slotBits;
    w->slotN    = 1 << slotBits;
    w->slotMask = w->slotN - 1;
#if MAX_LOCAL_PLAYERS > 1
    w->slotShift = slotBits;
    w->twoWay = 0;
    w->twoStep = slotBits >= 4 ? 11 : 5;
#if NET_GUESTS > 1
    w->ways = slotBits >= 5 ? 8 : 2;
#endif
#endif
}
#if MAX_LOCAL_PLAYERS > 1
__attribute__((noinline)) inline int worldSlotOfTwo(const World* w, int cx, int cz) {
    const int i = ((cx + cz * w->twoStep) & (w->twoWay - 1)) * w->ways;
#if NET_GUESTS > 1
    for (int k = 0; k < w->ways - 1; k++) if (w->slots[i + k].isAt(cx, cz)) return i + k;
    return i + w->ways - 1;
#else
    return w->slots[i].isAt(cx, cz) ? i : i | 1;
#endif
}
#endif
static inline int worldSlotIndex(const World* w, int cx, int cz) {
    const int bits = w->slotBits;
#if MAX_LOCAL_PLAYERS > 1
    if (__builtin_expect(bits < 0, 0)) return worldSlotOfTwo(w, cx, cz);
#endif
    return ((cz & w->slotMask) << bits) | (cx & w->slotMask);
}

static inline int worldSlotPlain(const World* w, int x, int z) {
#if MAX_LOCAL_PLAYERS > 1
    return (((z >> 4) & w->slotMask) << w->slotShift) | ((x >> 4) & w->slotMask);
#else
    return worldSlotIndex(w, x >> 4, z >> 4);
#endif
}

static inline int worldSlotElsewhere(const World* w, int x, int z) {
#if MAX_LOCAL_PLAYERS > 1
    if (w->twoWay) { const int i = worldSlotOfTwo(w, x >> 4, z >> 4); if (w->slots[i].isAt(x >> 4, z >> 4)) return i; }
#endif
    (void)w; (void)x; (void)z;
    return -1;
}
static inline LevelChunk* worldSlot(World* w, int cx, int cz) {
    return &w->slots[worldSlotIndex(w, cx, cz)];
}
static inline const LevelChunk* worldSlot(const World* w, int cx, int cz) {
    return &w->slots[worldSlotIndex(w, cx, cz)];
}

static inline bool worldChunkReady(const World* w, int cx, int cz) {
    return worldSlot(w, cx, cz)->isAt(cx, cz);
}

static inline bool worldChunkSettled(const World* w, int cx, int cz) {
    const LevelChunk* c = worldSlot(w, cx, cz);
    return c->isAt(cx, cz) && !c->generating;
}

static inline bool worldSlotBusy(const LevelChunk* c) { return c->generating || c->stage != 0; }

static inline bool worldNeighbourSettled(const World* w, int cx, int cz) {

    if (!worldChunkInBounds(cx, cz)) return true;
    const LevelChunk* c = worldSlot(w, cx, cz);
    return c->isAt(cx, cz) && !c->generating;
}
static inline bool worldChunkMeshable(const World* w, int cx, int cz) {
    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++)
            if ((dx || dz) && !worldNeighbourSettled(w, cx + dx, cz + dz)) return false;

    for (int dz = -1; dz <= 1; dz++)
        for (int dx = -1; dx <= 1; dx++)
            if ((dx || dz) && worldChunkInBounds(cx + dx, cz + dz) &&
                worldSlot(w, cx + dx, cz + dz)->stage != 0) return false;
    return true;
}
static inline bool worldReady(const World* w, int x, int z) {
    return worldChunkReady(w, x >> 4, z >> 4);
}

static inline bool worldFitsInWindow(const World* w) {
#if WORLD_SIZE_CHUNKS

    return g_worldChunks <= w->slotN && g_worldChunks <= (1 << g_windowBits) && !g_dimSplit;
#else
    (void)w; return false;
#endif
}

static inline void worldSlotsReset(World* w) {
    for (int i = 0; i < w->slotN * w->slotN; i++) {
        LevelChunk* c = &w->slots[i];
        c->x = c->z = 0;
        c->resident = false; c->unsaved = false; c->terrainPopulated = false;
        c->generating = false; c->stage = 0;
    }
}
static inline void worldResidentAtOrigin(World* w) {
    for (int cz = 0; cz < w->slotN; cz++)
        for (int cx = 0; cx < w->slotN; cx++) {
            LevelChunk* c = &w->slots[worldSlotIndex(w, cx, cz)];
            c->x = cx; c->z = cz; c->resident = true; c->unsaved = false;

            c->terrainPopulated = false; c->generating = false; c->stage = 0;
        }
}

static inline void worldWindowOrigin(const World* w, int* ox, int* oz) {
    *ox = w->slots[0].x * 16;
    *oz = w->slots[0].z * 16;
}

static inline int worldColumn(const World* w, int x, int z) {
    return (worldSlotIndex(w, x >> 4, z >> 4) << 8) | ((x & 15) << 4) | (z & 15);
}
static inline int worldBiomeAt(const World* w, int x, int z) { return w->biomes[worldColumn(w, x, z)]; }
static inline void worldBiomeSet(World* w, int x, int z, int b) { w->biomes[worldColumn(w, x, z)] = (unsigned char)b; }
static inline int worldIndex(const World* w, int x, int y, int z) {
    return worldColumn(w, x, z) * WORLD_H + y;
}

static inline unsigned int tickKey(const World* w, int x, int y, int z, unsigned char id) {
    return (unsigned int)worldIndex(w, x, y, z) | ((unsigned int)id << 24);
}

static inline int bsSection(const World* w, int x, int y, int z) {
    return (worldSlotIndex(w, x >> 4, z >> 4) * N_SECTIONS) + (y >> 4);
}
static inline int bsOffset(int x, int y, int z) {
    return (((x & 15) * 16 + (z & 15)) * SECTION_SY) + (y & (SECTION_SY - 1));
}

static inline ChunkMesh* worldMesh(World* w, int cx, int cz) {
    return &w->chunks[worldSlotIndex(w, cx, cz)];
}
static inline const ChunkMesh* worldMesh(const World* w, int cx, int cz) {
    return &w->chunks[worldSlotIndex(w, cx, cz)];
}

extern const unsigned char* g_edgeColumn;
extern int g_edgeSkyFromY;

extern const unsigned char* g_seaColumn;
extern int g_remeshAll;

extern void (*g_onEdgeBlockChanged)(int x, int y, int z);

static inline bool edgeColumnTopRotates(const unsigned char* col) {
    for (int y = WORLD_H - 1; y >= 0; y--)
        if (col[y] != BLOCK_AIR) return (rotFaceMask(col[y]) >> 1) & 1;
    return false;
}

static inline bool worldReadsSea(int x, int z) {
    return g_edgeColumn && !worldChunkInBounds(x >> 4, z >> 4) && !(g_dimSplit && dimHasCeilingAt(x));
}

static inline bool edgeSectionVisible(const unsigned char* col, int si) {
    for (int y = si * SECTION_SY; y < (si + 1) * SECTION_SY; y++) {
        if (col[y] == BLOCK_AIR) continue;
        const unsigned char up = (y + 1 < WORLD_H) ? col[y + 1] : (unsigned char)BLOCK_AIR;
        if (up == BLOCK_AIR || isWaterId(up)) return true;
    }
    return false;
}

__attribute__((noinline)) unsigned char worldBlockUnloaded(const World* w, int x, int y, int z);

__attribute__((always_inline)) static inline unsigned char worldBlockIn(const World* w, int slot, int x, int y, int z) {
    const BlockSection* s = &w->bsec[slot * N_SECTIONS + (y >> 4)];
    if (!s->page) return s->uniform;
    int off = bsOffset(x, y, z);
    if (!s->palN) return s->page[off];
    return s->pal[(s->page[off >> 1] >> ((off & 1) << 2)) & 0x0F];
}
static inline unsigned char worldBlock(const World* w, int x, int y, int z) {
    if (y < 0 || y >= WORLD_H) return BLOCK_AIR;
    const int i = worldSlotPlain(w, x, z);
    if (__builtin_expect(!w->slots[i].isAt(x >> 4, z >> 4), 0))
        return worldBlockUnloaded(w, x, y, z);
    return worldBlockIn(w, i, x, y, z);
}

void blockAlloc(World* w);
void blockFree(World* w);

bool blockPut(World* w, int x, int y, int z, unsigned char id);

void blockColumnGet(const World* w, int x, int z, unsigned char* out128);

void blockSpanGet(const World* w, int x, int y, int z, int n, unsigned char* out);

bool blockSectionMayHold(const World* w, int x, int y, int z, const bool* want);
void blockColumnPut(World* w, int x, int z, const unsigned char* in128);
unsigned int blockBytes(const World* w);

void blockStats(const World* w, int* uniform, int* paletted, int* raw);

void blockSlotRecycle(World* w, int slotIdx);

bool blockSectionUniform(const World* w, int x, int y, int z, unsigned char* out);

bool isTopSolidBlocking(World* w, int x, int y, int z);

extern unsigned int g_blockOomDrops;

#define WORLD_DATA_PAGE (WORLD_H / 2)

static inline unsigned int worldDataBytes(const World* w) {
    return (unsigned int)w->cols * sizeof(unsigned char*)
         + (unsigned int)w->dataPages * WORLD_DATA_PAGE;
}
unsigned int lightBytes(const World* w);
static inline unsigned int worldMemBytes(const World* w) {
    return blockBytes(w)
         + (unsigned int)w->cols * 2
         + worldDataBytes(w)
         + lightBytes(w);
}

static inline unsigned char worldData(const World* w, int x, int y, int z) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return 0;
    const unsigned char* pg = w->dataCol[worldColumn(w, x, z)];
    if (!pg) return 0;
    return (y & 1) ? (unsigned char)(pg[y >> 1] >> 4)
                   : (unsigned char)(pg[y >> 1] & 0x0F);
}

static inline void worldDataPut(World* w, int i, unsigned char v) {
    unsigned char* pg = w->dataCol[i / WORLD_H];
    if (!pg) {

        if (!(v & 0x0F)) return;
        pg = new (std::nothrow) unsigned char[WORLD_DATA_PAGE]();
        if (!pg) return;
        w->dataPages++;

        w->dataCol[i / WORLD_H] = pg;
    }
    int y = i % WORLD_H;
    unsigned char& b = pg[y >> 1];
    b = (y & 1) ? (unsigned char)((b & 0x0F) | (unsigned char)((v & 0x0F) << 4))
                : (unsigned char)((b & 0xF0) | (v & 0x0F));
}

static inline void worldDataColumnPut(World* w, int x, int z, const unsigned char* src) {
    int col = worldColumn(w, x, z);
    unsigned char* pg = w->dataCol[col];
    if (!pg) {
        int i = 0;
        while (i < WORLD_DATA_PAGE && !src[i]) i++;
        if (i == WORLD_DATA_PAGE) return;
        pg = new (std::nothrow) unsigned char[WORLD_DATA_PAGE]();
        if (!pg) return;
        w->dataPages++;
        w->dataCol[col] = pg;
    }
    memcpy(pg, src, WORLD_DATA_PAGE);
}

static inline void worldDataColumnGet(const World* w, int x, int z, unsigned char* dst) {
    const unsigned char* pg = w->dataCol[worldColumn(w, x, z)];
    if (pg) memcpy(dst, pg, WORLD_DATA_PAGE);
    else    memset(dst, 0, WORLD_DATA_PAGE);
}

bool worldSetBlockAndData(World* w, int x, int y, int z, unsigned char id, unsigned char data);
void worldSetData(World* w, int x, int y, int z, unsigned char data);

void worldSetDataNoUpdate(World* w, int x, int y, int z, unsigned char data);

void worldMarkDirty(World* w, int x, int y, int z);

extern void (*g_blockShapeEditHook)(int x, int y, int z);

void worldDrainPlayerEdits(World* w, int maxSections);

extern int g_meshSecLo, g_meshSecHi;

int worldEditQueueDepth();

int worldEditQueueFront(int field);

void worldEditQueueDropSlot(int slotIdx);

void worldRebuildAroundNow(World* w, int x, int y, int z);

void worldRebuildRegionNow(World* w, int x0, int y0, int z0, int x1, int y1, int z1,
                           bool together = true, bool margin = true);

bool chunkMeshAsyncBuilding(const ChunkMesh* c, int si);
static inline bool worldSectionDirtyAt(const World* w, int x, int y, int z) {
    if (y < 0 || y >= WORLD_H || !worldChunkReady(w, x >> 4, z >> 4)) return false;
    const ChunkMesh* m = worldMesh(w, x >> 4, z >> 4);
    const int si = y / SECTION_SY;
    return m->sec[si].dirty || chunkMeshAsyncBuilding(m, si);
}

void lightOnBlockChanged(World* w, int x, int y, int z);
extern bool g_genLitCapture;
void worldGenWroteLit(World* w, int x, int y, int z);

static inline int lightPlaneIdx(const World* w, int layer, int x, int y, int z) {
    return (((worldSlotIndex(w, x >> 4, z >> 4) << 7) | y) << 1) | layer;
}

static inline int lightPlaneSlot0(const World* w, int layer, int cx, int cz) {
    return ((worldSlotIndex(w, cx, cz) << 7) << 1) | layer;
}
static inline unsigned char* lightPage(const World* w, unsigned int id) {
    return w->lightPool[id >> 8] + ((id & (LP_BLK_PAGES - 1)) << 7);
}

static inline int lightPi(int x, int z) { return ((x & 15) << 4) | (z & 15); }

unsigned int lightPagePromote(World* w, int idxSlot, unsigned char prefill);

static inline int lightLayerGetAt(const World* w, int plane, int pi) {
    unsigned int id = w->lightIdx[plane];
    if (id >= LP_SENT) return (int)(id & 1) * 15;
    return (lightPage(w, id)[pi >> 1] >> ((pi & 1) * 4)) & 15;
}
static inline int lightLayerGet(const World* w, int layer, int x, int y, int z) {
    return lightLayerGetAt(w, lightPlaneIdx(w, layer, x, y, z), lightPi(x, z));
}
__attribute__((always_inline)) static inline int lightLayerGetIn(const World* w, int slot, int layer, int x, int y, int z) {
    return lightLayerGetAt(w, (((slot << 7) | y) << 1) | layer, lightPi(x, z));
}
static inline void lightLayerSetAt(World* w, int slot, int pi, int v) {
    unsigned int id = w->lightIdx[slot];
    if (id >= LP_SENT) {
        if (v == (int)(id & 1) * 15) return;
        id = lightPagePromote(w, slot, (unsigned char)((id & 1) ? 0xFF : 0x00));
        if (id >= LP_SENT) return;
    }
    unsigned char* p = lightPage(w, id);
    unsigned char& b = p[pi >> 1];
    b = (pi & 1) ? (unsigned char)((b & 0x0F) | (v << 4))
                 : (unsigned char)((b & 0xF0) | v);
}
static inline void lightLayerSet(World* w, int layer, int x, int y, int z, int v) {
    lightLayerSetAt(w, lightPlaneIdx(w, layer, x, y, z), lightPi(x, z), v);
}

static inline bool lightPlaneAllDark(const World* w, int layer, int x, int y, int z) {
    return w->lightIdx[lightPlaneIdx(w, layer, x, y, z)] == LP_ALL0;
}

static inline int lightSkyGet(const World* w, int x, int y, int z) {
    if (y >= WORLD_H) return dimHasCeilingAt(x) ? 0 : 15;
    if (y < 0) return 0;
    if (!worldReady(w, x, z)) return worldReadsSea(x, z) ? (y >= g_edgeSkyFromY ? 15 : 2) : 0;
    return lightLayerGet(w, 0, x, y, z);
}
static inline int lightBlockGet(const World* w, int x, int y, int z) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return 0;
    return lightLayerGet(w, 1, x, y, z);
}
static inline void lightSkySet(World* w, int x, int y, int z, int v) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return;
    lightLayerSet(w, 0, x, y, z, v);
}
static inline void lightBlockSet(World* w, int x, int y, int z, int v) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return;
    lightLayerSet(w, 1, x, y, z, v);
}

#define TICKS_PER_DAY 24000

extern int g_skyDarken;

float worldTimeOfDay(long dayTime, float a);

void worldUpdateSkyDarken(World* w);
void worldSkyLook();

static inline bool worldIsDay() { return g_skyDarken < 4; }

__attribute__((noinline)) int lightKeyUnloaded(const World* w, int x, int y, int z);

static inline int lightRawAtNoProp(const World* w, int x, int y, int z) {

    if (y >= WORLD_H + 8) return 15;

    if (y >= WORLD_H) { int s = 15 - g_skyDarken; return s < 0 ? 0 : s; }
    if (y < 0) return 0;
    const int i = worldSlotPlain(w, x, z);
    if (__builtin_expect(!w->slots[i].isAt(x >> 4, z >> 4), 0)) {
        const int k = lightKeyUnloaded(w, x, y, z), s = (k >> 4) - g_skyDarken;
        return s > (k & 15) ? s : k & 15;
    }

    int s = lightLayerGetIn(w, i, 0, x, y, z) - g_skyDarken, b = lightLayerGetIn(w, i, 1, x, y, z);
    if (s < 0) s = 0;
    return s > b ? s : b;
}

static inline int lightDaytimeRawAt(const World* w, int x, int y, int z) {
    if (y < 0) return 0;
    if (y >= WORLD_H || !worldReady(w, x, z)) return dimHasCeilingAt(x) ? 0 : 15;
    int s = lightLayerGet(w, 0, x, y, z), b = lightLayerGet(w, 1, x, y, z);
    return s > b ? s : b;
}

static inline int lightRawAt(const World* w, int x, int y, int z) {
    unsigned char id = worldBlock(w, x, y, z);
    if (isSlab(id) || id == BLOCK_FARMLAND || isStairs(id)) {
        int br = lightRawAtNoProp(w, x, y + 1, z);
        int b1 = lightRawAtNoProp(w, x + 1, y, z); if (b1 > br) br = b1;
        int b2 = lightRawAtNoProp(w, x - 1, y, z); if (b2 > br) br = b2;
        int b3 = lightRawAtNoProp(w, x, y, z + 1); if (b3 > br) br = b3;
        int b4 = lightRawAtNoProp(w, x, y, z - 1); if (b4 > br) br = b4;
        return br;
    }
    return lightRawAtNoProp(w, x, y, z);
}

static inline int lightKeyAtNoProp(const World* w, int x, int y, int z) {

    if (y >= WORLD_H + 8) return LIGHT_KEY_LIT;
    if (y >= WORLD_H) return 15 << 4;
    if (y < 0) return 0;
    const int i = worldSlotPlain(w, x, z);
    if (__builtin_expect(!w->slots[i].isAt(x >> 4, z >> 4), 0)) return lightKeyUnloaded(w, x, y, z);
    return (lightLayerGetIn(w, i, 0, x, y, z) << 4) | lightLayerGetIn(w, i, 1, x, y, z);
}

static inline int lightKeyAtId(const World* w, unsigned char id, int x, int y, int z) {
    if (isSlab(id) || id == BLOCK_FARMLAND || isStairs(id)) {
        static const signed char d[5][3] = { {0,1,0}, {1,0,0}, {-1,0,0}, {0,0,1}, {0,0,-1} };
        int s = 0, b = 0;
        for (int i = 0; i < 5; i++) {
            const int k = lightKeyAtNoProp(w, x + d[i][0], y + d[i][1], z + d[i][2]);
            if (k == LIGHT_KEY_LIT) return k;
            if ((k >> 4) > s) s = k >> 4;
            if ((k & 15) > b) b = k & 15;
        }
        return (s << 4) | b;
    }
    return lightKeyAtNoProp(w, x, y, z);
}
static inline int lightKeyAt(const World* w, int x, int y, int z) {
    return lightKeyAtId(w, worldBlock(w, x, y, z), x, y, z);
}

static inline unsigned int lightColorAt(const World* w, int x, int y, int z, float floorMin = 0.0f) {
    return lightKeyRGB(lightKeyAt(w, x, y, z), floorMin);
}

static inline int lightSample(const World* w, const unsigned char* lc, unsigned char* cache, int i, int x, int y, int z);
static inline bool translucentSample(const World* w, const unsigned char* cache, int i, int x, int y, int z);

static inline int lightLazy(const World* w, const unsigned char* lc, unsigned char* cache, int i, int x, int y, int z) {
    int v = cache[i];
    if (v != 0xFF) return v;
    v = lc ? lightKeyAtId(w, lc[i], x, y, z) : lightKeyAt(w, x, y, z);
    cache[i] = (unsigned char)v;
    return v;
}

extern bool g_smoothLighting;

static inline int lightKeyAvg4(int k0, int k1, int k2, int k3) {
    if ((k0 & k1 & k2 & k3) == LIGHT_KEY_LIT) return LIGHT_KEY_LIT;
    const int s = ((k0 >> 4) + (k1 >> 4) + (k2 >> 4) + (k3 >> 4) + 2) >> 2;
    const int b = ((k0 & 15) + (k1 & 15) + (k2 & 15) + (k3 & 15) + 2) >> 2;
    return (s << 4) | b;
}

static inline unsigned char aoShadeOf(unsigned char id) {
    static unsigned char s_tab[256];
    static bool s_built = false;
    if (!s_built) {
        for (int i = 0; i < 256; i++) {
            const Tile* t = Tile::tiles[i];
            s_tab[i] = (t && t->cube && t->material && t->material->blocksMotion()) ? 51 : 255;
        }
        s_built = true;
    }
    return s_tab[id];
}
static inline void smoothFaceLight(const World* w, const unsigned char* lc,
                                   unsigned char* llc, int nbi, int nx, int ny, int nz,
                                   int f, unsigned char br[2][2], const int* own = 0,
                                   unsigned char (*ao)[2] = 0) {

    static const int kAxisStride[3] = { 18 * 18, 1, 18 };
    const int a  = f >> 1;
    const int a1 = (a + 1) % 3, a2 = (a + 2) % 3;
    const int s1 = kAxisStride[a1], s2 = kAxisStride[a2];
    const int p0[3] = { nx, ny, nz };

    const int* lp = own ? own : p0;
    int midRaw;
    if (own && isOpaque(worldBlock(w, nx, ny, nz))) midRaw = lightKeyAt(w, own[0], own[1], own[2]);
    else                                            midRaw = lightSample(w, lc, llc, nbi, nx, ny, nz);
    const int mid = midRaw;
    if (!g_smoothLighting) {
        br[0][0] = br[0][1] = br[1][0] = br[1][1] = mid;

        if (ao) ao[0][0] = ao[0][1] = ao[1][0] = ao[1][1] = 255;
        return;
    }

    auto idAt = [&](int i, int x, int y, int z) -> unsigned char {
        return (lc && !own) ? lc[i] : worldBlock(w, x, y, z);
    };
    const int midShade = ao ? aoShadeOf(lc ? lc[nbi] : worldBlock(w, nx, ny, nz)) : 255;

    int   ei[2], ej[2];
    int   ep1[2][3], ep2[2][3];
    int   eb1[2], eb2[2];
    bool  et1[2], et2[2];
    int   ea1[2], ea2[2];
    for (int i = 0; i < 2; i++) {
        const int d1 = i ? 1 : -1;
        ei[i] = nbi + d1 * s1;
        ep1[i][0] = lp[0]; ep1[i][1] = lp[1]; ep1[i][2] = lp[2]; ep1[i][a1] += d1;
        eb1[i] = lightSample(w, lc, llc, ei[i], ep1[i][0], ep1[i][1], ep1[i][2]);
        ea1[i] = ao ? aoShadeOf(idAt(ei[i], ep1[i][0], ep1[i][1], ep1[i][2])) : 255;
        int t1[3] = { p0[0], p0[1], p0[2] }; t1[a1] += d1;
        et1[i] = translucentSample(w, lc, ei[i], t1[0], t1[1], t1[2]);
    }
    for (int j = 0; j < 2; j++) {
        const int d2 = j ? 1 : -1;
        ej[j] = nbi + d2 * s2;
        ep2[j][0] = lp[0]; ep2[j][1] = lp[1]; ep2[j][2] = lp[2]; ep2[j][a2] += d2;
        eb2[j] = lightSample(w, lc, llc, ej[j], ep2[j][0], ep2[j][1], ep2[j][2]);
        ea2[j] = ao ? aoShadeOf(idAt(ej[j], ep2[j][0], ep2[j][1], ep2[j][2])) : 255;
        int t2[3] = { p0[0], p0[1], p0[2] }; t2[a2] += d2;
        et2[j] = translucentSample(w, lc, ej[j], t2[0], t2[1], t2[2]);
    }
    for (int i = 0; i < 2; i++)
    for (int j = 0; j < 2; j++) {
        const int d2 = j ? 1 : -1;
        const int i1 = ei[i];
        const int* p1 = ep1[i];
        const int b1 = eb1[i], b2 = eb2[j];

        int bc = (a == 2) ? b1 : b2;
        int bcShade = (a == 2) ? ea1[i] : ea2[j];

        if (et1[i] || et2[j]) {
            int pd[3] = { p1[0], p1[1], p1[2] }; pd[a2] += d2;
            bc = lightSample(w, lc, llc, i1 + d2 * s2, pd[0], pd[1], pd[2]);
            if (ao) bcShade = aoShadeOf(idAt(i1 + d2 * s2, pd[0], pd[1], pd[2]));
        }

        const int e1 = b1 ? b1 : mid, e2 = b2 ? b2 : mid, ec = bc ? bc : mid;
        br[i][j] = (unsigned char)lightKeyAvg4(mid, e1, e2, ec);

        if (ao) ao[i][j] = (unsigned char)((midShade + ea1[i] + ea2[j] + bcShade + 2) >> 2);
    }
}

static inline int lightSample(const World* w, const unsigned char* lc, unsigned char* cache, int i, int x, int y, int z) {
    return cache ? lightLazy(w, lc, cache, i, x, y, z) : lightKeyAt(w, x, y, z);
}
static inline bool translucentSample(const World* w, const unsigned char* cache, int i, int x, int y, int z) {
    unsigned char id = cache ? cache[i] : worldBlock(w, x, y, z);

    return !Tile::tiles[id]->blocksLight;
}

static inline void smoothFaceLightAt(const World* w, int nx, int ny, int nz,
                                     int f, unsigned char br[2][2]) {
    smoothFaceLight(w, 0, 0, 0, nx, ny, nz, f, br);
}

static inline unsigned int brightColorF(float b) {
    int c = (int)(b * 255.0f + 0.5f);
    if (c > 255) c = 255;
    if (c < 0) c = 0;
    return 0xFF000000u | ((unsigned)c << 16) | ((unsigned)c << 8) | (unsigned)c;
}

static inline bool worldCanSeeSky(const World* w, int x, int y, int z) {
    if (y >= WORLD_H) return true;
    if (y < 0 || !worldReady(w, x, z)) return false;
    return y >= w->heightmap[worldColumn(w, x, z)];
}

void worldInitLight(World* w);

void worldInitLightAfterPipeline(World* w);

void worldInitChunkLight(World* w, int cx, int cz);
void worldRecalcChunkHeightmap(World* w, int cx, int cz);

void worldScheduleChunkTicks(World* w, int cx, int cz);
void worldRecalcHeightmap(World* w);
void worldUpdateLights(World* w);
void worldMarkAllDirty(World* w);
void worldAddBlockLight(World* w, int x, int y, int z);
void worldRemoveBlockLight(World* w, int x, int y, int z);

void lightQueuesReserve(World* w);

bool         lightAlloc(World* w);
void         lightFree(World* w);
void         lightReserve(World* w, void* (*ask)(size_t));
void         lightClearAll(World* w);
unsigned int lightBytes(const World* w);

void         lightCompactStep(World* w);
void         lightCompactAll(World* w);

void         lightSlotRelease(World* w, int slotIdx);
void         lightChunkClearBlock(World* w, int cx, int cz);

void         lightInitSkyFromHeightmap(World* w);

void         lightInitSkyChunk(World* w, int cx, int cz);

void         lightChunkSnapshot(const World* w, int cx, int cz);
void         lightChunkForEachChanged(World* w, int cx, int cz, void (*fn)(World*, int, int, int));
int          lightChunkSnapshotGet(int layer, int lx, int y, int lz);

bool lightChunkPlaneSame(const World* w, int cx, int cz, int layer, int y);

void         lightLoadChunk(World* w, int cx, int cz,
                            const unsigned char* skyNib, const unsigned char* blockNib);

void worldScheduleTick(World* w, int x, int y, int z, unsigned char id, int tickDelay);
void worldTick(World* w);
void worldTickShown(World* w);
void worldRunTileEvents(World* w);
void worldClearTileEvents();
void worldUpdateNeighbors(World* w, int x, int y, int z, unsigned char id);

void liquidFlow(const World* w, int x, int y, int z, unsigned char id,
                float* fx, float* fy, float* fz);

bool liquidStopsWater(unsigned char id);

void worldNotifyNeighborsChanged(World* w, int x, int y, int z);

bool worldSetTileUpdate(World* w, int x, int y, int z, unsigned char id, unsigned char data);

class Entity;

void worldExplode(World* w, float x, float y, float z, float r, bool inWater = false, bool fire = false,
                  Entity* source = 0, bool destroyBlocks = true);
extern Entity* g_explosionSource;

void worldPrimeTnt(World* w, int x, int y, int z, int fuseTicks, bool playFuse = true);

void tntSpawnPrimed(World* w, int x, int y, int z, int fuseTicks, bool playFuse = true);

bool tileMayPlace(World* w, unsigned char id, int x, int y, int z, int face, int data = -1);

bool tileUnobstructedAt(World* w, unsigned char id, int x, int y, int z);
void tileNeighborChanged(World* w, int x, int y, int z, int type);

void worldUpdateNeighborsAt(World* w, int x, int y, int z, int type);

void worldNeighborChanged(World* w, int x, int y, int z, int type);
bool worldGetDirectSignal(World* w, int x, int y, int z, int dir);
bool worldHasDirectSignal(World* w, int x, int y, int z);
bool worldGetSignal(World* w, int x, int y, int z, int dir);
bool worldHasNeighborSignal(World* w, int x, int y, int z);
void tileRandomTick(World* w);

void leafFlagNeighbors(World* w, int x, int y, int z, int r);
void leafDecayTick(World* w, int x, int y, int z);

void worldSpawnResources(World* w, int x, int y, int z, unsigned char id, int data, float odds = 1.0f,
                         int playerBonusLevel = 0);

void worldSetFrustumCamera(float ex, float ey, float ez, float fx, float fy, float fz,
                           float yawDeg, float fovyDeg, float aspect, float nearD, float farD);

struct Texture;
void worldDraw(const World* w, float camX, float camY, float camZ, float viewDist, const Texture* terrain);

void worldRebuildStep(const World* w, float camX, float camY, float camZ, float viewDist);
void worldDrawWater(const World* w, float camX, float camY, float camZ, float viewDist);

struct BlockHit { bool hit; int x, y, z; int face; float clickX, clickY, clickZ; };

BlockHit worldClip(const World* w, float ax, float ay, float az,
                   float bx, float by, float bz, bool clipLiquids, bool solidOnly = false);

BlockHit worldPick(const World* w, float px, float py, float pz, float yaw, float pitch, float range,
                   bool clipLiquids = false);

int worldSelectionBoxes(const World* w, int x, int y, int z, float boxes[TILE_MAX_BOXES][6]);

#endif
