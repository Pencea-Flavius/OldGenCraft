#include "world/level/chunk/mesh_pool.h"
#include <new>
#include "platform/sys.h"
#include <stdlib.h>
#include "render/render_manager.h"
#include "world/level/chunk/chunk.h"
#if defined(PLATFORM_PSP)
#include "client/renderer/level/frustum.h"
#endif
#include "world/level/world.h"
extern World g_world;
#include "platform/dcache.h"
#include "util/prof.h"
#include "world/level/chunk/mesh_sink.h"
#include "util/fast_memcpy.h"
#include <malloc.h>

static inline __attribute__((always_inline)) void packOne(DrawVertex* o, const ChunkVertex& v, const signed char (*key)[3],
        float fox, float foy, float foz, int& lo, int& hi) {
    o->u = uvQ(v.u); o->v = uvQ(v.v);
#if defined(PLATFORM_XBOX)
    const signed char* kn = key[v.color >> 24];
    o->color = (v.color & 0x00FFFFFFu) | (unsigned int)kn[0] << 24;
    o->ny = kn[1];
#else
    o->color = color8888To5650(v.color);
    const signed char* kn = key[v.color >> 24];
    o->nx = kn[0]; o->ny = kn[1]; o->nz = kn[2]; o->npad = 0;
#endif

    const float x = v.x - fox, y = v.y - foy, z = v.z - foz;
    o->x = posQ(x); o->y = posQ(y); o->z = posQ(z);
    if (o->y < lo) lo = o->y;
    if (o->y > hi) hi = o->y;
}

static void packRun(DrawVertex* d, const ChunkVertex* s, int n, int ox, int oy, int oz, int* qlo, int* qhi) {
    int lo = *qlo, hi = *qhi;
    const float fox = (float)ox, foy = (float)oy, foz = (float)oz;
    const signed char (*key)[3] = keyNormalsAt(ox);
    int i = 0;
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
    for (; i + 6 <= n; i += 6, d += 4, s += 6) {
        packOne(d + 0, s[0], key, fox, foy, foz, lo, hi);
        packOne(d + 1, s[1], key, fox, foy, foz, lo, hi);
        packOne(d + 2, s[2], key, fox, foy, foz, lo, hi);
        packOne(d + 3, s[4], key, fox, foy, foz, lo, hi);
    }
    *qlo = lo; *qhi = hi;
    return;
#endif
    for (; i + 6 <= n; i += 6, d += 6, s += 6) {
        packOne(d + 0, s[0], key, fox, foy, foz, lo, hi);
        packOne(d + 1, s[1], key, fox, foy, foz, lo, hi);
        packOne(d + 2, s[2], key, fox, foy, foz, lo, hi);
        packOne(d + 4, s[4], key, fox, foy, foz, lo, hi);
        d[3] = d[2]; d[5] = d[0];
    }
    for (; i < n; i++, d++, s++) packOne(d, *s, key, fox, foy, foz, lo, hi);
    *qlo = lo; *qhi = hi;
}
void chunkPackInto(DrawVertex* d, const ChunkVertex* s, int n,
                   int ox, int oy, int oz, int* qlo, int* qhi) {
    profAdd(PROFC_PACKVERTS, quadVerts(n));
    profBegin(PROF_MCONV);
    packRun(d, s, n, ox, oy, oz, qlo, qhi);
    profEnd(PROF_MCONV);
}

float chunkPackDecodeY(int q, int oy) { return (float)q / (float)POS_ENC + oy; }

static MeshPool* s_pool = 0;
static unsigned s_poolBytes = 0;
static void* s_poolMem = 0;
static MeshPool* s_spare = 0;
static const unsigned SPARE_BYTES = 256u << 10;
static SysSema s_poolLock = -1;
void chunkMeshPoolInit(void* mem, unsigned bytes) {
    if (!mem || s_pool) return;
    s_poolLock = sysSemaCreate("mcMeshPool", 1, 1);
    if (s_poolLock < 0) return;
    alignas(MeshPool) static char room[sizeof(MeshPool)];
    s_pool = new (room) MeshPool(mem, bytes);
    s_poolBytes = bytes;
    s_poolMem = mem;
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
    if (void* spare = memalign(64, SPARE_BYTES)) {
        alignas(MeshPool) static char spareRoom[sizeof(MeshPool)];
        s_spare = new (spareRoom) MeshPool(spare, SPARE_BYTES);
    }
#endif
}
unsigned chunkMeshPoolBytes() { return s_pool ? s_poolBytes : 0; }
void* chunkMeshPoolMem() { return s_poolMem; }

static volatile unsigned s_want = 0;
void chunkMeshPoolForget() { s_want = 0; }
unsigned chunkMeshPoolLargest() {
    if (!s_pool) return 0;
    unsigned used, largest;
    sysSemaWait(s_poolLock);
    s_pool->stats(&used, &largest);
    sysSemaSignal(s_poolLock);
    return largest;
}
unsigned chunkMeshPoolWant() {
    if (s_want && chunkMeshPoolLargest() >= s_want + 128) s_want = 0;
    return s_want;
}

bool g_meshSpilled = false;
bool chunkMeshInHeap(const void* p) { return p && !(s_pool && s_pool->owns(p)); }

bool chunkMeshHeapLow() { return chunkMeshHeapShort() && (!s_pool || g_meshSpilled); }
static void* meshAlloc(size_t n) {
    void* p = 0;
    if (s_pool) {
        sysSemaWait(s_poolLock);
        p = s_pool->alloc(n);
        sysSemaSignal(s_poolLock);
    }
#if !defined(PLATFORM_3DS) && !defined(PLATFORM_XBOX)

    if (!p && (!s_pool || g_meshEditBuild || !chunkMeshHeapShort())) p = memalign(64, n);
#endif
    if (!s_pool) return p;
    if (!p) { if (n > s_want) s_want = (unsigned)n; }
    else if (n >= s_want) s_want = 0;
    return p;
}
void chunkMeshFree(void* p) {
    MeshPool* const from = s_pool && s_pool->owns(p) ? s_pool : s_spare && s_spare->owns(p) ? s_spare : 0;
    if (!from) { free(p); return; }
    sysSemaWait(s_poolLock);
    from->free(p);
    sysSemaSignal(s_poolLock);
}

#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX) || defined(PLATFORM_PSP) || \
    (defined(PLATFORM_PS2) && !defined(ALLOC_TRACE))
unsigned g_newBorrowed = 0;

void* chunkMeshBorrow(size_t n) {
    if (!s_pool) return 0;
    sysSemaWait(s_poolLock);
    void* p = s_spare ? s_spare->alloc(n) : 0;
    if (!p) p = s_pool->alloc(n);
    if (p) g_newBorrowed++;
    sysSemaSignal(s_poolLock);
    return p;
}

void* chunkMeshBorrowOrAsk(size_t n) {
    void* p = chunkMeshBorrow(n);
    if (!p && s_pool && n > s_want) s_want = (unsigned)n;
    return p;
}
static void* newOrNull(size_t n) {
    void* p = malloc(n ? n : 1);
    return p ? p : chunkMeshBorrow(n);
}
void* operator new(size_t n) { void* p = newOrNull(n); if (!p) abort(); return p; }
void* operator new[](size_t n) { return operator new(n); }
void* operator new(size_t n, const std::nothrow_t&) noexcept { return newOrNull(n); }
void* operator new[](size_t n, const std::nothrow_t&) noexcept { return newOrNull(n); }
void operator delete(void* p) noexcept { chunkMeshFree(p); }
void operator delete[](void* p) noexcept { chunkMeshFree(p); }
void operator delete(void* p, size_t) noexcept { chunkMeshFree(p); }
void operator delete[](void* p, size_t) noexcept { chunkMeshFree(p); }
#endif

void* chunkWorkAlloc(size_t n) {
    void* p = memalign(16, n);
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX) || defined(PLATFORM_PSP) || \
    (defined(PLATFORM_PS2) && !defined(ALLOC_TRACE))
    if (!p) p = chunkMeshBorrow(n);
#endif
    return p;
}

static size_t vboBytes(size_t b) {
    if (b <= 4096) return (b + 63) & ~(size_t)63;
    size_t p = 4096;
    while (p * 2 <= b) p *= 2;
    const size_t step = p / 8;
    return (b + step - 1) & ~(step - 1);
}

#if defined(PLATFORM_PSP)

void chunkCopyGrouped(ChunkFacing* f, DrawVertex* d, const DrawVertex* v, int verts) {
    enum { MAX_FACES = 8192 };
    static unsigned char dir[MAX_FACES];
    memset(f, 0, sizeof *f);
    const int faces = verts / 6;
    if (faces > MAX_FACES) { memcpy(d, v, (size_t)verts * sizeof *d); return; }
    for (int a = 0; a < 6; a++) f->at[a] = a & 1 ? 32767 : -32768;
    for (int i = 0; i < faces; i++) {
        const DrawVertex* q = v + i * 6;
        int k = 6;
        for (int a = 0; a < 3; a++) {
            const short p = (&q[0].x)[a];
            if ((&q[1].x)[a] != p || (&q[2].x)[a] != p || (&q[4].x)[a] != p) continue;
            const int b = (a + 1) % 3, c = (a + 2) % 3;
            const int s = ((&q[1].x)[b] - (&q[0].x)[b]) * ((&q[2].x)[c] - (&q[0].x)[c]) -
                          ((&q[1].x)[c] - (&q[0].x)[c]) * ((&q[2].x)[b] - (&q[0].x)[b]);
            if (!s) break;
            k = a * 2 + (s > 0);
            if (s > 0 ? p < f->at[k] : p > f->at[k]) f->at[k] = p;
            break;
        }
        dir[i] = (unsigned char)k;
        f->n[k]++;
    }
    DrawVertex* to[7];
    for (int k = 0; k < 7; k++) { to[k] = d; d += f->n[k] * 6; }
    for (int i = 0; i < faces; i++, v += 6) { memcpy(to[dir[i]], v, 6 * sizeof *v); to[dir[i]] += 6; }
}
#endif

DrawVertex* chunkPackFinish(const DrawVertex* staging, int n, ChunkFacing* group) {
    profBegin(PROF_MALLOC);
    DrawVertex* d = (DrawVertex*)meshAlloc(vboBytes((size_t)n * sizeof(DrawVertex)));
    profEnd(PROF_MALLOC);
    if (!d) return 0;

#if defined(PLATFORM_PSP)
    if (group) chunkCopyGrouped(group, d, staging, n);
    else
#else
    (void)group;
#endif
    memcpy_vfpu(d, staging, (size_t)n * sizeof(DrawVertex));
    dcacheFlush(d, (size_t)n * sizeof(DrawVertex));
    return d;
}

static size_t retainMaxBytes() {
    extern int g_lowMemHeap;
    return g_lowMemHeap ? (64u << 10) : (128u << 10);
}
static const size_t SHRINK_SLACK = 16u << 10;

static void freeLayer(DrawVertex** buf, int* cap) {
    if (*buf) g_renderer.DeferFree(*buf);
    *buf = 0; *cap = 0;
}

void chunkSectionFreeLayers(ChunkSection* s) {
    freeLayer(&s->mesh, &s->meshCap);
    freeLayer(&s->water, &s->waterCap);
    freeLayer(&s->leaves, &s->leavesCap);
    freeLayer(&s->noMip, &s->noMipCap);
    s->vertexCount = s->waterCount = s->leavesCount = s->noMipCount = 0;
    s->noMipLavaStart = s->noMipPlantStart = 0;
}

bool chunkLayerStore(ChunkSection* s, DrawVertex** buf, int* cap, int* count, const DrawVertex* staging, int n,
                     ChunkFacing* group) {

    const bool inFlight = s->drawFrame == g_renderer.FrameId();
    const size_t have = (size_t)*cap * sizeof(DrawVertex);
    const size_t need = (size_t)quadVerts(n) * sizeof(DrawVertex);
    if (n <= 0) {
        if (*buf && (inFlight || have > retainMaxBytes())) freeLayer(buf, cap);
        *count = 0;
        return true;
    }

    (void)inFlight; (void)have; (void)SHRINK_SLACK;
    DrawVertex* d = chunkPackFinish(staging, quadVerts(n), group);

    if (!d) return false;
    freeLayer(buf, cap);
    *buf = d;
    *cap = (int)(vboBytes(need) / sizeof(DrawVertex));
    *count = n;
    return true;
}

static void retireLayer(const ChunkSection* s, DrawVertex** buf, int* cap) {
    if ((size_t)*cap * sizeof(DrawVertex) > retainMaxBytes() || s->drawFrame == g_renderer.FrameId())
        freeLayer(buf, cap);
}

void chunkRetireMesh(ChunkMesh* c) {
    for (int si = 0; si < N_SECTIONS; si++) {
        ChunkSection* s = &c->sec[si];
        s->gen++;
        retireLayer(s, &s->mesh, &s->meshCap);
        retireLayer(s, &s->water, &s->waterCap);
        retireLayer(s, &s->leaves, &s->leavesCap);
        retireLayer(s, &s->noMip, &s->noMipCap);
        s->vertexCount = s->waterCount = s->leavesCount = s->noMipCount = 0;
        s->noMipLavaStart = s->noMipPlantStart = 0;
    }
}

DrawVertex* chunkPack(const ChunkVertex* s, int n, int ox, int oy, int oz,
                      float* ylo, float* yhi) {
    profBegin(PROF_MALLOC);
    DrawVertex* d = (DrawVertex*)meshAlloc(vboBytes((size_t)quadVerts(n) * sizeof(DrawVertex)));
    profEnd(PROF_MALLOC);
    if (!d) return 0;
    int qlo = 32767, qhi = -32768;
    chunkPackInto(d, s, n, ox, oy, oz, &qlo, &qhi);
    if (ylo) *ylo = chunkPackDecodeY(qlo, oy);
    if (yhi) *yhi = chunkPackDecodeY(qhi, oy);
    dcacheFlush(d, (size_t)quadVerts(n) * sizeof(DrawVertex));
    return d;
}

float g_relBaseX = 0.0f, g_relBaseY = 0.0f, g_relBaseZ = 0.0f;
int   g_chunkDrawQuarter = 0;

float g_skyDarkenF = 0.0f;
static int s_lightQuarter = 0;
static const RenderVec3 kLightSky = { 0.0f, 1.0f, 0.0f };

static unsigned int grey(float c) {
    int v = (int)(c * 255.0f + 0.5f);
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return 0xFF000000u | ((unsigned)v << 16) | ((unsigned)v << 8) | (unsigned)v;
}

void chunkLightQuarter(int q) {
    if (q == s_lightQuarter) return;
    s_lightQuarter = q;

    static const RenderVec3 kX[4] = { {1,0,0}, {0,0,-1}, {-1,0,0}, {0,0,1} };
    g_renderer.StateSetLightDirection(2, &kX[q]);
    g_renderer.StateSetLightDirection(3, &kX[q]);
}

void lightSkyTerm(bool flash, float out[3]) {
    const float floorB = g_brightRamp[0], top = g_brightRamp[15];

    float lvl = 15.0f - g_skyDarkenF;
    if (lvl < 0.0f) lvl = 0.0f;
    const int l0 = (int)lvl, l1 = l0 < 15 ? l0 + 1 : 15;
    const float rampAt = g_brightRamp[l0] + (g_brightRamp[l1] - g_brightRamp[l0]) * (lvl - (float)l0);

    const float day = flash ? 1.0f : top > floorB ? (rampAt - floorB) / (top - floorB) : 1.0f;

    const float sd = 1.0f - g_skyDarkenF / 11.0f;
    const float k = sd * 0.65f + 0.35f;
    const float m = 1.0f / (0.886f * k + 0.114f);
    float rg = day * k * m, b = day * m;
    out[0] = out[1] = rg > 1.0f ? 1.0f : rg;
    out[2] = b > 1.0f ? 1.0f : b;
}

unsigned int lightKeyRGB(int key, float floorMin) {
    if (key == LIGHT_KEY_LIT) return g_brightColor[15];
    if (g_nightVision) return 0xFFFFFFFFu;
    float sky[3];
    lightSkyTerm(g_world.lightningBoltTime > 0, sky);
    const float floorB = g_brightRamp[0];
    const float s = g_brightRamp[key >> 4] - floorB, bl = g_blockRamp[key & 15] - floorB;
    unsigned int c = 0xFF000000u;
    for (int i = 0; i < 3; i++) {
        float v = floorB + s * sky[i] + bl;
        if (v < floorMin) v = floorMin;
        if (v > 1.0f) v = 1.0f;
        c |= (unsigned int)(v * 255.0f + 0.5f) << (8 * i);
    }
    return c;
}

extern bool g_mobLightsLoaded;
void chunkLightBegin(bool flash) {
    g_mobLightsLoaded = false;
    const float floorB = g_nightVision ? 1.0f : g_brightRamp[0];
    float sky[3];
    lightSkyTerm(flash, sky);
    const unsigned int skyCol = 0xFF000000u | ((unsigned)(sky[2] * 255.0f + 0.5f) << 16) |
                                ((unsigned)(sky[1] * 255.0f + 0.5f) << 8) | (unsigned)(sky[0] * 255.0f + 0.5f);

    g_renderer.StateSetLightingEnable(true);
    g_renderer.StateSetLightEnable(0, true); g_renderer.StateSetLightEnable(1, true);
    g_renderer.StateSetLightEnable(2, true); g_renderer.StateSetLightEnable(3, true);
    g_renderer.StateSetLightAmbientColour(grey(floorB));
    g_renderer.StateSetLightMaterialFromVertex();
    g_renderer.StateSetLightDirection(0, &kLightSky);
    g_renderer.StateSetLightDirection(1, &kLightSky);
    const unsigned int skyLit = g_nightVision ? 0xFF000000u : skyCol, blockLit = g_nightVision ? 0xFF000000u : skyCol ^ 0x00FFFFFFu;
    g_renderer.StateSetLightColour(0, skyLit);
    g_renderer.StateSetLightColour(1, skyLit);
    s_lightQuarter = -1;
    chunkLightQuarter(0);
    g_renderer.StateSetLightColour(2, blockLit);
    g_renderer.StateSetLightColour(3, blockLit);
}

void chunkLightEnd(void) {
    g_renderer.StateSetLightingEnable(false);
}

void meshToLit(LitVertex* d, const ChunkVertex* src, int n) {
    for (int i = 0; i < n; i++) {
        const ChunkVertex& v = src[i];
        const signed char* kn = g_keyNormal[v.color >> 24];
        d[i] = LitVertex{ v.u, v.v, v.color | 0xFF000000u, kn[0], kn[1], kn[2], 0, v.x, v.y, v.z };
    }
}
void meshDrawLitRaw(const LitVertex* v, int n, bool flash) {
    if (n <= 0) return;
    chunkLightBegin(flash);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PCTN);
    chunkLightEnd();
}
void meshDrawLit(const ChunkVertex* src, int n, bool flash) {
    if (n <= 0) return;
    LitVertex* mesh = (LitVertex*)g_renderer.FrameAlloc(n * sizeof(LitVertex));
    if (!mesh) return;
    meshToLit(mesh, src, n);
    meshDrawLitRaw(mesh, n, flash);
}

static inline void chunkSetModelAt(int ox, int oy, int oz, float scaleMul) {
    const float sm = POS_MODEL_SCALE * scaleMul;
    RenderMatrix m;
    m.m[0] = sm;   m.m[1] = 0.0f; m.m[2] = 0.0f; m.m[3] = 0.0f;
    m.m[4] = 0.0f; m.m[5] = sm;   m.m[6] = 0.0f; m.m[7] = 0.0f;
    m.m[8] = 0.0f; m.m[9] = 0.0f; m.m[10] = sm;   m.m[11] = 0.0f;
    m.m[12] = (float)ox - g_relBaseX;
    m.m[13] = (float)oy - g_relBaseY;
    m.m[14] = (float)oz - g_relBaseZ;
    m.m[15] = 1.0f;

    if (g_chunkDrawQuarter) {
        const float W = (float)CHUNK_SX;
        switch (g_chunkDrawQuarter & 3) {
            case 1: m.m[0] = 0.0f; m.m[2] = -sm; m.m[8] = sm;  m.m[10] = 0.0f; m.m[14] += W; break;
            case 2: m.m[0] = -sm;  m.m[10] = -sm; m.m[12] += W;  m.m[14] += W; break;
            case 3: m.m[0] = 0.0f; m.m[2] = sm;  m.m[8] = -sm; m.m[10] = 0.0f; m.m[12] += W; break;
        }
    }
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixLoad(m.m);

    chunkLightQuarter(g_chunkDrawQuarter & 3);
}
static inline void chunkSetModel(const ChunkSection* s, float scaleMul) {
    chunkSetModelAt(s->ox, s->oy, s->oz, scaleMul);
}
void chunkSetModelOrigin(int ox, int oy, int oz, float scaleMul) {
    chunkSetModelAt(ox, oy, oz, scaleMul);
}

static const Renderer::eVertexType CHUNK_VTX_FMT = Renderer::VERTEX_TYPE_CHUNK;

#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)

void chunkFacingSort(ChunkFacing* f, DrawVertex* v, int triVerts) {
    static DrawVertex* tmp = 0;
    static unsigned char* dir = 0;
    static int cap = 0;
    memset(f, 0, sizeof *f);
    const int faces = triVerts / 6;
    if (faces <= 0 || faces > 65535) return;
    if (faces > cap) {
        free(tmp); free(dir);
        cap = faces + faces / 4;
        tmp = (DrawVertex*)malloc((size_t)cap * 4 * sizeof(DrawVertex));
        dir = (unsigned char*)malloc(cap);
        if (!tmp || !dir) { free(tmp); free(dir); tmp = 0; dir = 0; cap = 0; return; }
    }
    unsigned int n[7] = {};
    for (int a = 0; a < 6; a++) f->at[a] = a & 1 ? 32767 : -32768;
    for (int i = 0; i < faces; i++) {
        const DrawVertex* q = v + i * 4;
        int d = 6;
        for (int a = 0; a < 3; a++) {
            const short p = (&q[0].x)[a];
            if ((&q[1].x)[a] != p || (&q[2].x)[a] != p || (&q[3].x)[a] != p) continue;
            const int b = (a + 1) % 3, c = (a + 2) % 3;
            const long long s = (long long)((&q[1].x)[b] - (&q[0].x)[b]) * ((&q[2].x)[c] - (&q[0].x)[c]) -
                                (long long)((&q[1].x)[c] - (&q[0].x)[c]) * ((&q[2].x)[b] - (&q[0].x)[b]);
            if (!s) break;
            d = a * 2 + (s > 0);
            if (s > 0 ? p < f->at[d] : p > f->at[d]) f->at[d] = p;
            break;
        }
        dir[i] = (unsigned char)d;
        n[d]++;
    }
    unsigned int at[7], sum = 0;
    for (int d = 0; d < 7; d++) { f->n[d] = (unsigned short)n[d]; at[d] = sum; sum += n[d]; }
    memcpy(tmp, v, (size_t)faces * 4 * sizeof(DrawVertex));
    for (int i = 0; i < faces; i++) memcpy(v + (size_t)at[dir[i]]++ * 4, tmp + i * 4, 4 * sizeof(DrawVertex));
}
#define FACING(f) renderGxFacing(f)
#else
#define FACING(f) ((void)0)
#endif

static void chunkDrawQuads(const DrawVertex* vb, int first, int count) {
    if (count > 0) g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, count, vb + quadVerts(first), CHUNK_VTX_FMT);
}

#if defined(PLATFORM_PSP)

static bool chunkDrawFacing(const ChunkSection* s) {
    const ChunkFacing& f = s->face[0];
    int sum = 0;
    for (int k = 0; k < 7; k++) sum += f.n[k];
    if (sum * 6 != s->vertexCount || (g_chunkDrawQuarter & 3)) return false;
    const float eye[3] = { (g_frustumEye[0] - s->ox) * POS_ENC, (g_frustumEye[1] - s->oy) * POS_ENC, (g_frustumEye[2] - s->oz) * POS_ENC };
    const float slack = POS_ENC / 4;
    int first = 0, run = 0, at = 0;
    for (int k = 0; k < 7; at += f.n[k++]) {
        const bool seen = k == 6 || (k & 1 ? eye[k >> 1] > f.at[k] - slack : eye[k >> 1] < f.at[k] + slack);
        if (seen) { if (!run) first = at; run += f.n[k]; }
        else if (f.n[k] && run) { chunkDrawQuads(s->mesh, first * 6, run * 6); run = 0; }
    }
    chunkDrawQuads(s->mesh, first * 6, run * 6);
    return true;
}
#endif

void chunkDrawSection(const ChunkSection* s) {
    if (s->vertexCount <= 0 || !s->mesh) return;
    s->drawFrame = g_renderer.FrameId();
    chunkSetModel(s, SEAM_OVERSCALE_OPAQUE);
#if defined(PLATFORM_PSP)
    if (chunkDrawFacing(s)) return;
#endif
    FACING(&s->face[0]);
    chunkDrawQuads(s->mesh, 0, s->vertexCount);
}

void chunkDrawWaterSection(const ChunkSection* s) {
    if (s->waterCount > 0 && s->water) {
        s->drawFrame = g_renderer.FrameId();
        chunkSetModel(s, SEAM_OVERSCALE_TRANS);
        chunkDrawQuads(s->water, 0, s->waterCount);
    }
}

void chunkDrawLeavesSection(const ChunkSection* s) {
    if (s->leavesCount > 0 && s->leaves) {
        s->drawFrame = g_renderer.FrameId();
        chunkSetModel(s, SEAM_OVERSCALE_OPAQUE);
        FACING(&s->face[1]);
        chunkDrawQuads(s->leaves, 0, s->leavesCount);
    }
}

void chunkDrawNoMipSection(const ChunkSection* s, int part) {
    if (s->noMipCount <= 0 || !s->noMip) return;

    const int plant = s->noMipPlantStart, lava = s->noMipLavaStart;
    int first = 0, count = plant, tail = 0;
    if (part == NOMIP_ALL) tail = s->noMipCount - lava;
    else if (part == NOMIP_LAVA) { first = lava; count = s->noMipCount - lava; }
    else if (part == NOMIP_PLANTS) { first = plant; count = lava - plant; }
    if (count <= 0 && tail <= 0) return;
    s->drawFrame = g_renderer.FrameId();
    chunkSetModel(s, SEAM_OVERSCALE_OPAQUE);
    if (count > 0 && tail > 0 && plant == lava) count += tail, tail = 0;
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)

    if (part == NOMIP_ALL || part == NOMIP_NO_LAVA) {
        if (count > plant) { tail = count - plant; count = plant; }
        if (count > 0) FACING(&s->face[2]);
    }
#endif
    if (count > 0) chunkDrawQuads(s->noMip, first, count);
    if (tail > 0)  chunkDrawQuads(s->noMip, lava, tail);
}

void chunkFreeMesh(ChunkMesh* c) {
    for (int si = 0; si < N_SECTIONS; si++) {
        ChunkSection* s = &c->sec[si];
        s->gen++;
        chunkSectionFreeLayers(s);
    }
}
