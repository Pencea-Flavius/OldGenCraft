
#include "platform/path.h"
#include <stdio.h>
#include "world/level/levelgen/tutorial_rules.h"
#include "render/render_manager.h"
#include "platform/sys.h"
#include "world/level/dimension.h"
#include "world/level/world.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk_cache.h"

#include "gpu/texture.h"
#include "util/prof.h"
#include "platform/time.h"

#include <stdlib.h>
#include <malloc.h>
#include <math.h>
#include <string.h>

#include "client/renderer/level/frustum.h"
#include "client/renderer/level/cave_cull.h"
#include "client/renderer/level/redstone_dynamic.h"
#include "client/renderer/level/near_patch.h"

void streamFreeSection(ChunkSection* s) {
    s->gen++;
    chunkSectionFreeLayers(s);
    s->dirty = true;
}

static ChunkMesh* g_visChunks[WORLD_CHUNKS_X * WORLD_CHUNKS_Z];
static int g_nVisChunks = 0;

struct OpaqueSec { float d2; const ChunkSection* s; };
static OpaqueSec g_opaqueList[WORLD_CHUNKS_X * WORLD_CHUNKS_Z * N_SECTIONS];
static int cmpOpaqueAsc(const void* a, const void* b) {
    float da = ((const OpaqueSec*)a)->d2, db = ((const OpaqueSec*)b)->d2;
    return (da > db) - (da < db);
}

extern float g_camX, g_camY, g_camZ;

volatile int g_meshOOM = 0;

float g_viewDistEff = 0.0f;
static float s_lastSlider = 0.0f;

static int s_squareBackoff = 0;
static int   s_oomFrames = 0;

#define OOM_FRAMES_BEFORE_BACKOFF 60

float worldViewDistEffective(float slider) {
    if (slider > worldViewMax()) slider = worldViewMax();
    if (slider != s_lastSlider) {
        s_lastSlider = slider;
        g_viewDistEff = slider;
        s_oomFrames = 0;
        s_squareBackoff = 0;
    }
    return g_viewDistEff;
}

static const float MIP_SLOPE_DIST = 24.0f;

static void mipSlope() {
    g_renderer.StateSetTextureLodSlope(1.0f / MIP_SLOPE_DIST, 0.0f);
}

static int s_terrainMipCount = 0;

float g_fogCullDist = 0.0f;

bool g_eyeInLava = false;
static inline float drawCull(float viewDist) {
    return (g_fogCullDist > 0.0f && g_fogCullDist < viewDist) ? g_fogCullDist : viewDist;
}

extern int g_squareChunks;
static inline void squareSpan(float cam, int n, int* lo, int* hi) {
    const int b = (int)floorf(cam), pc = b >> 4;
    if (n & 1) { *lo = pc - n / 2; }
    else       { *lo = pc - n / 2 + ((b & 15) >= 8 ? 1 : 0); }
    *hi = *lo + n - 1;
}
#if MAX_LOCAL_PLAYERS > 1

static bool inOtherSquare(int cx, int cz, int n, int grow) {
    for (int i = 0; i < g_level.localCount(); i++) {
        int x0, x1, z0, z1;
        squareSpan(g_level.players[i]->x, n, &x0, &x1);
        squareSpan(g_level.players[i]->z, n, &z0, &z1);
        if (cx >= x0 - grow && cx <= x1 + grow && cz >= z0 - grow && cz <= z1 + grow) return true;
    }
    return false;
}
#else
static inline bool inOtherSquare(int, int, int, int) { return false; }
#endif
static inline bool colInRange(int cx, int cz, float camX, float camZ, float d2, float r2,
                              int ring, bool draw) {

    static float s_camX = 1e30f, s_camZ = 1e30f;
    static int s_n = -1, x0, x1, z0, z1;
    const int n = g_squareChunks - s_squareBackoff;
    if (camX != s_camX || camZ != s_camZ || n != s_n) {
        s_camX = camX; s_camZ = camZ; s_n = n;
        squareSpan(camX, n, &x0, &x1);
        squareSpan(camZ, n, &z0, &z1);
    }
    const int grow = ring - 1;
    if (cx < x0 - grow || cx > x1 + grow || cz < z0 - grow || cz > z1 + grow) return !draw && g_level.localCount() > 1 && inOtherSquare(cx, cz, n, grow);
    return !draw || g_fogCullDist <= 0.0f || d2 <= r2;
}

static float s_secDist = 0.0f;
static void secWindow(float camY, int* lo, int* hi) {
    extern int g_lowMemPsp;
    *lo = 0; *hi = N_SECTIONS - 1;
    if (!g_lowMemPsp) return;
    int p = (int)floorf(camY) >> 4;
    if (p < 0) p = 0; else if (p > N_SECTIONS - 1) p = N_SECTIONS - 1;
    const int k = (int)ceilf(s_secDist / SECTION_SY);
    if (p - k > 0) *lo = p - k;
    if (p + k < N_SECTIONS - 1) *hi = p + k;
}

static inline void colSections(int cx, int cz, int ring, int* lo, int* hi) {
    *lo = g_meshSecLo; *hi = g_meshSecHi;
#if MAX_LOCAL_PLAYERS > 1
    if (g_level.localCount() < 2) return;
    const int n = g_squareChunks - s_squareBackoff, grow = ring - 1;
    *lo = N_SECTIONS; *hi = -1;
    for (int i = 0; i < g_level.localCount(); i++) {
        const LocalPlayer* p = g_level.players[i];
        int x0, x1, z0, z1, a, b;
        squareSpan(p->x, n, &x0, &x1); squareSpan(p->z, n, &z0, &z1);
        if (cx < x0 - grow || cx > x1 + grow || cz < z0 - grow || cz > z1 + grow) continue;
        secWindow(p->y, &a, &b);
        if (a < *lo) *lo = a;
        if (b > *hi) *hi = b;
    }
#else
    (void)cx; (void)cz; (void)ring;
#endif
}

static inline float colDist2(const ChunkMesh* c, float camX, float camZ) {
    float dx = c->cx - camX, dz = c->cz - camZ, d2 = dx * dx + dz * dz;
#if MAX_LOCAL_PLAYERS > 1
    for (int i = 0; i < g_level.localCount() && g_level.localCount() > 1; i++) {
        dx = c->cx - g_level.players[i]->x; dz = c->cz - g_level.players[i]->z;
        const float e = dx * dx + dz * dz;
        if (e < d2) d2 = e;
    }
#endif
    return d2;
}

static inline bool colSeen(const ChunkMesh* c) { return g_level.localCount() < 2 && columnVisible(c); }

int seaCellQuarter(int cx, int cz) {
    unsigned int h = (unsigned int)cx * 73856093u ^ (unsigned int)cz * 19349663u;
    h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
    return (int)(h & 3u);
}

#if WORLD_SIZE_CHUNKS
static const int SEA_RING_N = WORLD_SIZE_CHUNKS + 2;
static unsigned char s_seaCol[WORLD_H];
static ChunkMesh s_seaTmpl;

static ChunkMesh s_seaRing[4 * (WORLD_SIZE_CHUNKS + 2) - 4];
static bool s_seaReady = false;
struct SeaCell { float d2; short cx, cz; short ring; };
static SeaCell s_seaCells[1024];
static int s_nSeaCells = 0;

static int seaRingIndex(int cx, int cz) {
    const int n = SEA_RING_N, x = cx - WORLD_MIN_CHUNK + 1, z = cz - WORLD_MIN_CHUNK + 1;
    if (x < 0 || z < 0 || x >= n || z >= n) return -1;
    if (z == 0)     return x;
    if (z == n - 1) return n + x;
    if (x == 0)     return 2 * n + (z - 1);
    if (x == n - 1) return 3 * n - 2 + (z - 1);
    return -1;
}

static bool seaSectionHasBlocks(int si) {
    for (int y = si * SECTION_SY; y < (si + 1) * SECTION_SY; y++)
        if (s_seaCol[y] != BLOCK_AIR) return true;
    return false;
}

static void seaOnEdgeBlockChanged(int x, int y, int z) {
    if (g_dimSplit && dimHasCeilingAt(x)) return;
    DimScope dim(0.0f);
    for (int dx = -1; dx <= 1; dx++)
    for (int dz = -1; dz <= 1; dz++) {
        const int r = seaRingIndex((x + dx) >> 4, (z + dz) >> 4);
        if (r < 0) continue;
        for (int dy = -1; dy <= 1; dy++) {
            const int yy = y + dy;
            if (yy >= 0 && yy < WORLD_H) s_seaRing[r].sec[yy / SECTION_SY].dirty = true;
        }
    }
}

static void seaRefresh(World* w) {

    DimScope dim(0.0f);
    unsigned char col[WORLD_H];
    int sky;
    activeBorderColumn(col, &sky);
    const bool colChanged = !s_seaReady || !g_seaColumn || memcmp(col, s_seaCol, WORLD_H) != 0 || sky != g_edgeSkyFromY;
    static int s_remeshAll = 0;
    const bool rulesChanged = s_remeshAll != g_remeshAll;
    s_remeshAll = g_remeshAll;

    if (colChanged || rulesChanged) {
        memcpy(s_seaCol, col, WORLD_H);
        g_edgeSkyFromY = sky;
        g_seaColumn    = s_seaCol;
        g_onEdgeBlockChanged = seaOnEdgeBlockChanged;

        const int nRing = (int)(sizeof(s_seaRing) / sizeof(s_seaRing[0]));
        for (int si = 0; si < N_SECTIONS; si++) {
            if (colChanged) streamFreeSection(&s_seaTmpl.sec[si]);
            s_seaTmpl.sec[si].dirty = true;
            for (int r = 0; r < nRing; r++) {
                if (colChanged) streamFreeSection(&s_seaRing[r].sec[si]);
                s_seaRing[r].sec[si].dirty = true;
            }
        }

        if (colChanged) {
            for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) {
                const LevelChunk* sl = &w->slots[i];
                if (!sl->resident) continue;
                if (sl->x != WORLD_MIN_CHUNK && sl->z != WORLD_MIN_CHUNK &&
                    sl->x != WORLD_MAX_CHUNK - 1 && sl->z != WORLD_MAX_CHUNK - 1) continue;
                for (int si = 0; si < N_SECTIONS; si++) w->chunks[i].sec[si].dirty = true;
            }
        }
        s_seaReady = true;
    }
}

static void seaReleaseFar(float camX, float camZ, float dist) {
    const float keep = dist + 2 * CHUNK_SX;
    const int nRing = (int)(sizeof(s_seaRing) / sizeof(s_seaRing[0]));
    for (int r = 0; r < nRing; r++) {
        ChunkMesh* m = &s_seaRing[r];
        float dx = m->ox + 8 - camX, dz = m->oz + 8 - camZ;
        if (dx * dx + dz * dz <= keep * keep) continue;
        bool others = false;
        for (int i = 0; i < g_level.localCount() && g_level.localCount() > 1; i++) {
            dx = m->ox + 8 - g_level.players[i]->x; dz = m->oz + 8 - g_level.players[i]->z;
            others |= dx * dx + dz * dz <= keep * keep;
        }
        if (others) continue;
        for (int si = 0; si < N_SECTIONS; si++) {
            ChunkSection* sec = &m->sec[si];
            if (!(sec->vertexCount || sec->waterCount || sec->leavesCount || sec->noMipCount)) continue;
            streamFreeSection(sec);
            sec->dirty = true;
        }
    }
}

static void seaCollect(const World* w, float camX, float camZ, float dist) {
    s_nSeaCells = 0;
    if (!s_seaReady || (g_dimSplit && dimHasCeiling())) return;

    {
        static struct At { int cx, cz, frame; } s_at[MAX_LOCAL_PLAYERS];
        At& at = s_at[currentPlayerSlot()];
        const int ccx = (int)floorf(camX) >> 4, ccz = (int)floorf(camZ) >> 4;
        if (ccx != at.cx || ccz != at.cz || (at.frame++ & 15) == 0) {
            at.cx = ccx; at.cz = ccz;
            seaReleaseFar(camX, camZ, dist);
        }
    }
    for (int si = 0; si < N_SECTIONS; si++) {
        ChunkSection* s = &s_seaTmpl.sec[si];

        if (s->dirty && !dimHasCeiling() && edgeSectionVisible(s_seaCol, si)) {
            s_seaTmpl.ox = s_seaTmpl.oz = (WORLD_MAX_CHUNK + 8) * CHUNK_SX;
            chunkBuildSection(&s_seaTmpl, w, si);
        }
    }
    const float d2max = dist * dist;
    const int cx0 = (int)floorf((camX - dist) / CHUNK_SX) - 1, cx1 = (int)floorf((camX + dist) / CHUNK_SX) + 1;
    const int cz0 = (int)floorf((camZ - dist) / CHUNK_SZ) - 1, cz1 = (int)floorf((camZ + dist) / CHUNK_SZ) + 1;
    int ringBuilds = 2;
    for (int cx = cx0; cx <= cx1; cx++)
    for (int cz = cz0; cz <= cz1; cz++) {
        if (worldChunkInBounds(cx, cz)) continue;
        float dx = cx * CHUNK_SX + 8 - camX, dz = cz * CHUNK_SZ + 8 - camZ;
        float d2 = dx * dx + dz * dz;
        if (!colInRange(cx, cz, camX, camZ, d2, d2max, 1, true)) continue;
        const int ring = seaRingIndex(cx, cz);
        ChunkMesh* m = ring >= 0 ? &s_seaRing[ring] : &s_seaTmpl;
        m->ox = cx * CHUNK_SX; m->oz = cz * CHUNK_SZ;

        const int ecx = cx < WORLD_MIN_CHUNK ? WORLD_MIN_CHUNK : (cx >= WORLD_MAX_CHUNK ? WORLD_MAX_CHUNK - 1 : cx);
        const int ecz = cz < WORLD_MIN_CHUNK ? WORLD_MIN_CHUNK : (cz >= WORLD_MAX_CHUNK ? WORLD_MAX_CHUNK - 1 : cz);
        if (ring >= 0 && worldChunkReady(w, ecx, ecz) && !worldSlotBusy(worldSlot(w, ecx, ecz))) {
            for (int si = 0; si < N_SECTIONS && ringBuilds > 0; si++) {
                if (!m->sec[si].dirty || !seaSectionHasBlocks(si)) continue;
                if (si < g_meshSecLo || si > g_meshSecHi) continue;
                chunkBuildSection(m, w, si);
                ringBuilds--;
            }
        }
        if (!columnVisible(m)) continue;
        if (s_nSeaCells == (int)(sizeof(s_seaCells) / sizeof(s_seaCells[0]))) return;
        s_seaCells[s_nSeaCells].d2 = d2;
        s_seaCells[s_nSeaCells].cx = (short)cx;
        s_seaCells[s_nSeaCells].cz = (short)cz;
        s_seaCells[s_nSeaCells].ring = (short)ring;
        s_nSeaCells++;
    }
}

const ChunkSection* seaSectionAt(int cx, int cz, int si, int* quarter) {
    *quarter = 0;
    if (!s_seaReady || worldChunkInBounds(cx, cz) || (g_dimSplit && dimHasCeiling())) return 0;
    const int ring = seaRingIndex(cx, cz);
    const ChunkSection* s = ring >= 0 ? &s_seaRing[ring].sec[si] : &s_seaTmpl.sec[si];
    if (!(s->vertexCount || s->waterCount || s->leavesCount || s->noMipCount)) return 0;
    if (ring < 0 && edgeColumnTopRotates(s_seaCol)) *quarter = seaCellQuarter(cx, cz);
    return s;
}

static void seaDraw(bool water) {
    for (int i = 0; i < s_nSeaCells; i++) {
        const SeaCell& cell = s_seaCells[i];
        const bool ring = cell.ring >= 0;
        ChunkMesh* m = ring ? &s_seaRing[cell.ring] : &s_seaTmpl;
        for (int si = 0; si < N_SECTIONS; si++) {
            ChunkSection* s = &m->sec[si];
            if (!(water ? s->waterCount : s->vertexCount)) continue;
            if (water && nearPatchOwnsWater(s, cell.cx * CHUNK_SX, cell.cz * CHUNK_SZ)) continue;

            if (ring) {
                m->ox = cell.cx * CHUNK_SX; m->oz = cell.cz * CHUNK_SZ;
                if (!sectionVisible(m, s)) continue;
            } else {
                s->ox = cell.cx * CHUNK_SX;
                s->oz = cell.cz * CHUNK_SZ;
                if (edgeColumnTopRotates(s_seaCol)) g_chunkDrawQuarter = seaCellQuarter(cell.cx, cell.cz);
            }
            if (water) chunkDrawWaterSection(s); else chunkDrawSection(s);
            g_chunkDrawQuarter = 0;
        }
    }
}
#else
const ChunkSection* seaSectionAt(int, int, int, int* quarter) { *quarter = 0; return 0; }
#endif

bool worldColumnDrawn(const World* w, float x, float z) {
    int cx = ((int)floorf(x)) >> 4, cz = ((int)floorf(z)) >> 4;
    if (!worldChunkReady(w, cx, cz)) return false;
    return worldMesh(w, cx, cz)->drawn;
}

static bool s_meshPressure = false;
unsigned int g_meshBytes = 0, g_meshBytesPeak = 0;

#if defined(PLATFORM_XBOX) || defined(PLATFORM_GC)
#define SQUARE_FITS 1
#else
#define SQUARE_FITS 0
#endif
#if SQUARE_FITS

static int s_drawnDropped = 0;
static void squareFit(unsigned drawnBytes, unsigned pool) {
    static unsigned s_calm = 0;
    s_calm++;
    if (s_drawnDropped >= 8) {
        s_drawnDropped = 0; s_calm = 0;
#if defined(PLATFORM_GC)
        const int least = 3;
#else
        const int least = 4;
#endif
        if (g_squareChunks - s_squareBackoff > least) s_squareBackoff++;
    } else if (s_calm >= 300) {
        s_calm = 0; s_drawnDropped = 0;
        const unsigned n = g_squareChunks - s_squareBackoff;
        if (s_squareBackoff && drawnBytes / (n * n) * ((n + 1) * (n + 1)) < pool / 10 * 8) s_squareBackoff--;
    }
    const float reach = (g_squareChunks - s_squareBackoff) * 8.0f - 8.0f;
    g_viewDistEff = s_squareBackoff && reach < s_lastSlider ? reach : s_lastSlider;
}

#endif
#if defined(PLATFORM_XBOX)

static void leafBandStep(World* w, float camX, float camZ) {
    extern int g_fancyGraphics, g_fancyLeaves;
    if (!g_fancyGraphics || !g_fancyLeaves) return;
    for (int i = 0; i < w->slotN * w->slotN; i++) {
        if (!w->slots[i].resident || worldSlotBusy(&w->slots[i])) continue;
        ChunkMesh* c = &w->chunks[i];
        const float d2 = colDist2(c, camX, camZ);
        if (d2 > 24.0f * 24.0f && d2 < 40.0f * 40.0f) continue;
        const bool cull = d2 >= 40.0f * 40.0f;
        for (int si = 0; si < N_SECTIONS; si++) {
            ChunkSection* s = &c->sec[si];
            if (!s->noMipCount || s->dirty || s->leavesCullBand == cull) continue;
            bool leaves = false;
            for (int y = si * SECTION_SY; y < (si + 1) * SECTION_SY && !leaves; y++)
                for (int k = 0; k < 256 && !leaves; k++)
                    leaves = isLeaf(worldBlock(w, c->ox + (k & 15), y, c->oz + (k >> 4)));
            if (leaves) s->dirty = true; else s->leavesCullBand = cull;
        }
    }
}
#endif

bool worldEditRetryPending();
static void meshBudgetStep(World* w, float camX, float camZ) {
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX) || defined(PLATFORM_PSP) || \
    (defined(PLATFORM_PS2) && !defined(ALLOC_TRACE))
    void* chunkMeshBorrowOrAsk(size_t n);
    lightReserve(w, chunkMeshBorrowOrAsk);
#else
    lightReserve(w, 0);
#endif
    extern int g_lowMemHeap;

#if !defined(PLATFORM_PS2) && !defined(PLATFORM_XBOX)

    const unsigned int pool   = g_lowMemHeap ? chunkMeshPoolBytes() : 0;
#else
    const unsigned int pool   = chunkMeshPoolBytes();
#endif
    const unsigned int TARGET = pool ? pool - (512u << 10) : g_lowMemHeap ? 11u << 20 : ~0u;
    const unsigned int HARD   = pool ? pool : g_lowMemHeap ? 12u << 20 : ~0u;
    const float KEEP = 16.0f;

    unsigned int bytes = 0;
    bool spilled = false;
#if SQUARE_FITS
    unsigned int drawnBytes = 0;
#endif
    for (int i = 0; i < w->slotN * w->slotN; i++) {
#if SQUARE_FITS
        const unsigned int before = bytes;
#endif
        for (int si = 0; si < N_SECTIONS; si++) {
            const ChunkSection* s = &w->chunks[i].sec[si];
            bytes += chunkSectionBytes(s);
            if (!spilled && chunkSectionInHeap(s)) spilled = true;
        }
#if SQUARE_FITS
        if (bytes != before && w->slots[i].resident && colInRange(w->chunks[i].ox >> 4, w->chunks[i].oz >> 4, camX, camZ, 0.0f, 0.0f, 1, false))
            drawnBytes += bytes - before;
#endif
    }
    g_meshSpilled = spilled;
    g_meshBytes = bytes;
    if (bytes > g_meshBytesPeak) g_meshBytesPeak = bytes;
#if SQUARE_FITS
    squareFit(drawnBytes, pool);
#endif

    static bool s_waiting = false;
    static int s_wantFrames = 0;
    bool want = chunkMeshPoolWant() != 0;
    s_wantFrames = want ? s_wantFrames + 1 : 0;

    if (s_wantFrames > 15) { chunkMeshPoolForget(); want = false; s_wantFrames = 0; }
    if (s_waiting && !want)
        for (int i = 0; i < w->slotN * w->slotN; i++)
            for (int si = 0; si < N_SECTIONS; si++) w->chunks[i].sec[si].oomFrame = 0;
    s_waiting = want;

    const bool headroom = pool && chunkMeshPoolLargest() < (448u << 10);
    const bool hard = bytes >= HARD || want || headroom || chunkMeshHeapLow();

    s_meshPressure = pool ? want : hard || bytes >= TARGET || chunkMeshHeapTight();
    if (!hard) return;

    int freed = 0;
    for (int i = 0; i < w->slotN * w->slotN && freed < 8; i++)
        for (int si = 0; si < N_SECTIONS; si++) {
            ChunkSection* s = &w->chunks[i].sec[si];
            if (chunkSectionBytes(s) && !(s->vertexCount | s->waterCount | s->leavesCount | s->noMipCount)) {
                chunkSectionFreeLayers(s);
                freed++;
            }
        }
    if (freed) return;

    const bool desperate = want || chunkMeshHeapLow();

    const bool heapOnly = pool && chunkMeshHeapLow() && !want && !headroom && bytes < HARD;
    for (int k = worldEditRetryPending() ? 12 : 4; k > 0; k--) {
        ChunkSection* far = 0;
        float farD2 = -1.0f;
        bool farDrawn = true;
        for (int i = 0; i < w->slotN * w->slotN; i++) {
            if (!w->slots[i].resident || worldSlotBusy(&w->slots[i])) continue;
            ChunkMesh* c = &w->chunks[i];
            const float d2 = colDist2(c, camX, camZ);
            const bool square = colInRange(c->ox >> 4, c->oz >> 4, camX, camZ, d2, 0.0f, 1, false);
            const bool spare = square && (!desperate || d2 <= KEEP * KEEP || colSeen(c));
            int lo, hi;
            colSections(c->ox >> 4, c->oz >> 4, 1, &lo, &hi);
            for (int si = 0; si < N_SECTIONS; si++) {
                const bool drawn = square && si >= lo && si <= hi;
                if (drawn && spare) continue;
                if (drawn != farDrawn ? drawn : d2 <= farD2) continue;
                ChunkSection* s = &c->sec[si];
                if (heapOnly && !chunkSectionInHeap(s)) continue;
                if (s->mesh || s->water || s->leaves || s->noMip) { far = s; farD2 = d2; farDrawn = drawn; }
            }
        }
        if (!far) return;
        streamFreeSection(far);
#if SQUARE_FITS
        if (farDrawn) s_drawnDropped++;
#endif
        profAdd(PROFC_MESHEVICT, 1);
    }
}

#if defined(PLATFORM_3DS)
#define FAST_LOAD true
#else
#define FAST_LOAD false
#endif
#if PROF
int g_profWaiting = 0;
#endif
#if defined(PLATFORM_3DS)

static struct { const World* w; float x, y, z, dist; } s_step;
static bool s_stepWanted = false, s_stepDone = false;
void worldRebuildAhead() {
    if (!s_stepWanted) return;
    s_stepWanted = s_stepDone = false;
    worldRebuildStep(s_step.w, s_step.x, s_step.y, s_step.z, s_step.dist);
    s_stepWanted = false;
    s_stepDone = true;
}
#endif
void worldRebuildStep(const World* cw, float camX, float camY, float camZ, float viewDist) {
    World* w = (World*)cw;
#if defined(PLATFORM_3DS)
    s_step = { cw, camX, camY, camZ, viewDist };
    s_stepWanted = true;
    if (s_stepDone) { s_stepDone = false; return; }
#endif

    chunkMeshHeapProbe();
    meshBudgetStep(w, camX, camZ);
#if defined(PLATFORM_XBOX)
    leafBandStep(w, camX, camZ);
#endif

    s_secDist = viewDist;
    secWindow(camY, &g_meshSecLo, &g_meshSecHi);
#if MAX_LOCAL_PLAYERS > 1

    for (int i = 0; i < g_level.localCount() && g_level.localCount() > 1; i++) {
        int lo, hi;
        secWindow(g_level.players[i]->y, &lo, &hi);
        if (lo < g_meshSecLo) g_meshSecLo = lo;
        if (hi > g_meshSecHi) g_meshSecHi = hi;
    }
#endif

#if WORLD_SIZE_CHUNKS
    seaRefresh(w);
#endif

    profBegin(PROF_STREAM);
    extern volatile int g_powerSuspended;
    const unsigned int tStream = sysTimeUs();
    const float* other = 0;
#if MAX_LOCAL_PLAYERS == 1
    enum { nOthers = 1 };
#else
    float second[NET_GUESTS * 2];
    int nOthers = 1;
    if (g_netHost) {
        nOthers = 0;
        for (int i = 1; i < g_level.playerCount; i++, nOthers++) { second[nOthers * 2] = g_level.players[i]->x; second[nOthers * 2 + 1] = g_level.players[i]->z; }
        if (nOthers) other = second;
    } else if (g_level.playerCount > 1) {
        const LocalPlayer* p = g_level.players[g_level.localCount() < 2 || (g_level.players[0]->x == camX && g_level.players[0]->z == camZ)];
        second[0] = p->x; second[1] = p->z; other = second;
    }
#endif
    if (!g_powerSuspended) profAdd(PROFC_STREAMIN, worldStream(w, camX, camZ, FAST_LOAD ? 6 : 4, other, nOthers));
#if NET_GUESTS > 1

    while (nOthers > 1 && other && worldStreamComing() && sysTimeUs() - tStream < 10000) {
        sysSleepUs(100);
        worldStream(w, camX, camZ, 4, other, nOthers);
    }
#endif
    tutorial::releaseIdle(tStream);
    const unsigned int streamUs = sysTimeUs() - tStream;
    profEnd(PROF_STREAM);

    static const unsigned int STREAM_HEAVY_US = 6000;
    const bool streamHeavy = streamUs >= STREAM_HEAVY_US;

    profBegin(PROF_LIGHT);
    {
        const bool prevSim = w->simTick;
        w->simTick = true;
        worldUpdateLights(w);
        w->simTick = prevSim;
    }
    profEnd(PROF_LIGHT);
    profBegin(PROF_REBUILD);

    static const int MAX_HELD_FRAMES = 12;
    static int s_heldFrames = 0;

    bool lightSettling = !w->lightQueue.empty() && s_heldFrames < MAX_HELD_FRAMES;
    if (w->lightQueue.empty()) s_heldFrames = 0;
    else if (lightSettling) s_heldFrames++;
    profAdd(PROFC_LIGHTQ, (int)w->lightQueue.size());
    if (lightSettling) profAdd(PROFC_LHELD, 1);

    static int s_editQuiet = 0;
    s_editQuiet = worldEditQueueDepth() > 0 ? 0 : s_editQuiet + 1;

    worldDrainPlayerEdits(w, (lightSettling || streamHeavy) ? 0 : 6);

    lightCompactStep(w);

    if (lightSettling) {

    } else {

    static const int MAX_CAND = 48;

    static const unsigned int TIME_BUDGET_US = 2000;
    float buildD2 = viewDist * viewDist;

    profBegin(PROF_RSCAN);
    struct Cand { ChunkMesh* c; int si; float d; } cand[MAX_CAND];
    int nc = 0; float worst = 1e30f;
    for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) {
        if (!w->slots[i].resident || worldSlotBusy(&w->slots[i])) continue;
        ChunkMesh* c = &w->chunks[i];
        float dx = c->cx - camX, dz = c->cz - camZ;
        float hd = dx * dx + dz * dz;
        if (!colInRange(c->ox >> 4, c->oz >> 4, camX, camZ, hd, buildD2, 1, false)) continue;

        if (!worldChunkMeshable(w, w->slots[i].x, w->slots[i].z)) continue;
        if (s_meshPressure && g_level.localCount() < 2 && !columnVisible(c)) continue;
        if (nc == MAX_CAND && hd >= worst) continue;
        int lo, hi;
        colSections(c->ox >> 4, c->oz >> 4, 1, &lo, &hi);
        for (int si = lo; si <= hi; si++) {
            if (!c->sec[si].dirty) continue;

            if (c->sec[si].oomFrame && g_renderer.FrameId() - c->sec[si].oomFrame < 60) continue;
            float dy = (float)(si * SECTION_SY + SECTION_SY / 2) - camY;
            float wd = hd + dy * dy * 4.0f;
            if (nc < MAX_CAND) {
                int j = nc++;
                for (; j > 0 && cand[j-1].d > wd; j--) cand[j] = cand[j-1];
                cand[j].c = c; cand[j].si = si; cand[j].d = wd;
                worst = cand[nc-1].d;
            } else if (wd < worst) {
                int j = MAX_CAND - 1;
                for (; j > 0 && cand[j-1].d > wd; j--) cand[j] = cand[j-1];
                cand[j].c = c; cand[j].si = si; cand[j].d = wd;
                worst = cand[MAX_CAND-1].d;
            }
        }
    }
    profEnd(PROF_RSCAN);

    {
        static unsigned s_fairFrame = 0;
        if ((++s_fairFrame & 1) && nc > 1)
            for (int a = 0, b = nc - 1; a < b; a++, b--) { Cand t = cand[a]; cand[a] = cand[b]; cand[b] = t; }
    }
    profBegin(PROF_RBUILD);
    unsigned int tStart = sysTimeUs();
    int built = 0;
#if PROF
    g_profWaiting = nc;
#endif
    if (streamHeavy && !FAST_LOAD) nc = 0;

    if (chunkMeshAsyncOn()) {
        built = chunkMeshAsyncCollect(w);

        extern bool g_playerEditFrame;
        static int s_sinceBurst = 100;
        s_sinceBurst = g_playerEditFrame ? 0 : s_sinceBurst + 1;
        g_playerEditFrame = false;
#if defined(PLATFORM_3DS)
        const int hold = 0;
#else
        const int hold = 8;
#endif
        if (chunkMeshAsyncIdle() && nc > 0 && s_sinceBurst > hold) {
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
            for (int k = 0; k < nc && chunkMeshAsyncIdle(); k++) chunkMeshAsyncDispatch(cand[k].c, w, cand[k].si);
#else
            chunkMeshAsyncDispatch(cand[0].c, w, cand[0].si);
#endif
        }
        nc = 0;
    }
    for (int k = 0; k < nc; k++) {
        chunkBuildSection(cand[k].c, w, cand[k].si);
        built++;
        if (sysTimeUs() - tStart >= TIME_BUDGET_US) break;
    }
    profAdd(PROFC_SECTIONS, built);
    profEnd(PROF_RBUILD);
    }
    profEnd(PROF_REBUILD);
}

void worldDraw(const World* cw, float camX, float camY, float camZ, float viewDist, const Texture* terrain) {
    World* w = (World*)cw;
#if PROF
    {
        void chunkMeshBench(const World* w, float camX, float camZ);
        static int s_benchFrames = 0;
        if (++s_benchFrames == 600) {
            FILE* on = fopen(assetPath("meshbench.on"), "r");
            if (on) { fclose(on); chunkMeshBench(w, camX, camZ); }
        }
    }
#endif

    if (g_meshOOM) {
        g_meshOOM = 0;
#if SQUARE_FITS
        s_oomFrames = -1;
#endif
        if (++s_oomFrames >= OOM_FRAMES_BEFORE_BACKOFF) {
            s_oomFrames = 0;

            if (g_squareChunks - s_squareBackoff > 2) s_squareBackoff++;
        }
    } else if (s_oomFrames > 0) {
        s_oomFrames--;
    }

#if MAX_LOCAL_PLAYERS > 1
    if (g_level.localCount() > 1) {
        const LocalPlayer* p = g_level.players[g_renderer.FrameId() & 1];
        if (!gameFrozen() && g_level.currentPlayerIdx() == 0) worldRebuildStep(w, p->x, p->y, p->z, viewDist);
    } else
#endif
    if (!gameFrozen()) worldRebuildStep(w, camX, camY, camZ, viewDist);

    nearPatchRefresh(w);

    profBegin(PROF_CULL);

    float keepD2 = (viewDist + 32.0f) * (viewDist + 32.0f);
    const int keepLo = g_meshSecLo - 1, keepHi = g_meshSecHi + 1;

    static int s_keys[MAX_LOCAL_PLAYERS][6], s_kFrames[MAX_LOCAL_PLAYERS];
    int* const s_key = s_keys[currentPlayerSlot()];
    int& s_kFrame = s_kFrames[currentPlayerSlot()];
    int key[6];
    squareSpan(camX, g_squareChunks - s_squareBackoff, &key[0], &key[1]);
    squareSpan(camZ, g_squareChunks - s_squareBackoff, &key[2], &key[3]);
    key[4] = keepLo; key[5] = keepHi;
    const bool keepMoved = memcmp(key, s_key, sizeof key) != 0 || (s_kFrame++ & 15) == 0;
    memcpy(s_key, key, sizeof key);
    if (keepMoved)
    for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) {
        if (!w->slots[i].resident || worldSlotBusy(&w->slots[i])) continue;
        ChunkMesh* c = &w->chunks[i];
        float dx = c->cx - camX, dz = c->cz - camZ;
        const bool far = !colInRange(c->ox >> 4, c->oz >> 4, camX, camZ, dx * dx + dz * dz, keepD2, 2, false);
        int lo, hi;
        colSections(c->ox >> 4, c->oz >> 4, 2, &lo, &hi);
        for (int si = 0; si < N_SECTIONS; si++) {
            if (!far && si >= lo - 1 && si <= hi + 1) continue;
            ChunkSection* s = &c->sec[si];
            if (s->mesh || s->water || s->leaves || s->noMip) streamFreeSection(s);
        }
    }

    float maxD2 = drawCull(viewDist) * drawCull(viewDist);

    g_nVisChunks = 0;
    for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) {
        ChunkMesh* c = &w->chunks[i];

        if (!w->slots[i].resident || worldSlotBusy(&w->slots[i])) {
            c->drawn = false;
            if (!c->allHidden)
                for (int si = 0; si < N_SECTIONS; si++) c->sec[si].visible = false;
            c->allHidden = true;
            continue;
        }
        float dx = c->cx - camX, dz = c->cz - camZ;
        const bool inRange = colInRange(c->ox >> 4, c->oz >> 4, camX, camZ, dx * dx + dz * dz, maxD2, 1, true);
        bool off = (!inRange || !columnVisible(c));

        c->drawn = inRange;

        if (off && c->allHidden) continue;
        for (int si = 0; si < N_SECTIONS; si++) {
            ChunkSection* s = &c->sec[si];
            s->visible = off ? false : sectionVisible(c, s);
        }
        c->allHidden = off;
        if (!off) g_visChunks[g_nVisChunks++] = c;
    }
#if defined(PLATFORM_PSP)

    {
        static unsigned char seen[CAVE_W][CAVE_W];
        const int ecx = (int)floorf(g_frustumEye[0]) >> 4, ecz = (int)floorf(g_frustumEye[2]) >> 4;
        int r = 0;
        for (int i = 0; i < g_nVisChunks; i++) {
            const int dx = abs((g_visChunks[i]->ox >> 4) - ecx), dz = abs((g_visChunks[i]->oz >> 4) - ecz);
            if (dx > r) r = dx;
            if (dz > r) r = dz;
        }
        if (r <= CAVE_R) {
            caveWalk(seen, r, (int)floorf(g_frustumEye[1]) >> 4, [&](int dx, int dz, int sy) -> const unsigned char* {
                const int cx = ecx + dx, cz = ecz + dz;
                if (!worldChunkInBounds(cx, cz)) return 0;
                const LevelChunk* lc = worldSlot(w, cx, cz);
                if (!lc->resident || !lc->isAt(cx, cz) || worldSlotBusy(lc)) return 0;
                const ChunkMesh* c = worldMesh(w, cx, cz);
                return c->sec[sy].dirty || chunkMeshAsyncBuilding(c, sy) ? 0 : c->sec[sy].link;
            });
            for (int i = 0; i < g_nVisChunks; i++) {
                ChunkMesh* c = g_visChunks[i];
                const int bits = seen[(c->ox >> 4) - ecx + CAVE_R][(c->oz >> 4) - ecz + CAVE_R];
                for (int si = 0; si < N_SECTIONS; si++) if (!(bits >> si & 1)) c->sec[si].visible = false;
            }
        }
    }
#endif
#if WORLD_SIZE_CHUNKS
    seaCollect(w, camX, camZ, drawCull(viewDist));
#endif
    profEnd(PROF_CULL);

    int nOpaque = 0;
    for (int i = 0; i < g_nVisChunks; i++) {
        const ChunkMesh* c = g_visChunks[i];
        float dx = c->cx - camX, dz = c->cz - camZ;
        for (int si = 0; si < N_SECTIONS; si++) {
            const ChunkSection* s = &c->sec[si];
            if (s->vertexCount == 0 || !s->visible) continue;
            float dy = (float)(si * SECTION_SY + SECTION_SY / 2) - camY;
            g_opaqueList[nOpaque].d2 = dx * dx + dy * dy + dz * dz;
            g_opaqueList[nOpaque].s = s;
            nOpaque++;
        }
    }
    qsort(g_opaqueList, nOpaque, sizeof(OpaqueSec), cmpOpaqueAsc);
    g_renderer.StateSetAlphaTestEnable(false);

    extern int g_noMipmap;
    bool distMip = !g_noMipmap && terrain && terrain->mipCount > 0;
    s_terrainMipCount = terrain ? terrain->mipCount : 0;

    if (terrain) {
        if (g_noMipmap) textureBindNoMip(terrain);
        else            textureBind(terrain);
    }
    if (distMip) mipSlope();

    chunkLightBegin(cw->lightningBoltTime > 0);
    for (int i = 0; i < nOpaque; i++) chunkDrawSection(g_opaqueList[i].s);
#if WORLD_SIZE_CHUNKS
    seaDraw(false);
#endif

    if (nearPatchHas(NEAR_PATCH_OPAQUE)) nearPatchDraw(NEAR_PATCH_OPAQUE);
    if (distMip) textureMipAuto();
    g_renderer.StateSetAlphaTestEnable(true);

    if (terrain) {
        bool any = false;
        const auto bindCutout = [&]() {
            if (any) return;
            if (distMip) {
                textureBind(terrain);
                g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST_MIPMAP_LINEAR, Renderer::TEXFILTER_NEAREST);

                mipSlope();
            } else {
                textureBindNoMip(terrain);
            }
            any = true;
        };
        for (int i = 0; i < g_nVisChunks; i++) {
            const ChunkMesh* c = g_visChunks[i];
            for (int si = 0; si < N_SECTIONS; si++) {
                const ChunkSection* s = &c->sec[si];
                if (s->noMipCount == 0 || !s->visible) continue;
                bindCutout();
                chunkDrawNoMipSection(s, g_eyeInLava ? NOMIP_NO_LAVA : NOMIP_ALL);
            }
        }

        bindCutout();
        redstoneDynamicDraw(w, g_visChunks, g_nVisChunks);

        if (nearPatchHas(NEAR_PATCH_CUTOUT) || (!g_eyeInLava && nearPatchHas(NEAR_PATCH_LAVA))) {
            bindCutout();
            nearPatchDraw(NEAR_PATCH_CUTOUT);
            if (!g_eyeInLava) nearPatchDraw(NEAR_PATCH_LAVA);
        }

        g_renderer.StateSetFaceCull(false);
        for (int i = 0; i < g_nVisChunks; i++) {
            const ChunkMesh* c = g_visChunks[i];
            for (int si = 0; si < N_SECTIONS; si++) {
                const ChunkSection* s = &c->sec[si];
                if (s->noMipLavaStart == s->noMipPlantStart || !s->visible) continue;
                bindCutout();
                chunkDrawNoMipSection(s, NOMIP_PLANTS);
            }
        }
        if (nearPatchHas(NEAR_PATCH_PLANTS)) { bindCutout(); nearPatchDraw(NEAR_PATCH_PLANTS); }
        g_renderer.StateSetFaceCull(true);

        if (g_eyeInLava) {

            if (distMip) g_renderer.StateSetTextureLodConst(0.0f);
            g_renderer.StateSetFrontFaceCCW(false);
            for (int i = 0; i < g_nVisChunks; i++) {
                const ChunkMesh* c = g_visChunks[i];
                for (int si = 0; si < N_SECTIONS; si++) {
                    const ChunkSection* s = &c->sec[si];
                    if (s->noMipCount == 0 || !s->visible) continue;
                    chunkDrawNoMipSection(s, NOMIP_LAVA);
                }
            }
            nearPatchDraw(NEAR_PATCH_LAVA);
            g_renderer.StateSetFrontFaceCCW(true);
        }
        if (distMip) textureMipAuto();
        if (any) {
            extern int g_noMipmap;
            if (g_noMipmap) textureBindNoMip(terrain);
            else textureBind(terrain);
        }
    }

    extern int g_fancyGraphics, g_fancyLeaves;
    static int s_prevLeafMode = -1;
    int leafMode = g_fancyGraphics | (g_fancyLeaves << 1);
    if (leafMode != s_prevLeafMode) {
        s_prevLeafMode = leafMode;
        for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) {
            ChunkMesh* c = &w->chunks[i];
            for (int si = 0; si < N_SECTIONS; si++) {
                ChunkSection* s = &c->sec[si];
                if (s->leavesCount || s->noMipCount) s->dirty = true;
            }
        }
    }

    if (distMip) {
        g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST_MIPMAP_LINEAR, Renderer::TEXFILTER_NEAREST);
        mipSlope();
    }
    g_renderer.StateSetAlphaTestEnable(true);
    for (int i = 0; i < g_nVisChunks; i++) {
        const ChunkMesh* c = g_visChunks[i];
        for (int si = 0; si < N_SECTIONS; si++) {
            const ChunkSection* s = &c->sec[si];
            if (s->leavesCount == 0 || !s->visible) continue;
            chunkDrawLeavesSection(s);
        }
    }

    if (nearPatchHas(NEAR_PATCH_LEAVES)) nearPatchDraw(NEAR_PATCH_LEAVES);

    if (distMip) {
        g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST_MIPMAP_LINEAR, Renderer::TEXFILTER_NEAREST);
        textureMipAuto();
    }

    chunkLightEnd();

    g_renderer.ListSync();
    g_renderer.DebugCheckState(Renderer::PHASE_TERRAIN);
}

struct WaterSec { float d2; const ChunkSection* s; };
static WaterSec g_waterList[WORLD_CHUNKS_X * WORLD_CHUNKS_Z * N_SECTIONS];

static int cmpWaterDesc(const void* a, const void* b) {
    float da = ((const WaterSec*)a)->d2, db = ((const WaterSec*)b)->d2;
    return (da < db) - (da > db);
}

void worldDrawWater(const World* w, float camX, float camY, float camZ, float viewDist) {

    float maxD2 = drawCull(viewDist) * drawCull(viewDist);

    int cnt = 0;
    for (int i = 0; i < g_nVisChunks; i++) {
        const ChunkMesh* c = g_visChunks[i];
        float dx = c->cx - camX, dz = c->cz - camZ;
        if (!colInRange(c->ox >> 4, c->oz >> 4, camX, camZ, dx * dx + dz * dz, maxD2, 1, true)) continue;
        for (int si = 0; si < N_SECTIONS; si++) {
            const ChunkSection* s = &c->sec[si];
            if (s->waterCount == 0 || !s->visible) continue;
            if (nearPatchOwnsWater(s, s->ox, s->oz)) continue;
            float scy = (float)(si * SECTION_SY + SECTION_SY / 2);
            float dy = scy - camY;
            g_waterList[cnt].d2 = dx * dx + dy * dy + dz * dz;
            g_waterList[cnt].s = s;
            cnt++;
        }
    }

    qsort(g_waterList, cnt, sizeof(WaterSec), cmpWaterDesc);

    extern int g_noMipmap;
    bool distMip = !g_noMipmap && s_terrainMipCount > 0;
    if (distMip) mipSlope();
    chunkLightBegin(w->lightningBoltTime > 0);

#if defined(PLATFORM_PSP)

    g_renderer.StateSetDepthBias(-2);
#endif
    for (int pass = 0; pass < 2; pass++) {
        if (pass == 0) {
            g_renderer.StateSetDepthWrite(true);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0, 0xFFFFFFFF);
        } else {
            g_renderer.StateSetDepthWrite(false);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        }
#if WORLD_SIZE_CHUNKS

    seaDraw(true);
#endif
    for (int i = 0; i < cnt; i++) chunkDrawWaterSection(g_waterList[i].s);

    if (nearPatchHas(NEAR_PATCH_WATER)) nearPatchDraw(NEAR_PATCH_WATER);
    }
#if defined(PLATFORM_PSP)
    g_renderer.StateSetDepthBias(0);
#endif
    if (distMip) textureMipAuto();
    chunkLightEnd();
    g_renderer.ListSync();
    g_renderer.DebugCheckState(Renderer::PHASE_WATER);
}
