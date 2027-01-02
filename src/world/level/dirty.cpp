#include "platform/sys.h"
#include "world/level/world.h"
#include "util/prof.h"
#include "world/level/chunk/chunk.h"
#include "net/net_game.h"
#include "world/level/tile/tile.h"

#define PLAYER_EDIT_QUEUE_CAP 128

struct EditSection { short ci, si; };
static EditSection g_editQueue[PLAYER_EDIT_QUEUE_CAP];
static int g_editQueueN = 0;
int g_meshSecLo = 0, g_meshSecHi = N_SECTIONS - 1;

static bool g_inEditQueue[WORLD_CHUNKS_X * WORLD_CHUNKS_Z][N_SECTIONS];

static void editQueueRemoveAt(int i) {
    g_inEditQueue[g_editQueue[i].ci][g_editQueue[i].si] = false;
    for (int j = i + 1; j < g_editQueueN; j++) g_editQueue[j - 1] = g_editQueue[j];
    g_editQueueN--;
}

static void editQueuePushFront(int ci, int si) {
    for (int j = g_editQueueN; j > 0; j--) g_editQueue[j] = g_editQueue[j - 1];
    g_editQueue[0].ci = (short)ci; g_editQueue[0].si = (short)si;
    g_editQueueN++;
    g_inEditQueue[ci][si] = true;
}

static int editQueueFind(int ci, int si) {
    if (!g_inEditQueue[ci][si]) return -1;
    for (int i = 0; i < g_editQueueN; i++)
        if (g_editQueue[i].ci == ci && g_editQueue[i].si == si) return i;
    return -1;
}

void worldEditQueueDropSlot(int slotIdx) {
    for (int i = g_editQueueN - 1; i >= 0; i--)
        if (g_editQueue[i].ci == slotIdx) editQueueRemoveAt(i);
}

static bool s_shapeEdit = false;
void (*g_blockShapeEditHook)(int x, int y, int z) = 0;

static inline bool shapeFromNeighbour(unsigned char id) {
    return isDoor(id) || isFence(id) || isPane(id) || isWall(id) || isFenceGate(id) || isStairs(id);
}
static void shapeEdit(World* w, int x, int y, int z) {
    s_shapeEdit = true; worldMarkDirty(w, x, y, z); s_shapeEdit = false;
    if (!g_blockShapeEditHook || !worldChunkSettled(w, x >> 4, z >> 4)) return;
    g_blockShapeEditHook(x, y, z);
    static const int N[6][3] = { {0,1,0}, {0,-1,0}, {1,0,0}, {-1,0,0}, {0,0,1}, {0,0,-1} };
    for (int i = 0; i < 6; i++) {
        const int nx = x + N[i][0], ny = y + N[i][1], nz = z + N[i][2];
        if (ny < 0 || ny >= WORLD_H || !worldReady(w, nx, nz)) continue;
        if (shapeFromNeighbour(worldBlock(w, nx, ny, nz))) g_blockShapeEditHook(nx, ny, nz);
    }
}

static inline void markSecDirty(World* w, int cx, int cz, int y) {

    if (!worldChunkSettled(w, cx, cz)) return;
    if (y < 0 || y >= WORLD_H) return;
    int si = y / SECTION_SY;

    ChunkSection* csec = &worldMesh(w, cx, cz)->sec[si];
    if (!csec->dirty) profAdd(PROFC_MARKED, 1);
    csec->dirty = true;

    if (s_shapeEdit) csec->shapeGen++;
    if (!w->lightReady) return;

    worldSlot(w, cx, cz)->unsaved = true;

    if (w->simTick) return;

    int ci = worldSlotIndex(w, cx, cz);
    if (g_inEditQueue[ci][si]) return;
    if (g_editQueueN >= PLAYER_EDIT_QUEUE_CAP) return;
    g_editQueue[g_editQueueN].ci = (short)ci; g_editQueue[g_editQueueN].si = (short)si;
    g_editQueueN++;
    g_inEditQueue[ci][si] = true;
}

bool g_smoothLighting = true;

void worldMarkAllDirty(World* w) {
    g_remeshAll++;
    for (int ci = 0; ci < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; ci++)
        for (int si = 0; si < N_SECTIONS; si++)
            w->chunks[ci].sec[si].dirty = true;
}

void worldMarkDirty(World* w, int x, int y, int z) {

    if (g_onEdgeBlockChanged && worldAtEdge(x, z) &&
        worldChunkSettled(w, x >> 4, z >> 4))
        g_onEdgeBlockChanged(x, y, z);

    int cx[2], cz[2], sy[2], ncx = 1, ncz = 1, nsy = 1;
    cx[0] = (x - 1) >> 4;  if (((x + 1) >> 4) != cx[0]) cx[ncx++] = (x + 1) >> 4;
    cz[0] = (z - 1) >> 4;  if (((z + 1) >> 4) != cz[0]) cz[ncz++] = (z + 1) >> 4;
    int ylo = (y > 0) ? y - 1 : 0;
    int yhi = (y < WORLD_H - 1) ? y + 1 : WORLD_H - 1;
    sy[0] = ylo;           if ((yhi >> 4) != (ylo >> 4)) sy[nsy++] = yhi;
    for (int a = 0; a < ncx; a++)
        for (int b = 0; b < ncz; b++)
            for (int c = 0; c < nsy; c++)
                markSecDirty(w, cx[a], cz[b], sy[c]);
}

static void markUnsavedAt(World* w, int x, int z) {
    if (!w->lightReady || !worldChunkSettled(w, x >> 4, z >> 4)) return;
    worldSlot(w, x >> 4, z >> 4)->unsaved = true;
}

static inline void tellNet(int x, int y, int z) { if (__builtin_expect(g_netHost || g_netClient, 0)) netBlockWritten(x, y, z); }

void worldSetData(World* w, int x, int y, int z, unsigned char data) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return;
    worldDataPut(w, worldIndex(w, x, y, z), data);
    if (isDynRedstone(worldBlock(w, x, y, z))) markUnsavedAt(w, x, z);
    else shapeEdit(w, x, y, z);
    tellNet(x, y, z);
}

void worldSetDataNoUpdate(World* w, int x, int y, int z, unsigned char data) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return;
    worldDataPut(w, worldIndex(w, x, y, z), data);
    tellNet(x, y, z);
}

bool worldSetBlockAndData(World* w, int x, int y, int z, unsigned char id, unsigned char data) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return false;
    unsigned char was = worldBlock(w, x, y, z);

    if (!blockPut(w, x, y, z, id)) return false;

    if (was && (Tile::isEntityTile[was] || Tile::callsOnPlace[was])) {
        g_netQuiet = g_netClient;
        Tile::tiles[was]->onRemove(w, x, y, z);
        g_netQuiet = false;
    }

    if (was != id) {
        if (isLeaf(was)) leafFlagNeighbors(w, x, y, z, 1);
        else if (isLog(was)) leafFlagNeighbors(w, x, y, z, 4);
    }
    worldDataPut(w, worldIndex(w, x, y, z), data);

    if (isDynRedstone(was) && isDynRedstone(id)) markUnsavedAt(w, x, z);
    else shapeEdit(w, x, y, z);
    if (w->lightReady) {
        lightOnBlockChanged(w, x, y, z);

        if (lightEmit(was) > 0 && lightEmit(id) == 0) worldRemoveBlockLight(w, x, y, z);
        else if (lightEmit(id) > 0) worldAddBlockLight(w, x, y, z);
    } else if (g_genLitCapture &&
               (lightOpacity(was) != lightOpacity(id) || lightEmit(was) != lightEmit(id))) {
        worldGenWroteLit(w, x, y, z);
    }
    if (id && (Tile::isEntityTile[id] || Tile::callsOnPlace[id])) Tile::tiles[id]->onPlace(w, x, y, z);
    tellNet(x, y, z);
    return true;
}

static EditSection g_editBurst[16];
static int g_editBurstN = 0;
static void editBurstAdd(int ci, int si) {
    int k = 0;
    while (k < g_editBurstN && !(g_editBurst[k].ci == ci && g_editBurst[k].si == si)) k++;
    if (k < g_editBurstN) {
        for (g_editBurstN--; k < g_editBurstN; k++) g_editBurst[k] = g_editBurst[k + 1];
    }
    if (g_editBurstN == 16) return;
    g_editBurst[g_editBurstN].ci = (short)ci; g_editBurst[g_editBurstN++].si = (short)si;
}
bool g_playerEditFrame = false;

static bool editQueuePromote(int ci, int si) {
    int i = editQueueFind(ci, si);
    if (i < 0) return false;
    editQueueRemoveAt(i);
    editQueuePushFront(ci, si);
    return true;
}

static void editQueueForceHead(int ci, int si) {
    if (editQueuePromote(ci, si)) return;
    if (g_editQueueN >= PLAYER_EDIT_QUEUE_CAP) {

        editQueueRemoveAt(g_editQueueN - 1);
    }
    editQueuePushFront(ci, si);
}

void worldRebuildRegionNow(World* w, int x0, int y0, int z0, int x1, int y1, int z1, bool together, bool margin) {
    if (!w->lightReady) return;

    if (margin) {
        if (--y0 < 0) y0 = 0;
        if (++y1 > WORLD_H - 1) y1 = WORLD_H - 1;
        x0--; z0--; x1++; z1++;
    }
    for (int cx = x0 >> 4; cx <= (x1 >> 4); cx++)
    for (int cz = z0 >> 4; cz <= (z1 >> 4); cz++) {
        if (!worldChunkSettled(w, cx, cz)) continue;
        int ci = worldSlotIndex(w, cx, cz);
        for (int si = y0 / SECTION_SY; si <= y1 / SECTION_SY; si++) {
            editQueueForceHead(ci, si);
            if (together) editBurstAdd(ci, si);
        }
    }

    int mx = (x0 + x1) / 2, my = (y0 + y1) / 2, mz = (z0 + z1) / 2;
    if (worldChunkSettled(w, mx >> 4, mz >> 4))
        editQueueForceHead(worldSlotIndex(w, mx >> 4, mz >> 4), my / SECTION_SY);
}

void worldRebuildAroundNow(World* w, int x, int y, int z) {
    if (y < 0 || y >= WORLD_H) return;

    if (w->simTick || !w->lightReady) return;

    for (int pass = 0; pass < 2; pass++)
    for (int dz = 1; dz >= -1; dz--)
    for (int dx = 1; dx >= -1; dx--)
    for (int dy = 1; dy >= -1; dy--) {
        const bool faceOrSelf = (dx != 0) + (dy != 0) + (dz != 0) <= 1;
        if (faceOrSelf != (pass == 1)) continue;
        int nx = x + dx, ny = y + dy, nz = z + dz;
        if (ny < 0 || ny >= WORLD_H) continue;
        int cx = nx >> 4, cz = nz >> 4;
        if (!worldChunkSettled(w, cx, cz)) continue;
        int ci = worldSlotIndex(w, cx, cz), si = ny / SECTION_SY;
        editQueueForceHead(ci, si);
        if (faceOrSelf) editBurstAdd(ci, si);
    }

    if (worldChunkSettled(w, x >> 4, z >> 4)) {
        editQueueForceHead(worldSlotIndex(w, x >> 4, z >> 4), y / SECTION_SY);
        editBurstAdd(worldSlotIndex(w, x >> 4, z >> 4), y / SECTION_SY);
    }
    g_playerEditFrame = true;
}

int worldEditQueueDepth() { return g_editQueueN; }
int worldEditQueueFront(int field) {
    if (!g_editQueueN) return -1;
    return field ? g_editQueue[0].si : g_editQueue[0].ci;
}

struct EditRetry { int ci, si, cx, cz, age; };
static EditRetry g_editRetry[8];
static int g_editRetryN = 0;
bool worldEditRetryPending() { return g_editRetryN > 0; }
static void editBuild(World* w, int ci, int si) {
    g_meshEditBuild = true;
    chunkBuildSection(&w->chunks[ci], w, si);
    g_meshEditBuild = false;
}
static void editRetryAdd(World* w, int ci, int si) {
    for (int i = 0; i < g_editRetryN; i++) if (g_editRetry[i].ci == ci && g_editRetry[i].si == si) return;
    if (g_editRetryN == 8) return;
    EditRetry r = { ci, si, w->slots[ci].x, w->slots[ci].z, 0 };
    g_editRetry[g_editRetryN++] = r;
}
static void editRetryStep(World* w) {
    if (!g_editRetryN) return;
    const bool room = chunkMeshPoolWant() == 0;
    int kept = 0;
    for (int i = 0; i < g_editRetryN; i++) {
        EditRetry r = g_editRetry[i];
        const LevelChunk* lc = &w->slots[r.ci];

        if (!lc->resident || worldSlotBusy(lc) || !lc->isAt(r.cx, r.cz) || !w->chunks[r.ci].sec[r.si].dirty ||
            r.si < g_meshSecLo || r.si > g_meshSecHi || ++r.age > 45) continue;
        if (room) editBuild(w, r.ci, r.si);
        if (w->chunks[r.ci].sec[r.si].dirty) g_editRetry[kept++] = r;
    }
    g_editRetryN = kept;
    if (kept) g_playerEditFrame = true;
}

void worldDrainPlayerEdits(World* w, int maxSections) {
    editRetryStep(w);

    static const unsigned int TIME_BUDGET_US = 1000;

    unsigned int tStart = sysTimeUs();

    int burst = 0;
    for (int k = 0; k < g_editBurstN; k++) burst += editQueuePromote(g_editBurst[k].ci, g_editBurst[k].si);
    g_editBurstN = 0;
#if defined(PLATFORM_3DS)

    if (chunkMeshAsyncOn()) {
        while (g_editQueueN > burst) editQueueRemoveAt(g_editQueueN - 1);
        maxSections = 0;
    }
#endif
    int n = g_editQueueN < maxSections ? g_editQueueN : maxSections;
    if (n < burst) n = g_editQueueN < burst ? g_editQueueN : burst;
    for (int i = 0; i < n; i++) {
        int ci = g_editQueue[0].ci, si = g_editQueue[0].si;
        editQueueRemoveAt(0);
        ChunkMesh* c = &w->chunks[ci];

        if (c->sec[si].dirty && si >= g_meshSecLo && si <= g_meshSecHi) {
            editBuild(w, ci, si);
            if (c->sec[si].dirty) editRetryAdd(w, ci, si);
        }
        if (i + 1 >= burst && sysTimeUs() - tStart >= TIME_BUDGET_US)
            break;
    }
}

void worldScheduleTick(World* w, int x, int y, int z, unsigned char id, int tickDelay) {
    if (g_netClient) return;

    if (y < 0 || y >= WORLD_H || !worldChunkSettled(w, x >> 4, z >> 4)) return;

    unsigned int key = tickKey(w, x, y, z, id);
    if (!w->tickSet.insert(key).second) return;
    TickNextTickData td = {x, y, z, id, w->time + tickDelay, w->tickC++};
    w->tickNextTickList.push_back(td);
    std::push_heap(w->tickNextTickList.begin(), w->tickNextTickList.end(), TickLater());
}
