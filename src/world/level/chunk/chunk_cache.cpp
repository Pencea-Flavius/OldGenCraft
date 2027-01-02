#include "util/endian.h"
#include "platform/sys.h"
#include "world/level/chunk/chunk_cache.h"
#include "net/net_game.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/levelgen/world_gen.h"
#include "world/level/levelgen/level_source.h"
#include "world/level/storage/chunk_storage.h"
#include "world/level/storage/level_storage.h"

#include <string.h>
#include <stdlib.h>
#include <algorithm>
#include <math.h>
#include "util/prof.h"

unsigned int g_streamIn = 0, g_streamOut = 0;

struct GenScope {
    World* w; bool saved;
    GenScope(World* world) : w(world), saved(world->lightReady) { w->lightReady = false; }
    ~GenScope() { w->lightReady = saved; }
};

enum { ST_DONE = 0, ST_DECOR0 = 1, ST_LIGHT = 5, ST_MISC = 6, ST_RELIGHT = 7 };

static int s_relightN = 0;
static int s_relight[16][2];
static void relightPush(int cx, int cz) {
    for (int i = 0; i < s_relightN; i++)
        if (s_relight[i][0] == cx && s_relight[i][1] == cz) return;
    if (s_relightN < 16) { s_relight[s_relightN][0] = cx; s_relight[s_relightN][1] = cz; s_relightN++; }
}

bool g_genLitCapture = false;

static int s_miscCx = 1 << 30, s_miscCz = 1 << 30;
static bool s_miscRelight = false;
void worldGenWroteLit(World* w, int x, int y, int z) {
    (void)y;
    const int cx = x >> 4, cz = z >> 4;
    if (cx == s_miscCx && cz == s_miscCz) { s_miscRelight = true; return; }
    const LevelChunk* c = worldSlot(w, cx, cz);
    if (c->isAt(cx, cz) && !worldSlotBusy(c)) relightPush(cx, cz);
}

static void evict(World* w, int slotIdx) {
    LevelChunk* c = &w->slots[slotIdx];
    if (!c->resident) return;
    profBegin(PROF_SEVICT);

    if (!worldSlotBusy(c)) {
        if (g_chunkEntityHooks.leaving) g_chunkEntityHooks.leaving(w, c->x, c->z);
        if (chunkStorageNeedsWrite(w, c)) chunkStorageSaveAsync(w, c->x, c->z);
        if (g_chunkEntityHooks.drop) g_chunkEntityHooks.drop(w, c->x, c->z);
    }
    chunkDropPendingTail(c);
    c->hadTail = false;
    c->resident = false;

    worldEditQueueDropSlot(slotIdx);
    blockSlotRecycle(w, slotIdx);
    lightSlotRelease(w, slotIdx);

    for (int i = 0; i < 256; i++) {
        unsigned char** pg = &w->dataCol[(slotIdx << 8) | i];
        if (*pg) { delete[] *pg; *pg = 0; w->dataPages--; }
    }
    memset(&w->heightmap[slotIdx << 8], 0, 256);
    if (w->rainHeight) memset(&w->rainHeight[slotIdx << 8], 255, 256);

    chunkFreeMesh(&w->chunks[slotIdx]);
    g_streamOut++;
    profEnd(PROF_SEVICT);
}

static LevelSource& chunkSource() {
    return g_dimSplit ? levelSourceFor(LevelStorage::getActiveWorldType()) : activeLevelSource();
}

static bool postProcessPhase(World* w, int cx, int cz, int phase) {
    LevelChunk* c = worldSlot(w, cx, cz);
    if (!c->isAt(cx, cz)) return true;
    if (g_dimSplit && dimHasCeilingAt(cx * 16)) return true;

    if (phase > 0) return chunkSource().postProcessPhase(w, cx, cz, phase);
    if (c->terrainPopulated) return true;

    if (!chunkSource().supportsGenFeatures()) {
        c->terrainPopulated = true;
        c->unsaved = true;
        return chunkSource().postProcessPhase(w, cx, cz, 0);
    }

    if (!worldNeighbourSettled(w, cx + 1, cz) || !worldNeighbourSettled(w, cx, cz + 1) ||
        !worldNeighbourSettled(w, cx + 1, cz + 1)) return true;
    c->terrainPopulated = true;

    for (int dz = 0; dz <= 1; dz++)
        for (int dx = 0; dx <= 1; dx++)
            if (worldChunkReady(w, cx + dx, cz + dz)) {
                worldSlot(w, cx + dx, cz + dz)->unsaved = true;
            }
    return chunkSource().postProcessPhase(w, cx, cz, 0);
}

static void buildChunk(World* w, int cx, int cz) {

    if (g_dimSplit && dimHasCeilingAt(cx * 16)) { return; }
    chunkSource().buildChunk(w, cx, cz);
}

#define WORLD_SLOTS_ALONE (1 << g_windowBits)

static int s_viewers = 0, s_viewer[MAX_PLAYERS > 2 ? MAX_PLAYERS : 2][2];
static int viewerDist(int cx, int cz) {
    int best = 1 << 30;
    for (int i = 0; i < s_viewers; i++) {
        const int dx = abs(cx - s_viewer[i][0]), dz = abs(cz - s_viewer[i][1]), d = dx > dz ? dx : dz;
        if (d < best) best = d;
    }
    return best;
}

static int slotForNew(const World* w, int cx, int cz) {
    int i = worldSlotIndex(w, cx, cz);
#if MAX_LOCAL_PLAYERS > 1
    if (w->twoWay && !w->slots[i].isAt(cx, cz)) {
        const int first = i - i % w->ways;
        int best = -1;
        i = first;
        for (int k = first; k < first + w->ways; k++) {
            const LevelChunk& c = w->slots[k];
            if (!c.resident) return k;
            if (worldSlotBusy(&c)) { if (i == k && k + 1 < first + w->ways) i = k + 1; continue; }
            const int d = viewerDist(c.x, c.z);
            if (d > best) { best = d; i = k; }
        }
    }
#endif
    return i;
}

static void claim(World* w, int cx, int cz) {
    int slot = slotForNew(w, cx, cz);
    evict(w, slot);

    lightSlotRelease(w, slot);
    LevelChunk* c = &w->slots[slot];
    c->x = cx; c->z = cz;
    c->unsaved = false;
    c->terrainPopulated = false;
    c->stage = ST_DONE;
    chunkDropPendingTail(c);
    c->hadTail = false;

    c->resident = true;
    chunkInitLazy(&w->chunks[slot], cx * 16, cz * 16);
}

static bool s_pend = false;
static int  s_pendX = 0, s_pendZ = 0;

static int  s_decorPhase = 0;

namespace {
struct GenWrite { short x, z; unsigned char y, id, data, pad; };
enum { GEN_WRITE_CAP = 8192 };
GenWrite s_genWrites[GEN_WRITE_CAP];
int s_genWriteN = 0, s_genWriteHead = 0;
}

void worldQueueGenWrite(int x, int y, int z, unsigned char id, unsigned char data) {
    if (y < 0 || y >= WORLD_H || !worldChunkInBounds(x >> 4, z >> 4)) return;
    GenWrite g = { (short)x, (short)z, (unsigned char)y, id, data, 0 };
    if (s_genWriteN < GEN_WRITE_CAP) {
        s_genWrites[(s_genWriteHead + s_genWriteN++) % GEN_WRITE_CAP] = g;
    } else {
        s_genWrites[s_genWriteHead] = g;
        s_genWriteHead = (s_genWriteHead + 1) % GEN_WRITE_CAP;
    }
}

void worldGenWritesReset() { s_genWriteN = 0; s_genWriteHead = 0; }

int worldGenWritesExport(void* out) {
    GenWrite* o = (GenWrite*)out;
    for (int i = 0; i < s_genWriteN; i++) o[i] = s_genWrites[(s_genWriteHead + i) % GEN_WRITE_CAP];
    for (int i = s_genWriteN; i < GEN_WRITE_CAP; i++) o[i] = GenWrite();
    for (int i = 0; i < s_genWriteN; i++) { leFix(o[i].x); leFix(o[i].z); }
    return s_genWriteN;
}

void worldGenWritesImport(const void* in, int n) {
    worldGenWritesReset();
    if (n < 0) n = 0;
    if (n > GEN_WRITE_CAP) n = GEN_WRITE_CAP;
    const GenWrite* g = (const GenWrite*)in;
    for (int i = 0; i < n; i++) s_genWrites[i] = g[i];
    for (int i = 0; i < n; i++) { leFix(s_genWrites[i].x); leFix(s_genWrites[i].z); }
    s_genWriteN = n;
}

int worldGenWritesBytes() { return (int)sizeof(s_genWrites); }

static void applyGenWrites(World* w, int cx, int cz) {
    int kept = 0;
    bool wrote = false;
    for (int i = 0; i < s_genWriteN; i++) {
        const GenWrite g = s_genWrites[(s_genWriteHead + i) % GEN_WRITE_CAP];
        if ((g.x >> 4) == cx && (g.z >> 4) == cz) {

            const unsigned char at = worldBlock(w, g.x, g.y, g.z);
            if ((at == BLOCK_AIR || isLeaf(at) || at == BLOCK_TALLGRASS || at == BLOCK_VINE) &&
                blockPut(w, g.x, g.y, g.z, g.id)) {
                worldDataPut(w, worldIndex(w, g.x, g.y, g.z), g.data);
                wrote = true;
            }
        } else {
            s_genWrites[(s_genWriteHead + kept++) % GEN_WRITE_CAP] = g;
        }
    }
    s_genWriteN = kept;

    if (wrote) worldSlot(w, cx, cz)->unsaved = true;
}

static void finishBegin(World* w, int cx, int cz) {
    LevelChunk* c = worldSlot(w, cx, cz);
    applyGenWrites(w, cx, cz);

    c->generating = false;
    c->stage = ST_DECOR0;
    s_decorPhase = 0;
    s_relightN = 0;
    s_pend = true; s_pendX = cx; s_pendZ = cz;
}

bool worldStreamBusy() { return s_pend; }
bool worldArrivalTouches(int cx, int cz) { return s_pend && abs(cx - s_pendX) <= 1 && abs(cz - s_pendZ) <= 1; }

static void arrivalFailed(World* w, int cx, int cz) {
    const int i = worldSlotIndex(w, cx, cz);
    w->slots[i].generating = false;
    if (w->slots[i].isAt(cx, cz)) evict(w, i);
}
bool worldDropChunk(World* w, int cx, int cz) {
    if (!worldChunkInBounds(cx, cz)) return true;
    const int i = worldSlotIndex(w, cx, cz);
    if (!w->slots[i].isAt(cx, cz)) return true;
    if (worldSlotBusy(&w->slots[i]) || chunkMeshAsyncPins(cx, cz)) return false;
    evict(w, i);
    return true;
}

static bool finishStep(World* w) {
    if (!s_pend) return false;
    const int cx = s_pendX, cz = s_pendZ;
    LevelChunk* c = worldSlot(w, cx, cz);

    if (!c->isAt(cx, cz)) { c->generating = false; c->stage = ST_DONE; s_pend = false; return false; }

    GenScope gen(w);
    switch (c->stage) {

    case 1: case 2: case 3: case 4: {
        static const int kDx[4] = { 0, -1,  0, -1 };
        static const int kDz[4] = { 0,  0, -1, -1 };
        int i = c->stage - ST_DECOR0;
        profBegin(PROF_SDECOR);

        const unsigned int DECOR_BUDGET_US = 2000;
        unsigned int t0 = sysTimeUs();
        bool decorDone;
        g_genLitCapture = true;
        do {
            decorDone = postProcessPhase(w, cx + kDx[i], cz + kDz[i], s_decorPhase);
            s_decorPhase++;
        } while (!decorDone &&
                 (unsigned int)(sysTimeUs() - t0) < DECOR_BUDGET_US);
        g_genLitCapture = false;
        profEnd(PROF_SDECOR);
        if (!decorDone) return true;
        s_decorPhase = 0;
        break;
    }

    case ST_LIGHT:
        profBegin(PROF_SLIGHT);
        worldInitChunkLight(w, cx, cz);
        profEnd(PROF_SLIGHT);
        break;
    case ST_MISC:
        profBegin(PROF_SMISC);

        {
            ProfScope p(PROF_SAFTER);
            s_miscCx = cx; s_miscCz = cz; s_miscRelight = false;
            g_genLitCapture = true; if (!g_dimSplit || !dimHasCeilingAt(cx * 16)) chunkSource().afterLight(w); g_genLitCapture = false;
            s_miscCx = s_miscCz = 1 << 30;
        }
        if (s_miscRelight) {
            profBegin(PROF_SLIGHT);
            worldInitChunkLight(w, cx, cz);
            profEnd(PROF_SLIGHT);
        }
        { ProfScope p(PROF_STICKS); worldScheduleChunkTicks(w, cx, cz); }
        profEnd(PROF_SMISC);
        break;

    case ST_RELIGHT:
    default:
        while (s_relightN > 0) {
            s_relightN--;
            const int rx = s_relight[s_relightN][0], rz = s_relight[s_relightN][1];
            if (rx == cx && rz == cz) continue;
            LevelChunk* n = worldSlot(w, rx, rz);
            if (!n->isAt(rx, rz) || worldSlotBusy(n)) continue;
            profBegin(PROF_SLIGHT);
            { ProfScope p(PROF_SRELIGHT); worldInitChunkLight(w, rx, rz); }
            profEnd(PROF_SLIGHT);
            return true;
        }
        c->stage = ST_DONE;
        s_pend = false;
        g_streamIn++;

        if (c->pendingTail) {
            if (g_chunkEntityHooks.spawn) g_chunkEntityHooks.spawn(w, cx, cz, c->pendingTail, c->pendingTailLen);
            chunkDropPendingTail(c);
        }
        return true;
    }
    c->stage++;
    return true;
}

void worldGetChunk(World* w, int cx, int cz) {

    if (!worldChunkInBounds(cx, cz)) return;
    if (worldChunkReady(w, cx, cz)) return;

    if (chunkStorageUnreachable()) return;
    claim(w, cx, cz);
    {
        GenScope gen(w);
        bool populated = true;
        profBegin(PROF_SDISK);
        bool fromDisk = chunkStorageLoad(w, cx, cz, &populated);
        profEnd(PROF_SDISK);
        if (fromDisk) {

            worldSlot(w, cx, cz)->terrainPopulated = populated;
        } else if (g_netClient) {
            arrivalFailed(w, cx, cz);
            return;
        } else {
            profBegin(PROF_SGEN);
            buildChunk(w, cx, cz);
            profEnd(PROF_SGEN);

        }
    }

    finishBegin(w, cx, cz);
    while (finishStep(w)) {}
}

void worldPregenerate(World* w, int progressMax) {
    const int S = w->slotN;

    int total = 0, done = 0;
    for (int pass = 0; pass < 2; pass++)
        for (int x0 = WORLD_MIN_CHUNK; ; x0 += S - 1) {
            const int x1 = x0 + S - 1 < WORLD_MAX_CHUNK - 1 ? x0 + S - 1 : WORLD_MAX_CHUNK - 1;
            if (pass == 0) total += (x1 - x0 + 1) * (WORLD_MAX_CHUNK - WORLD_MIN_CHUNK);
            else
                for (int cz = WORLD_MIN_CHUNK; cz < WORLD_MAX_CHUNK; cz++)
                    for (int cx = x0; cx <= x1; cx++) {
                        worldGetChunk(w, cx, cz);
                        g_terrainProgress = (++done) * progressMax / total;
                    }
            if (x1 == WORLD_MAX_CHUNK - 1) break;
        }
}

void worldEnsureArea(World* w, int cx, int cz, int r) {
    for (int dz = -r; dz <= r; dz++)
        for (int dx = -r; dx <= r; dx++)
            worldGetChunk(w, cx + dx, cz + dz);
}

static volatile bool g_jobPending = false, g_jobDone = false, g_workerQuit = false;
static volatile int  g_jobX = 0, g_jobZ = 0;

static volatile bool g_jobFromDisk = false, g_jobPopulated = true, g_jobLitOre = false;
static int s_workerThid = -1;
static SysSema s_genWake = -1;

static World* volatile s_genWorld = 0;
#if PROF
unsigned int g_profMissing = 0;
#endif

static int genWorker(unsigned int, void*) {
#if PROF && defined(PLATFORM_3DS)
    extern int g_ctrCore[2], sysCtrCore();
    g_ctrCore[0] = sysCtrCore();
#endif
    while (!g_workerQuit) {
        if (!g_jobPending) { sysSemaWait(s_genWake); continue; }
#if PROF
        unsigned int t0 = sysTimeUs();
#endif
        sysBarrier();
        bool populated = true, litOre = false;
        const bool fromDisk = chunkStorageLoad(s_genWorld, g_jobX, g_jobZ, &populated, &litOre);
        if (!fromDisk && !g_netClient) buildChunk(s_genWorld, g_jobX, g_jobZ);
        g_jobFromDisk = fromDisk; g_jobPopulated = populated; g_jobLitOre = litOre;
#if PROF
        g_profWorkerUs += sysTimeUs() - t0;
        g_profWorkerChunks++;
#endif
        g_jobPending = false;
        sysBarrier();
        g_jobDone = true;
    }
    return 0;
}

void worldGenWorkerStart(World* w) {
    chunkMeshWorkerStart();
    if (s_workerThid >= 0) return;

    if (worldFitsInWindow(w)) return;
    if (s_genWake < 0) s_genWake = sysSemaCreate("mcGenWake", 0, 1);
    if (s_genWake < 0) return;
    g_workerQuit = false; g_jobPending = false; g_jobDone = false; s_pend = false;

    s_workerThid = sysThreadCreate("chunk_gen", genWorker, 0x24, 0x10000, SYS_THREAD_FREE_CORE);
    if (s_workerThid >= 0) sysThreadStart(s_workerThid, 0, 0);
}

void worldGenWorkerStop() {
    chunkMeshWorkerStop();
    if (s_workerThid < 0) return;
    netFetchAbort(true);
    g_workerQuit = true;
    sysSemaSignal(s_genWake);

    sysThreadWaitEnd(s_workerThid);
    netFetchAbort(false);
    sysThreadDelete(s_workerThid);
    s_workerThid = -1;

    g_jobPending = false; g_jobDone = false; s_pend = false;
}

static int loadRadius(const World* w) {
    extern float g_viewDistEff;
    float d = (g_viewDistEff > 0.0f) ? g_viewDistEff : WORLD_VIEW_DIST;
    int r = (int)(d / 16.0f) + 2;

    int cap = (w->slotN - 1) / 2;
#if MAX_LOCAL_PLAYERS > 1
    if (w->slotN > WORLD_SLOTS_ALONE) cap = (WORLD_SLOTS_ALONE - 1) / 2;
    if (w->twoWay) cap = w->slotN < 16 ? 2 : s_viewers > 4 ? 4 : 5;
#endif
    if (g_netClient && cap > netRadius()) cap = netRadius();
    return r > cap ? cap : r;
}
int worldLoadRadius(const World* w) { return loadRadius(w); }

#if MAX_LOCAL_PLAYERS > 1
static void slotSwap(World* w, int a, int b) {
    std::swap(w->slots[a], w->slots[b]);
    std::swap(w->chunks[a], w->chunks[b]);
    std::swap_ranges(&w->bsec[a * N_SECTIONS], &w->bsec[(a + 1) * N_SECTIONS], &w->bsec[b * N_SECTIONS]);
    std::swap_ranges(&w->dataCol[a << 8], &w->dataCol[(a + 1) << 8], &w->dataCol[b << 8]);
    std::swap_ranges(&w->lightIdx[a << 8], &w->lightIdx[(a + 1) << 8], &w->lightIdx[b << 8]);
    std::swap_ranges(&w->heightmap[a << 8], &w->heightmap[(a + 1) << 8], &w->heightmap[b << 8]);
    if (w->rainHeight) std::swap_ranges(&w->rainHeight[a << 8], &w->rainHeight[(a + 1) << 8], &w->rainHeight[b << 8]);
    std::swap_ranges(&w->biomes[a << 8], &w->biomes[(a + 1) << 8], &w->biomes[b << 8]);
}
void worldSetTwoWay(World* w, bool two, float px, float pz) {
    if (two == (w->twoWay != 0) || (two && worldFitsInWindow(w))) return;

    const bool worker = s_workerThid >= 0;
    chunkMeshWorkerStop();
    while (g_jobPending) sysSleepUs(500);
    if (g_jobDone && !s_pend) {
        g_jobDone = false;
        sysBarrier();
        LevelChunk* c = worldSlot(w, g_jobX, g_jobZ);
        if (c->isAt(g_jobX, g_jobZ)) {
            if (g_jobFromDisk) {
                c->terrainPopulated = g_jobPopulated;
                if (g_jobLitOre) chunkStorageScheduleLitOre(w, g_jobX, g_jobZ);
            }
            finishBegin(w, g_jobX, g_jobZ);
        }
    }
    while (finishStep(w)) {}
    while (!w->lightQueue.empty()) worldUpdateLights(w);
    const int n = w->slotN * w->slotN, bits = __builtin_ctz(w->slotN);
    for (int i = 0; i < n; i++) worldEditQueueDropSlot(i);

    s_viewers = 1; s_viewer[0][0] = (int)floorf(px) >> 4; s_viewer[0][1] = (int)floorf(pz) >> 4;
    static short order[WORLD_CHUNKS_X * WORLD_CHUNKS_Z], home[WORLD_CHUNKS_X * WORLD_CHUNKS_Z];
    int m = 0;
    for (int i = 0; i < n; i++) { home[i] = -1; if (w->slots[i].resident) order[m++] = (short)i; }
    std::sort(order, order + m, [w](short a, short b) { return viewerDist(w->slots[a].x, w->slots[a].z) < viewerDist(w->slots[b].x, w->slots[b].z); });
    static bool taken[WORLD_CHUNKS_X * WORLD_CHUNKS_Z];
    memset(taken, 0, sizeof taken);
    for (int k = 0; k < m; k++) {
        const LevelChunk& c = w->slots[order[k]];
        const int i = two ? ((c.x + c.z * w->twoStep) & (n / w->ways - 1)) * w->ways : ((c.z & w->slotMask) << bits) | (c.x & w->slotMask);
        int to = !taken[i] ? i : -1;
        for (int q = 1; two && to < 0 && q < w->ways; q++) if (!taken[i + q]) to = i + q;
        if (to >= 0) { taken[to] = true; home[order[k]] = (short)to; }
    }
    for (int i = 0; i < n; i++) if (w->slots[i].resident && home[i] < 0) evict(w, i);
    w->twoWay = two ? n / w->ways : 0;
    w->slotBits = two ? ~bits : bits;
    for (int i = 0; i < n; i++)
        while (home[i] >= 0 && home[i] != i) { const int to = home[i]; slotSwap(w, i, to); std::swap(home[i], home[to]); }
    if (worker) chunkMeshWorkerStart();
}
#endif

static bool evictWouldBlock(World* w, const LevelChunk* c) {
    return !chunkStorageCanQueue() && chunkStorageNeedsWrite(w, c);
}

bool worldGenBusy() { return g_jobPending; }
bool worldStreamComing() { return s_pend || g_jobPending || g_jobDone; }
int worldStream(World* w, float px, float pz, int budgetMs, const float* other, int others) {

    struct SimScope {
        World* w; bool prev;
        explicit SimScope(World* w_) : w(w_), prev(w_->simTick) { w->simTick = true; }
        ~SimScope() { w->simTick = prev; }
    } simScope(w);

    if (worldFitsInWindow(w)) return 0;
    const int pcx = (int)floorf(px) >> 4, pcz = (int)floorf(pz) >> 4;
    if (!other) others = 0;
    s_viewers = 1 + others;
    s_viewer[0][0] = pcx; s_viewer[0][1] = pcz;
    for (int i = 0; i < others; i++) for (int k = 0; k < 2; k++) s_viewer[1 + i][k] = (int)floorf(other[i * 2 + k]) >> 4;
    const int R = loadRadius(w);
    const int E = R + 1;
    const unsigned int tStart = sysTimeUs();
    int brought = 0;

    const unsigned int EVICT_BUDGET_US = 2000;
    const int EVICT_EVERY = 4;
    static int s_evictWait = 0;
    if (s_evictWait > 0) s_evictWait--;
    else for (int i = 0; i < w->slotN * w->slotN; i++) {
        LevelChunk* c = &w->slots[i];
        if (!c->resident) continue;
        if (c->x >= pcx - E && c->x <= pcx + E && c->z >= pcz - E && c->z <= pcz + E) continue;
        if (other && viewerDist(c->x, c->z) <= E) continue;
        if (worldSlotBusy(c)) continue;
        if (chunkMeshAsyncPins(c->x, c->z)) continue;
        if (evictWouldBlock(w, c)) continue;
        evict(w, i);
        s_evictWait = EVICT_EVERY - 1;
        if ((unsigned int)(sysTimeUs() - tStart) > EVICT_BUDGET_US) break;
    }

    if (g_jobDone && !s_pend) {
        g_jobDone = false;
        sysBarrier();
        LevelChunk* c = worldSlot(w, g_jobX, g_jobZ);

        if (g_netClient && !g_jobFromDisk) arrivalFailed(w, g_jobX, g_jobZ);
        else if (c->x == g_jobX && c->z == g_jobZ && c->resident) {
            if (g_jobFromDisk) {
                c->terrainPopulated = g_jobPopulated;
                if (g_jobLitOre) chunkStorageScheduleLitOre(w, g_jobX, g_jobZ);
            }
            finishBegin(w, g_jobX, g_jobZ);
        } else {
            c->generating = false;
        }
    }

    while (finishStep(w)) {
        if (!s_pend) { brought++; break; }
        if ((unsigned int)(sysTimeUs() - tStart) > (unsigned int)budgetMs * 1000u)
            return brought;
    }
    if (s_pend) return brought;
    if (g_jobPending) return brought;

    {
        if ((unsigned int)(sysTimeUs() - tStart) > (unsigned int)budgetMs * 1000u)
            return brought;
#if PROF
        g_profMissing = 0;
#endif
        int bestX = 0, bestZ = 0, bestD = 0x7FFFFFFF;
        for (int v = 0; v < s_viewers; v++) {
        const int vx = s_viewer[v][0], vz = s_viewer[v][1];
        for (int dz = -R; dz <= R; dz++)
            for (int dx = -R; dx <= R; dx++) {
                int cx = vx + dx, cz = vz + dz;
                if (!worldChunkInBounds(cx, cz)) continue;
                if (worldChunkReady(w, cx, cz)) continue;
#if PROF
                g_profMissing++;
#endif
                int d = dx * dx + dz * dz;
                if (d < bestD) { bestD = d; bestX = cx; bestZ = cz; }
            }
        }
        if (bestD == 0x7FFFFFFF) return brought;

        if (chunkStorageUnreachable()) return brought;

        {
            const LevelChunk* old = &w->slots[slotForNew(w, bestX, bestZ)];
            if (old->resident && (chunkMeshAsyncPins(old->x, old->z) || evictWouldBlock(w, old))) return brought;
        }
        claim(w, bestX, bestZ);

        if (s_workerThid < 0) {
            bool populated = true;
            profBegin(PROF_SDISK);
            bool onDisk = chunkStorageLoad(w, bestX, bestZ, &populated);
            profEnd(PROF_SDISK);
            if (onDisk) {
                worldSlot(w, bestX, bestZ)->terrainPopulated = populated;
                finishBegin(w, bestX, bestZ);
                return brought;
            }
        }
        if (s_workerThid < 0) {
            GenScope gen(w);
            profBegin(PROF_SGEN);
            buildChunk(w, bestX, bestZ);
            profEnd(PROF_SGEN);
            finishBegin(w, bestX, bestZ);
            return brought;
        }

        worldSlot(w, bestX, bestZ)->generating = true;
        s_genWorld = w;
        g_jobX = bestX; g_jobZ = bestZ;
        sysBarrier();
        g_jobPending = true;
        sysSemaSignal(s_genWake);
    }
    return brought;
}

void worldSaveResident(World* w) {
    for (int i = 0; i < w->slotN * w->slotN; i++) {
        LevelChunk* c = &w->slots[i];

        if (c->resident && !worldSlotBusy(c) && chunkStorageNeedsWrite(w, c)) chunkStorageSave(w, c->x, c->z);
    }
}
