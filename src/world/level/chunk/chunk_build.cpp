#include "render/render_manager.h"
#include "platform/sys.h"
#include "client/renderer/level/cave_cull.h"
#include "world/level/chunk/chunk.h"
#include "world/level/chunk/mesh_sink.h"
#include "client/renderer/level/frustum.h"
#include <malloc.h>
#include <stdio.h>
#include "platform/path.h"
#include "util/prof.h"

extern float g_camX, g_camY, g_camZ;
extern int g_fancyGraphics;

extern volatile int g_meshOOM;

#define MESH_PROFILE 0

#if MESH_PROFILE
unsigned int g_tCount = 0, g_tAlloc = 0, g_tEmit = 0, g_tPack = 0;
#endif

extern int g_lowMemHeap;

unsigned int g_meshFallbacks = 0;

unsigned int g_meshFallbackLayer[4] = { 0, 0, 0, 0 };

static int scratchVerts()   { return g_lowMemHeap ? 32768 : 65536; }
static int scratchVertsWL() { return g_lowMemHeap ?  6144 : 16384; }
#define SCRATCH_VERTS    scratchVerts()
#define SCRATCH_VERTS_WL scratchVertsWL()

#define TILE_VERTS(L) ((L) == 0 ? 512 : (L) == 3 ? 256 : 128)
static ChunkVertex* g_tile[4] = { 0, 0, 0, 0 };

static DrawVertex* g_stage[4] = { 0, 0, 0, 0 };
static DrawVertex* s_stageBase = 0;
static int s_stageTri[4] = { 0, 0, 0, 0 };

static int stageTriVerts(int L) {
    if (L == 0) return SCRATCH_VERTS;
    if (L == 2 && !g_lowMemHeap) return 2 * SCRATCH_VERTS_WL;

    if (L == 3 && chunkMeshPoolBytes()) return 8 * SCRATCH_VERTS_WL;

    if (L == 3 && g_lowMemHeap) return 4 * SCRATCH_VERTS_WL;
    return SCRATCH_VERTS_WL;
}

void* chunkWorkAlloc(size_t n);
void chunkMeshFree(void* p);
static bool tileAlloc() {
    if (!g_tile[0]) {
        size_t verts = 0;
        for (int L = 0; L < 4; L++) verts += (size_t)TILE_VERTS(L);
        ChunkVertex* base = (ChunkVertex*)chunkWorkAlloc(verts * sizeof(ChunkVertex));
        if (!base) return false;
        size_t at = 0;
        for (int L = 0; L < 4; L++) { g_tile[L] = base + at; at += (size_t)TILE_VERTS(L); }
    }
    if (!g_stage[0]) {
        if (!s_stageTri[0]) for (int L = 0; L < 4; L++) s_stageTri[L] = stageTriVerts(L);
        size_t verts = 0;
        for (int L = 0; L < 4; L++) verts += (size_t)quadVerts(s_stageTri[L]);
        DrawVertex* base = (DrawVertex*)chunkWorkAlloc(verts * sizeof(DrawVertex));
        if (!base) { return false; }
        s_stageBase = base;
        size_t at = 0;
        for (int L = 0; L < 4; L++) { g_stage[L] = base + at; at += (size_t)quadVerts(s_stageTri[L]); }
    }
    return true;
}

static bool stageGrow(const MeshSink* sk, int layer, int needTri) {
    int cap[4];
    for (int L = 0; L < 4; L++) cap[L] = s_stageTri[L];
    while (cap[layer] < needTri) cap[layer] *= 2;
    size_t verts = 0;
    for (int L = 0; L < 4; L++) verts += (size_t)quadVerts(cap[L]);
    const size_t maxBytes = g_lowMemHeap ? (2u << 20) : (4u << 20);
    if (verts * sizeof(DrawVertex) > maxBytes) return false;
    DrawVertex* base = (DrawVertex*)chunkWorkAlloc(verts * sizeof(DrawVertex));
    if (!base) return false;
    size_t at = 0;
    for (int L = 0; L < 4; L++) {
        memcpy(base + at, g_stage[L], (size_t)quadVerts(sk->total[L]) * sizeof(DrawVertex));
        g_stage[L] = base + at;
        at += (size_t)quadVerts(cap[L]);
        s_stageTri[L] = cap[L];
    }
    chunkMeshFree(s_stageBase);
    s_stageBase = base;
    g_meshFallbacks++;
    g_meshFallbackLayer[layer]++;
    return true;
}

struct TileCtx {
    int ox, oy, oz;
    int* qlo;
    int* qhi;
};

static bool tileFlush(MeshSink* sk, int layer) {
    TileCtx* tc = (TileCtx*)sk->ctx;
    int n = sk->n[layer];
    if (!n) return true;

    if (sk->total[layer] + n > s_stageTri[layer] && !stageGrow(sk, layer, sk->total[layer] + n)) return false;
    chunkPackInto(g_stage[layer] + quadVerts(sk->total[layer]), sk->buf[layer], n,
                  tc->ox, tc->oy, tc->oz, tc->qlo + layer, tc->qhi + layer);
    sk->total[layer] += n;
    sk->n[layer] = 0;
    return true;
}

static bool g_heapOk = true;

static bool g_heapSoftOk = true;
static void meshHeapReserveProbe() {

#if defined(PLATFORM_XBOX)
    const int HARD = 16, SOFT = 16;
#else
    const int HARD = g_lowMemHeap ? 16 : 64;
    const int SOFT = g_lowMemHeap ? 16 : 96;
#endif
    void* p[96];
    int got = 0;
    while (got < SOFT && (p[got] = malloc(64u * 1024u)) != 0) got++;
    for (int i = 0; i < got; i++) free(p[i]);
    g_heapOk = got >= HARD;
    g_heapSoftOk = got >= SOFT;
}

void chunkMeshHeapProbe() { meshHeapReserveProbe(); }
bool chunkMeshHeapTight() { return !g_heapSoftOk; }
bool g_meshEditBuild = false;
bool chunkMeshHeapShort() { return !g_heapOk; }

static void buildSectionInto(ChunkMesh* c, ChunkSection* s, const World* w, int si) {

    struct EdgeScope {
        const unsigned char* prev;
        bool set;
        EdgeScope(int cx, int cz) : prev(g_edgeColumn), set(false) {
            const bool edge = !worldChunkInBounds(cx - 1, cz) || !worldChunkInBounds(cx + 1, cz) ||
                              !worldChunkInBounds(cx, cz - 1) || !worldChunkInBounds(cx, cz + 1);
            if (!prev && edge) { g_edgeColumn = g_seaColumn; set = true; }
        }
        ~EdgeScope() { if (set) g_edgeColumn = prev; }
    } edgeScope(c->ox >> 4, c->oz >> 4);

    if (!g_meshEditBuild && !chunkMeshPoolBytes() && !g_heapOk) { s->dirty = true; return; }
    s->gen++;

    int y0 = si * SECTION_SY, y1 = y0 + SECTION_SY;
    int ox = c->ox, oz = c->oz;
    s->ox = ox; s->oy = y0; s->oz = oz;

    if (sectionCannotEmit(w, ox, oz, si)) {
        chunkSectionFreeLayers(s);
#if defined(PLATFORM_PSP)
        memset(s->link, CAVE_ALL_OPEN, sizeof s->link);
#endif
        s->skyLit = false;
        s->dirty = false;

        s->by0 = s->by1 = s->lby0 = s->lby1 = s->wby0 = s->wby1 = (float)y0;
        return;
    }

    s->skyLit = false;
    {
        int sy0 = y0 - 1, sy1 = y1;
        if (sy0 < 0) sy0 = 0;
        if (sy1 > WORLD_H - 1) sy1 = WORLD_H - 1;

        for (int yy = sy0; yy <= sy1 && !s->skyLit; yy++)
            if (!lightPlaneAllDark(w, 0, ox, yy, oz)) s->skyLit = true;

        for (int gx = ox - 1; gx <= ox + CHUNK_SX && !s->skyLit; gx++) {
            for (int gz = oz - 1; gz <= oz + CHUNK_SZ && !s->skyLit; gz++) {

                if (!worldReady(w, gx, gz)) continue;
                if (gx >= ox && gx < ox + CHUNK_SX &&
                    gz >= oz && gz < oz + CHUNK_SZ) continue;
                for (int yy = sy0; yy <= sy1; yy++)
                    if (lightSkyGet(w, gx, yy, gz)) { s->skyLit = true; break; }
            }
        }
    }

    bool leavesOpaque = leafOpaqueBand(c, y0, y1, g_camX, g_camY, g_camZ, g_fancyGraphics != 0);
    bool leavesCull   = leafCullBand(c, y0, y1, g_camX, g_camY, g_camZ, g_fancyGraphics != 0);

    tileAlloc();

#if defined(PLATFORM_PSP)
    {
        unsigned short open[256];
        for (int i = 0; i < 256; i++) {
            unsigned char id[SECTION_SY];
            blockSpanGet(w, ox + (i >> 4), y0, oz + (i & 15), SECTION_SY, id);
            unsigned m = 0;
            for (int y = 0; y < SECTION_SY; y++) m |= (unsigned)!isOpaque(id[y]) << y;
            open[i] = (unsigned short)m;
        }
        caveLinks(open, s->link);
    }
#endif

    bool oom = false;

    int qlo[4] = { 32767, 32767, 32767, 32767 }, qhi[4] = { -32768, -32768, -32768, -32768 };
    float plo[4] = { 1e9f, 1e9f, 1e9f, 1e9f }, phi[4] = { -1e9f, -1e9f, -1e9f, -1e9f };
    bool fast = g_tile[0] && g_tile[1] && g_tile[2] && g_tile[3] &&
                g_stage[0] && g_stage[1] && g_stage[2] && g_stage[3];
    if (fast) {
        int nLava, nPlant = 0;
        TileCtx tc;
        tc.ox = ox; tc.oy = y0; tc.oz = oz; tc.qlo = qlo; tc.qhi = qhi;
        MeshSink sk;
        for (int L = 0; L < 4; L++) {
            sk.buf[L]   = g_tile[L];
            sk.cap[L]   = TILE_VERTS(L);
            sk.n[L]     = 0;
            sk.total[L] = 0;
        }
        sk.flush = tileFlush;
        sk.ctx   = &tc;
#if MESH_PROFILE
        unsigned int t0 = sysTimeUs();
#endif

        profBegin(PROF_MEMIT);
        int rc = meshSectionSink(w, ox, oz, y0, y1, &sk, &nLava, leavesOpaque, leavesCull, &nPlant);
        profEnd(PROF_MEMIT);
#if MESH_PROFILE
        unsigned int t1 = sysTimeUs(); g_tEmit += t1 - t0;
#endif
        if (rc == 0) {
            int n0 = sinkCount(&sk, 0), n1 = sinkCount(&sk, 1);
            int n2 = sinkCount(&sk, 2), n3 = sinkCount(&sk, 3);
            profBegin(PROF_MPACK);

            bool ok = true;
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)

            void chunkFacingSort(ChunkFacing* f, DrawVertex* v, int triVerts);
            ChunkFacing face[3];
            chunkFacingSort(&face[0], g_stage[0], n0);
            chunkFacingSort(&face[1], g_stage[2], n2);
            chunkFacingSort(&face[2], g_stage[3], nPlant);
#endif
#if defined(PLATFORM_PSP)
            ok &= chunkLayerStore(s, &s->mesh,   &s->meshCap,   &s->vertexCount, g_stage[0], n0, &s->face[0]);
#else
            ok &= chunkLayerStore(s, &s->mesh,   &s->meshCap,   &s->vertexCount, g_stage[0], n0);
#endif
            ok &= chunkLayerStore(s, &s->water,  &s->waterCap,  &s->waterCount,  g_stage[1], n1);
            ok &= chunkLayerStore(s, &s->leaves, &s->leavesCap, &s->leavesCount, g_stage[2], n2);
            const bool noMipOk = chunkLayerStore(s, &s->noMip, &s->noMipCap, &s->noMipCount, g_stage[3], n3);
            ok &= noMipOk;
            if (noMipOk) {
                s->noMipLavaStart = n3 ? nLava : 0;
                s->noMipPlantStart = n3 ? nPlant : 0;
            }
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
            if (ok) memcpy(s->face, face, sizeof face);
            else memset(s->face, 0, sizeof face);
#endif
            profEnd(PROF_MPACK);
            for (int L = 0; L < 4; L++)
                if (qhi[L] >= qlo[L]) { plo[L] = chunkPackDecodeY(qlo[L], y0); phi[L] = chunkPackDecodeY(qhi[L], y0); }

            oom = !ok;
#if MESH_PROFILE
            g_tPack += sysTimeUs() - t1;
#endif
        } else {
            fast = false;
        }
    }
    if (!fast && (s->vertexCount | s->waterCount | s->leavesCount | s->noMipCount)) {

        g_meshOOM = 1; s->dirty = true; s->oomFrame = g_renderer.FrameId() | 1u;
        return;
    }
    if (!fast) oom = true;
    s->leavesOpaqueBand = leavesOpaque;
    s->leavesCullBand = leavesCull;

    int totalVerts = s->vertexCount + s->waterCount + s->leavesCount + s->noMipCount;
    if (totalVerts == 0) {
        s->by0 = s->by1 = (float)y0;
        s->lby0 = s->lby1 = (float)y0;
        s->wby0 = s->wby1 = (float)y0;
        if (oom) { g_meshOOM = 1; s->dirty = true; s->oomFrame = g_renderer.FrameId() | 1u; }
        else       s->dirty = false;
        return;
    }

    float ylo = plo[0], yhi = phi[0];
    for (int k = 1; k < 4; k++) { if (plo[k] < ylo) ylo = plo[k]; if (phi[k] > yhi) yhi = phi[k]; }
    if (ylo > yhi) { ylo = (float)y0; yhi = (float)y0; }
    s->by0 = ylo; s->by1 = yhi;

    float lylo = plo[2], lyhi = phi[2];
    if (lylo > lyhi) { lylo = (float)y0; lyhi = (float)y0; }
    s->lby0 = lylo; s->lby1 = lyhi;

    float wylo = plo[1], wyhi = phi[1];
    if (wylo > wyhi) { wylo = (float)y0; wyhi = (float)y0; }
    s->wby0 = wylo; s->wby1 = wyhi;

    if (oom) { g_meshOOM = 1; s->dirty = true; s->oomFrame = g_renderer.FrameId() | 1u; }
    else       s->dirty = false;
}

static SysSema s_meshLock = -1;
namespace { struct MeshLock {
    MeshLock() {
        if (s_meshLock < 0) s_meshLock = sysSemaCreate("mcMesh", 1, 1);
        if (s_meshLock >= 0) sysSemaWait(s_meshLock);
    }
    ~MeshLock() { if (s_meshLock >= 0) sysSemaSignal(s_meshLock); }
}; }

void chunkBuildSection(ChunkMesh* c, const World* w, int si) {
    MeshLock lock;
    buildSectionInto(c, &c->sec[si], w, si);
}

#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)

namespace {
struct MeshJob {
    ChunkMesh* c;
    const World* w;
    int si, cx, cz;
    unsigned short gen;
    ChunkSection result;
    volatile bool posted, done;
};
const int MESH_JOBS = 4;
MeshJob s_jobs[MESH_JOBS];
volatile bool s_meshQuit = false;
int s_meshThid = -1;
SysSema s_meshWake = -1;
bool s_asyncWanted = true;
}

#if PROF
volatile unsigned int g_profMeshUs = 0, g_profMeshN = 0;
#endif
static int meshWorker(unsigned int, void*) {
#if PROF && defined(PLATFORM_3DS)
    extern int g_ctrCore[2], sysCtrCore();
    g_ctrCore[1] = sysCtrCore();
#endif
    while (!s_meshQuit) {
        MeshJob* job = 0;
        for (MeshJob& j : s_jobs) if (j.posted && !j.done) { job = &j; break; }
        if (!job) { sysSemaWait(s_meshWake); continue; }
        sysBarrier();
#if PROF
        const unsigned int t0 = sysTimeUs();
#endif
        {
            MeshLock lock;
            memset(&job->result, 0, sizeof(job->result));
            buildSectionInto(job->c, &job->result, job->w, job->si);
        }
#if PROF
        g_profMeshUs += sysTimeUs() - t0; g_profMeshN++;
#endif
        sysBarrier();
        job->done = true;
    }
    return 0;
}

void chunkMeshWorkerStart() {
    if (s_meshThid >= 0) return;
    if (s_meshWake < 0) s_meshWake = sysSemaCreate("mcMeshWake", 0, 1);
    if (s_meshWake < 0) return;
    s_meshQuit = false;
    for (MeshJob& j : s_jobs) j.posted = j.done = false;
    int where = SYS_THREAD_FREE_CORE;
#if defined(PLATFORM_3DS)
    where = SYS_THREAD_OTHER_CORE;
#endif
    s_meshThid = sysThreadCreate("chunk_mesh", meshWorker, 0x21, 0x40000, SYS_THREAD_VFPU | where);
    if (s_meshThid >= 0) sysThreadStart(s_meshThid, 0, 0);
}

static void dropResult(ChunkSection* r) {
    if (r->mesh) chunkMeshFree(r->mesh);
    if (r->water) chunkMeshFree(r->water);
    if (r->leaves) chunkMeshFree(r->leaves);
    if (r->noMip) chunkMeshFree(r->noMip);
    memset(r, 0, sizeof(*r));
}

void chunkMeshWorkerStop() {
    if (s_meshThid < 0) return;
    s_meshQuit = true;
    sysSemaSignal(s_meshWake);
    sysThreadWaitEnd(s_meshThid);
    sysThreadDelete(s_meshThid);
    s_meshThid = -1;
    for (MeshJob& j : s_jobs) {
        if (j.posted) {
            if (j.done) dropResult(&j.result);
            j.c->sec[j.si].dirty = true;
        }
        j.posted = j.done = false;
    }
}

bool chunkMeshAsyncOn() { return s_meshThid >= 0 && s_asyncWanted; }
void chunkMeshAsyncSetWanted(bool on) { s_asyncWanted = on; }
bool chunkMeshAsyncIdle() {
    for (const MeshJob& j : s_jobs) if (!j.posted) return true;
    return false;
}

bool chunkMeshAsyncBuilding(const ChunkMesh* c, int si) {
    for (const MeshJob& j : s_jobs) if (j.posted && j.c == c && j.si == si) return true;
    return false;
}

bool chunkMeshAsyncPins(int cx, int cz) {
    for (const MeshJob& j : s_jobs) {
        if (!j.posted) continue;
        const int dx = cx - j.cx, dz = cz - j.cz;
        if (dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1) return true;
    }
    return false;
}

void chunkMeshAsyncDispatch(ChunkMesh* c, const World* w, int si) {

    if (chunkMeshAsyncBuilding(c, si)) return;
    MeshJob* job = 0;
    for (MeshJob& j : s_jobs) if (!j.posted) { job = &j; break; }
    if (!job) return;
    ChunkSection* s = &c->sec[si];
    job->c = c; job->w = w; job->si = si;
    job->cx = c->ox >> 4; job->cz = c->oz >> 4;
    job->gen = s->gen;
    s->dirty = false;
    job->done = false;
    sysBarrier();
    job->posted = true;
    sysSemaSignal(s_meshWake);
}

static int collectJob(const World* w, MeshJob& job) {
    if (!job.posted || !job.done) return 0;
    sysBarrier();
    ChunkSection* r = &job.result;
    ChunkSection* s = &job.c->sec[job.si];
    const LevelChunk* lc = worldSlot(w, job.cx, job.cz);
    if (s->gen != job.gen || !lc->resident || !lc->isAt(job.cx, job.cz)) {
        dropResult(r);
        job.posted = false;
        return 0;
    }

    if (r->dirty && (s->vertexCount | s->waterCount | s->leavesCount | s->noMipCount)) {
        s->dirty = true;
        s->oomFrame = r->oomFrame;
        dropResult(r);
        job.posted = false;
        return 0;
    }
    chunkSectionFreeLayers(s);
    s->mesh = r->mesh;     s->vertexCount = r->vertexCount; s->meshCap = r->meshCap;
    s->water = r->water;   s->waterCount = r->waterCount;   s->waterCap = r->waterCap;
    s->leaves = r->leaves; s->leavesCount = r->leavesCount; s->leavesCap = r->leavesCap;
    s->noMip = r->noMip;   s->noMipCount = r->noMipCount;   s->noMipCap = r->noMipCap;
    s->noMipLavaStart = r->noMipLavaStart;
    s->noMipPlantStart = r->noMipPlantStart;
    memcpy(s->face, r->face, sizeof s->face);
    s->ox = r->ox; s->oy = r->oy; s->oz = r->oz;
    s->by0 = r->by0; s->by1 = r->by1;
    s->lby0 = r->lby0; s->lby1 = r->lby1;
    s->wby0 = r->wby0; s->wby1 = r->wby1;
    s->skyLit = r->skyLit;
    s->leavesOpaqueBand = r->leavesOpaqueBand;
    s->leavesCullBand = r->leavesCullBand;
    s->oomFrame = r->oomFrame;
    if (r->dirty) s->dirty = true;
    s->gen++;
    memset(r, 0, sizeof(*r));
    job.posted = false;
    return 1;
}

int chunkMeshAsyncCollect(const World* w) {
    int n = 0;
    for (MeshJob& j : s_jobs) n += collectJob(w, j);
    return n;
}

#else
namespace {
struct MeshJob {
    ChunkMesh* c;
    const World* w;
    int si, cx, cz;
    unsigned short gen;
    ChunkSection result;
};
MeshJob s_job;
volatile bool s_jobPosted = false, s_jobDone = false, s_meshQuit = false;
int s_meshThid = -1;
SysSema s_meshWake = -1;
bool s_asyncWanted = true;
}

static int meshWorker(unsigned int, void*) {
    while (!s_meshQuit) {
        if (!s_jobPosted || s_jobDone) { sysSemaWait(s_meshWake); continue; }
        {
            MeshLock lock;
            memset(&s_job.result, 0, sizeof(s_job.result));
            buildSectionInto(s_job.c, &s_job.result, s_job.w, s_job.si);
        }
        s_jobDone = true;
    }
    return 0;
}

void chunkMeshWorkerStart() {
    if (s_meshThid >= 0) return;
    if (s_meshWake < 0) s_meshWake = sysSemaCreate("mcMeshWake", 0, 1);
    if (s_meshWake < 0) return;
    s_meshQuit = false; s_jobPosted = false; s_jobDone = false;
    s_meshThid = sysThreadCreate("chunk_mesh", meshWorker, 0x21, 0x40000, SYS_THREAD_VFPU);
    if (s_meshThid >= 0) sysThreadStart(s_meshThid, 0, 0);
}

static void dropResult(ChunkSection* r) {
    if (r->mesh) chunkMeshFree(r->mesh);
    if (r->water) chunkMeshFree(r->water);
    if (r->leaves) chunkMeshFree(r->leaves);
    if (r->noMip) chunkMeshFree(r->noMip);
    memset(r, 0, sizeof(*r));
}

void chunkMeshWorkerStop() {
    if (s_meshThid < 0) return;
    s_meshQuit = true;
    sysSemaSignal(s_meshWake);
    sysThreadWaitEnd(s_meshThid);
    sysThreadDelete(s_meshThid);
    s_meshThid = -1;
    if (s_jobPosted) {
        if (s_jobDone) dropResult(&s_job.result);
        s_job.c->sec[s_job.si].dirty = true;
    }
    s_jobPosted = false; s_jobDone = false;
}

bool chunkMeshAsyncOn() { return s_meshThid >= 0 && s_asyncWanted; }
void chunkMeshAsyncSetWanted(bool on) { s_asyncWanted = on; }
bool chunkMeshAsyncIdle() { return !s_jobPosted; }

bool chunkMeshAsyncBuilding(const ChunkMesh* c, int si) {
    return s_jobPosted && s_job.c == c && s_job.si == si;
}

bool chunkMeshAsyncPins(int cx, int cz) {
    if (!s_jobPosted) return false;
    const int dx = cx - s_job.cx, dz = cz - s_job.cz;
    return dx >= -1 && dx <= 1 && dz >= -1 && dz <= 1;
}

void chunkMeshAsyncDispatch(ChunkMesh* c, const World* w, int si) {
    if (s_jobPosted) return;
    ChunkSection* s = &c->sec[si];
    s_job.c = c; s_job.w = w; s_job.si = si;
    s_job.cx = c->ox >> 4; s_job.cz = c->oz >> 4;
    s_job.gen = s->gen;
    s->dirty = false;
    s_jobDone = false;
    s_jobPosted = true;
    sysSemaSignal(s_meshWake);
}

int chunkMeshAsyncCollect(const World* w) {
    if (!s_jobPosted || !s_jobDone) return 0;
    ChunkSection* r = &s_job.result;
    ChunkSection* s = &s_job.c->sec[s_job.si];
    const LevelChunk* lc = worldSlot(w, s_job.cx, s_job.cz);
    if (s->gen != s_job.gen || !lc->resident || !lc->isAt(s_job.cx, s_job.cz)) {
        dropResult(r);
        s_jobPosted = false;
        return 0;
    }

    if (r->dirty && (s->vertexCount | s->waterCount | s->leavesCount | s->noMipCount)) {
        s->dirty = true;
        s->oomFrame = r->oomFrame;
        dropResult(r);
        s_jobPosted = false;
        return 0;
    }
    chunkSectionFreeLayers(s);
    s->mesh = r->mesh;     s->vertexCount = r->vertexCount; s->meshCap = r->meshCap;
    s->water = r->water;   s->waterCount = r->waterCount;   s->waterCap = r->waterCap;
    s->leaves = r->leaves; s->leavesCount = r->leavesCount; s->leavesCap = r->leavesCap;
    s->noMip = r->noMip;   s->noMipCount = r->noMipCount;   s->noMipCap = r->noMipCap;
    s->noMipLavaStart = r->noMipLavaStart;
    s->noMipPlantStart = r->noMipPlantStart;
#if defined(PLATFORM_PSP)
    memcpy(s->face, r->face, sizeof s->face);
    memcpy(s->link, r->link, sizeof s->link);
#endif
    s->ox = r->ox; s->oy = r->oy; s->oz = r->oz;
    s->by0 = r->by0; s->by1 = r->by1;
    s->lby0 = r->lby0; s->lby1 = r->lby1;
    s->wby0 = r->wby0; s->wby1 = r->wby1;
    s->skyLit = r->skyLit;
    s->leavesOpaqueBand = r->leavesOpaqueBand;
    s->leavesCullBand = r->leavesCullBand;
    s->oomFrame = r->oomFrame;
    if (r->dirty) s->dirty = true;
    s->gen++;
    memset(r, 0, sizeof(*r));
    s_jobPosted = false;
    return 1;
}
#endif

void chunkBuildMesh(ChunkMesh* c, const World* w, int ox, int oz) {
    chunkMeshHeapProbe();
    c->ox = ox; c->oz = oz;
    c->cx = ox + CHUNK_SX * 0.5f;
    c->cz = oz + CHUNK_SZ * 0.5f;
    for (int si = 0; si < N_SECTIONS; si++) {

        chunkBuildSection(c, w, si);
    }
}

void chunkInitLazy(ChunkMesh* c, int ox, int oz) {
    c->ox = ox; c->oz = oz;
    c->cx = ox + CHUNK_SX * 0.5f;
    c->cz = oz + CHUNK_SZ * 0.5f;
    for (int si = 0; si < N_SECTIONS; si++) {
        ChunkSection* s = &c->sec[si];
        s->by0 = s->lby0 = s->wby0 = (float)(si * SECTION_SY);
        s->by1 = s->lby1 = s->wby1 = s->by0;
        s->dirty = true;
    }
}

#if PROF

void chunkMeshBench(const World* w, float camX, float camZ) {
    MeshLock lock;
    if (!tileAlloc()) return;
    struct Sec { ChunkMesh* c; int si; float d; } secs[48];
    int ns = 0;
    for (int i = 0; i < w->slotN * w->slotN; i++) {
        const LevelChunk* lc = &w->slots[i];
        if (!lc->resident || worldSlotBusy(lc) || !worldChunkMeshable(w, lc->x, lc->z)) continue;
        ChunkMesh* c = (ChunkMesh*)&w->chunks[i];
        const float dx = c->cx - camX, dz = c->cz - camZ, d = dx * dx + dz * dz;
        for (int si = 0; si < N_SECTIONS; si++) {
            if (sectionCannotEmit(w, c->ox, c->oz, si)) continue;
            if (ns == 48 && secs[47].d <= d) continue;
            int j = ns < 48 ? ns++ : 47;
            for (; j > 0 && secs[j - 1].d > d; j--) secs[j] = secs[j - 1];
            secs[j].c = c; secs[j].si = si; secs[j].d = d;
        }
    }
    FILE* fp = fopen(assetPath("meshbench.txt"), "w");
    if (!fp) return;
    fprintf(fp, "%d sections\n", ns);
    for (int round = 0; round < 2; round++) {
        unsigned int us = 0, h = 2166136261u;
        long verts = 0;
        for (int pass = 0; pass < 3; pass++)
        for (int k = 0; k < ns; k++) {
            ChunkMesh* c = secs[k].c;
            const int y0 = secs[k].si * SECTION_SY, y1 = y0 + SECTION_SY;
            const bool lo = leafOpaqueBand(c, y0, y1, g_camX, g_camY, g_camZ, g_fancyGraphics != 0);
            const bool lcull = leafCullBand(c, y0, y1, g_camX, g_camY, g_camZ, g_fancyGraphics != 0);
            int qlo[4] = { 32767, 32767, 32767, 32767 }, qhi[4] = { -32768, -32768, -32768, -32768 };
            TileCtx tc; tc.ox = c->ox; tc.oy = y0; tc.oz = c->oz; tc.qlo = qlo; tc.qhi = qhi;
            MeshSink sk;
            for (int L = 0; L < 4; L++) { sk.buf[L] = g_tile[L]; sk.cap[L] = TILE_VERTS(L); sk.n[L] = 0; sk.total[L] = 0; }
            sk.flush = tileFlush; sk.ctx = &tc;
            int nLava = 0, nPlant = 0;
            const unsigned int t0 = sysTimeUs();
            int rc = meshSectionSink(w, c->ox, c->oz, y0, y1, &sk, &nLava, lo, lcull, &nPlant);
            for (int L = 0; L < 4 && rc == 0; L++) if (sk.n[L] && !tileFlush(&sk, L)) rc = -1;
            us += sysTimeUs() - t0;
            if (pass) continue;
            #define FEED(p, len) do { const unsigned char* q_ = (const unsigned char*)(p); \
                for (size_t i_ = 0; i_ < (size_t)(len); i_++) { h ^= q_[i_]; h *= 16777619u; } } while (0)
            FEED(&rc, 4); FEED(&nLava, 4); FEED(&nPlant, 4);
            for (int L = 0; L < 4; L++) {
                const int n = sk.total[L];
                FEED(&n, 4); FEED(g_stage[L], (size_t)quadVerts(n) * sizeof(DrawVertex));
                verts += n;
            }
            #undef FEED
        }
        fprintf(fp, "round %d: %u us / 3 passes = %u us/section, %ld verts, hash %08X\n",
                round, us, ns ? us / (3 * ns) : 0, verts, h);
        fflush(fp);
    }
    fclose(fp);
}
#endif
