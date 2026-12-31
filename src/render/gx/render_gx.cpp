
#include "util/prof.h"
#include "render/render_manager.h"
#include "render/gx/chunk_facing.h"
#include "gpu/texture.h"
#include <gccore.h>
#include <png.h>
#include "platform/sys.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <malloc.h>
#include <utility>
#include <vector>

int g_fpsCap30 = 0;
unsigned int g_vcSameRefresh, g_vcDrops, g_postLate, g_listBadFinish, g_listBadFinishSite;
unsigned int g_guStompPhase, g_guStompWhat, g_guStompCount, g_guRepairCount;
unsigned int g_frameAllocFails, g_frameAllocListFails, g_frameAllocNull, g_drawLiveHits, g_drawLiveDrv;
void chunkMeshFree(void* p);
void* chunkMeshBorrowOrAsk(size_t n);
unsigned int g_texNoRoom;
unsigned int g_deferStalls, g_callCanaryBroken, g_listPeakBytes, g_listOverruns;
int g_vcLast, g_vcMin, g_vcMax, g_listBadFinishRet;

namespace {
const int SW = Renderer::SCREEN_WIDTH, SH = Renderer::SCREEN_HEIGHT;
const int FRAME_W = 640, FRAME_H = 480;

int FBW = FRAME_W, FBH = FRAME_H, VIEW_X = 0, VIEW_Y = 0;
float s_aspectK = (480.0f / 272.0f) / (4.0f / 3.0f);
float s_tvK = s_aspectK;
float s_viewAspect = 480.0f / 272.0f;
int s_uiShift[2] = { 0, 0 };
bool s_uiFill = false;
float s_uiK = 1;
#define UI_OX ((FBW - SW * s_uiK) * 0.5f + s_uiShift[0] * s_uiK)
#define UI_OY ((FBH - SH * s_uiK) * 0.5f + s_uiShift[1] * s_uiK)

#if defined(PLATFORM_GC)
alignas(32) unsigned char s_fifo[256 * 1024];
alignas(32) unsigned char s_xfb[2][640 * 480 * 2];
#else
alignas(32) unsigned char s_fifo[512 * 1024];
alignas(32) unsigned char s_xfb[2][640 * 576 * 2];
#endif
int s_xfbIdx = 0;
unsigned int s_lastRetrace = 0;
volatile unsigned int s_retraces = 0;
void onRetrace(u32) { s_retraces = s_retraces + 1; }

#if defined(WII_LOG_FRAMES)
unsigned long long s_logStart, s_logCpu, s_logGpu;
unsigned int s_logDraws, s_logVerts, s_logTiled, s_logSets, s_logFaces;
#define LOG_ADD(what, n) (what += (n))
#else
#define LOG_ADD(what, n) ((void)0)
#endif

#if defined(PLATFORM_GC)
const int ARENA_BYTES = 768 * 1024;
#else
const int ARENA_BYTES = 2 * 1024 * 1024;
#endif
alignas(64) unsigned char s_arena[ARENA_BYTES];
int s_arenaUsed = 0;
unsigned int s_frameId = 1;
std::vector<void*> s_freeLater;

void* arenaAlloc(int bytes) {
    const int n = (bytes + 63) & ~63;
    if (bytes <= 0 || s_arenaUsed + n > ARENA_BYTES) return 0;
    void* p = s_arena + s_arenaUsed;
    s_arenaUsed += n;
    return p;
}
bool inArena(const void* p) { return p >= (const void*)s_arena && p < (const void*)(s_arena + ARENA_BYTES); }

GXColor gxColour(unsigned int abgr) {
    GXColor c = { (u8)abgr, (u8)(abgr >> 8), (u8)(abgr >> 16), (u8)(abgr >> 24) };
    return c;
}

struct Stack { RenderMatrix m[32]; int top; };
Stack s_stack[3];
int s_mode = Renderer::MATRIX_MODE_MODEL;
float s_projBase[16];
float* top(int mode) { Stack& s = s_stack[mode]; return s.m[s.top].m; }
float* cur() { return top(s_mode); }

void mul(float* out, const float* a, const float* b) {
    float r[16];
    for (int c = 0; c < 4; c++)
        for (int i = 0; i < 4; i++)
            r[c * 4 + i] = a[i] * b[c * 4] + a[4 + i] * b[c * 4 + 1] + a[8 + i] * b[c * 4 + 2] + a[12 + i] * b[c * 4 + 3];
    memcpy(out, r, sizeof r);
}
void identity(float* m) { memset(m, 0, 16 * sizeof(float)); m[0] = m[5] = m[10] = m[15] = 1.0f; }
void postMul(const float* m) { mul(cur(), cur(), m); }
void rotate(int a, int b, float rad) {
    float m[16];
    identity(m);
    const float c = cosf(rad), s = sinf(rad);
    m[a * 4 + a] = c; m[a * 4 + b] = s;
    m[b * 4 + a] = -s; m[b * 4 + b] = c;
    postMul(m);
}

unsigned int s_colour = 0xFFFFFFFFu, s_clearColour = 0, s_clearDepth = 0;
bool s_blend = false, s_texEnable = true, s_lighting = false, s_fog = false;
bool s_cull = false, s_frontCCW = false, s_alphaTest = false, s_depthTest = true, s_depthWrite = true;
int s_alphaFunc = Renderer::CMP_ALWAYS, s_alphaRef = 0, s_depthFunc = Renderer::CMP_GEQUAL, s_depthBias = 0;
int s_blendSrc = Renderer::BLEND_SRC_ALPHA, s_blendDst = Renderer::BLEND_ONE_MINUS_SRC_ALPHA;
unsigned int s_fixSrc = 0, s_fixDst = 0;
float s_fogNear = 0, s_fogFar = 1;
unsigned int s_fogColour = 0;
bool s_light[4];
RenderVec3 s_lightDir[4];
unsigned int s_lightColour[4], s_ambient = 0xFFFFFFFFu;
int s_texFunc = Renderer::TEXFUNC_MODULATE;
bool s_texAlpha = true;
unsigned int s_envColour = 0;
float s_texScale[2] = { 1, 1 }, s_texOffset[2] = { 0, 0 };
float s_texMatrix[16];
int s_texProj = Renderer::TEXPROJ_NONE;
int s_minFilter = 0, s_magFilter = 0;
bool s_clamp = false, s_lodConst = false;
float s_lodValue = 0;

u8 gxCompare(int c) {
    static const u8 k[8] = { GX_NEVER, GX_ALWAYS, GX_EQUAL, GX_NEQUAL, GX_LESS, GX_LEQUAL, GX_GREATER, GX_GEQUAL };
    return k[c & 7];
}
u8 gxDepthCompare(int c) {
    static const u8 k[8] = { GX_NEVER, GX_ALWAYS, GX_EQUAL, GX_NEQUAL, GX_GREATER, GX_GEQUAL, GX_LESS, GX_LEQUAL };
    return k[c & 7];
}

struct Pending {
    int fmt, levels;
    bool swizzled;
    int w[TEXTURE_MAX_MIPS + 1], h[TEXTURE_MAX_MIPS + 1], stride[TEXTURE_MAX_MIPS + 1];
    const void* px[TEXTURE_MAX_MIPS + 1];
    const unsigned int* pal;
    int palEntries;
} s_tex;

struct GxTex {
    Pending src;
    unsigned int palHash, usedFrame;
    unsigned char* data;
    int y0[TEXTURE_MAX_MIPS + 1], y1[TEXTURE_MAX_MIPS + 1];
    bool dirty;
};

std::vector<GxTex> s_texCache;
const unsigned int TEX_IDLE_FRAMES = 1800;

const int TEX_KEEP_BYTES = 256 * 1024;

int bitsPerTexel(int fmt) {
    switch (fmt) {
        case TEX_FMT_8888: case TEX_FMT_T32: return 32;
        case TEX_FMT_T8: return 8;
        case TEX_FMT_T4: return 4;
        default: return 16;
    }
}

u8 gxFormat(int fmt) { return fmt == TEX_FMT_5650 ? GX_TF_RGB565 : fmt == TEX_FMT_5551 ? GX_TF_RGB5A3 : GX_TF_RGBA8; }
int levelBytes(int w, int h, u8 gf) { return ((w + 3) / 4) * ((h + 3) / 4) * (gf == GX_TF_RGBA8 ? 64 : 32); }

unsigned int palHash(const Pending& t) {
    if ((t.fmt != TEX_FMT_T8 && t.fmt != TEX_FMT_T4) || !t.pal) return 0;
    unsigned int h = 2166136261u;
    for (int i = 0; i < t.palEntries; i++) h = (h ^ t.pal[i]) * 16777619u;
    return h;
}

const unsigned char* fetchRow(const Pending& t, int l, int y, unsigned char* buf) {
    const int rowBytes = t.stride[l] * bitsPerTexel(t.fmt) / 8;
    const unsigned char* px = (const unsigned char*)t.px[l];
    if (!t.swizzled || rowBytes % 16 || t.h[l] % 8) return px + (size_t)y * rowBytes;
    const unsigned char* s = px + (size_t)(y / 8) * rowBytes * 8 + (y % 8) * 16;
    for (int x = 0; x < rowBytes; x += 16, s += 128) memcpy(buf + x, s, 16);
    return buf;
}

void tileLevel(const Pending& t, int l, unsigned char* dst, int y0, int y1, int x0 = 0, int x1 = 1 << 30) {
    static unsigned char buf[4][4096];
    static unsigned char rgba[4][4096];
    const int w = t.w[l], h = t.h[l];
    if (w > 1024) return;
    const u8 gf = gxFormat(t.fmt);
    const int tilesX = (w + 3) / 4, tileBytes = gf == GX_TF_RGBA8 ? 64 : 32;
    const int ty0 = y0 / 4, ty1 = (y1 + 3) / 4;
    const int tx0 = x0 / 4, tx1 = x1 >= w ? tilesX : (x1 + 3) / 4, full = tx1 < w / 4 ? tx1 : w / 4;
    LOG_ADD(s_logTiled, (ty1 - ty0) * (tx1 - tx0) * tileBytes);
    for (int ty = ty0; ty < ty1; ty++) {
        const unsigned char* row[4];
        for (int j = 0; j < 4; j++) {
            const int y = ty * 4 + j < h ? ty * 4 + j : h - 1;
            row[j] = fetchRow(t, l, y, buf[j]);
            if (t.fmt == TEX_FMT_8888 || t.fmt == TEX_FMT_T32 || gf != GX_TF_RGBA8) continue;
            for (int x = 0; x < w; x++) {
                unsigned int c;
                if (t.fmt == TEX_FMT_4444) {
                    const unsigned int p = ((const unsigned short*)row[j])[x];
                    c = (p & 15) * 17 | ((p >> 4) & 15) * 17 << 8 | ((p >> 8) & 15) * 17 << 16 | (p >> 12) * 17 << 24;
                } else {
                    const int i = t.fmt == TEX_FMT_T8 ? row[j][x] : (row[j][x / 2] >> ((x & 1) * 4)) & 15;
                    c = t.pal && i < t.palEntries ? t.pal[i] : 0;
                }
                unsigned char* o = rgba[j] + x * 4;
                o[0] = (u8)c; o[1] = (u8)(c >> 8); o[2] = (u8)(c >> 16); o[3] = (u8)(c >> 24);
            }
            row[j] = rgba[j];
        }
        unsigned char* const line = dst + (size_t)ty * tilesX * tileBytes;
        unsigned char* d = line + tx0 * tileBytes;
        int tx = tx0;
        if (gf == GX_TF_RGBA8) {
            for (; tx < full; tx++, d += 64)
                for (int j = 0; j < 4; j++) {
                    const unsigned int* s = (const unsigned int*)row[j] + tx * 4;
                    unsigned int* ar = (unsigned int*)(d + j * 8);
                    unsigned int* gb = (unsigned int*)(d + 32 + j * 8);
                    const unsigned int a = s[0], b = s[1], c = s[2], e = s[3];
                    ar[0] = a << 24 | (a >> 24) << 16 | (b & 255) << 8 | b >> 24;
                    ar[1] = c << 24 | (c >> 24) << 16 | (e & 255) << 8 | e >> 24;
                    gb[0] = (a << 8 & 0xFFFF0000u) | (b >> 8 & 0xFFFF);
                    gb[1] = (c << 8 & 0xFFFF0000u) | (e >> 8 & 0xFFFF);
                }
        } else if (gf == GX_TF_RGB5A3) {
            for (; tx < full; tx++, d += 32)
                for (int j = 0; j < 4; j++)
                    for (int i = 0; i < 2; i++) {
                        const unsigned int p = ((const unsigned int*)row[j])[tx * 2 + i];
                        unsigned int o = 0x80008000u | (p & 0x001F001F) << 10 | (p & 0x03E003E0) | (p >> 10 & 0x001F001F);
                        if ((p & 0x80008000u) != 0x80008000u) {
                            const unsigned int t = (p >> 1 & 0x000F000F) << 8 | (p >> 6 & 0x000F000F) << 4 | (p >> 11 & 0x000F000F);
                            const unsigned int m = (p & 0x80000000u ? 0xFFFF0000u : 0) | (p & 0x8000 ? 0xFFFF : 0);
                            o = (o & m) | (t & ~m);
                        }
                        ((unsigned int*)d)[j * 2 + i] = o;
                    }
        }
        for (; tx < tx1; tx++, d += tileBytes)
            for (int j = 0; j < 4; j++)
                for (int i = 0; i < 4; i++) {
                    const int x = tx * 4 + i < w ? tx * 4 + i : w - 1, k = j * 4 + i;
                    if (gf == GX_TF_RGBA8) {
                        const unsigned char* s = row[j] + x * 4;
                        d[k * 2] = s[3]; d[k * 2 + 1] = s[0];
                        d[32 + k * 2] = s[1]; d[33 + k * 2] = s[2];
                    } else {
                        const unsigned int p = ((const unsigned short*)row[j])[x];
                        unsigned int o;
                        if (gf == GX_TF_RGB565) o = (p & 31) << 11 | (p & 0x07E0) | p >> 11;
                        else if (p & 0x8000) o = 0x8000 | (p & 31) << 10 | (p & 0x03E0) | ((p >> 10) & 31);
                        else o = ((p >> 1) & 15) << 8 | ((p >> 6) & 15) << 4 | ((p >> 11) & 15);
                        ((unsigned short*)d)[k] = (unsigned short)o;
                    }
                }
        DCStoreRange(line + tx0 * tileBytes, (size_t)(tx1 - tx0) * tileBytes);
    }
}

int textureBytes(const Pending& t) {
    int n = 0;
    for (int l = 0; l <= t.levels; l++) n += levelBytes(t.w[l], t.h[l], gxFormat(t.fmt));
    return n;
}
void tileDirty(GxTex& e) {
    unsigned char* d = e.data;
    for (int l = 0; l <= e.src.levels; l++) {
        if (e.y0[l] < e.y1[l]) tileLevel(e.src, l, d, e.y0[l], e.y1[l]);
        e.y0[l] = e.y1[l] = 0;
        d += levelBytes(e.src.w[l], e.src.h[l], gxFormat(e.src.fmt));
    }
    e.dirty = false;
    GX_InvalidateTexAll();
}
void dropIdle(unsigned int idle) {
    for (size_t i = 0; i < s_texCache.size();) {
        if (s_frameId - s_texCache[i].usedFrame > idle && textureBytes(s_texCache[i].src) < TEX_KEEP_BYTES) {
            s_freeLater.push_back(s_texCache[i].data);
            s_texCache[i] = s_texCache.back();
            s_texCache.pop_back();
        } else i++;
    }
}

bool bindTexture() {
    if (!s_tex.px[0]) return false;
    for (int l = 1; l <= s_tex.levels; l++) if (!s_tex.px[l]) s_tex.levels = l - 1;
    int levels = s_tex.levels;
    unsigned char* data = 0;
    if (inArena(s_tex.px[0])) {
        data = (unsigned char*)arenaAlloc(textureBytes(s_tex));
        if (!data) return false;
        unsigned char* d = data;
        for (int l = 0; l <= s_tex.levels; l++) {
            tileLevel(s_tex, l, d, 0, s_tex.h[l]);
            d += levelBytes(s_tex.w[l], s_tex.h[l], gxFormat(s_tex.fmt));
        }
        GX_InvalidateTexAll();
    } else {

        const unsigned int ph = palHash(s_tex);
        GxTex* t = 0;
        for (GxTex& e : s_texCache)
            if (e.src.px[0] == s_tex.px[0] && e.src.fmt == s_tex.fmt && e.src.w[0] == s_tex.w[0] && e.src.h[0] == s_tex.h[0] &&
                e.src.swizzled == s_tex.swizzled && e.palHash == ph) { t = &e; break; }
        if (!t || t->src.levels < s_tex.levels) {
            GxTex n;
            memset(&n, 0, sizeof n);
            n.src = s_tex;
            n.palHash = ph;
            n.data = (unsigned char*)memalign(32, textureBytes(s_tex));
            if (!n.data) n.data = (unsigned char*)chunkMeshBorrowOrAsk(textureBytes(s_tex));
            if (n.data) {
                for (int l = 0; l <= s_tex.levels; l++) n.y1[l] = s_tex.h[l];
                n.dirty = true;
                if (t) { s_freeLater.push_back(t->data); *t = n; }
                else { s_texCache.push_back(n); t = &s_texCache.back(); }
            } else {
                g_texNoRoom++;
                if (!t) { dropIdle(2); return false; }
                levels = t->src.levels;
            }
        }
        t->src.pal = s_tex.pal;
        t->usedFrame = s_frameId;
        if (t->dirty) tileDirty(*t);
        data = t->data;
    }
    static const u8 kMin[8] = { GX_NEAR, GX_LINEAR, GX_NEAR, GX_LINEAR, GX_NEAR_MIP_NEAR, GX_LIN_MIP_NEAR, GX_NEAR_MIP_LIN, GX_LIN_MIP_LIN };
    const bool mips = levels > 0;
    const auto pow2 = [](int n) { return (n & (n - 1)) == 0; };
    const u8 wrapS = s_clamp || !pow2(s_tex.w[0]) ? GX_CLAMP : GX_REPEAT, wrapT = s_clamp || !pow2(s_tex.h[0]) ? GX_CLAMP : GX_REPEAT;
    GXTexObj o;
    GX_InitTexObj(&o, data, s_tex.w[0], s_tex.h[0], gxFormat(s_tex.fmt), wrapS, wrapT, mips ? GX_TRUE : GX_FALSE);
    const float maxLod = (float)levels, lod = s_lodValue < 0 ? 0 : s_lodValue > maxLod ? maxLod : s_lodValue;
    GX_InitTexObjLOD(&o, mips ? kMin[s_minFilter & 7] : (s_minFilter & 1) ? GX_LINEAR : GX_NEAR, (s_magFilter & 1) ? GX_LINEAR : GX_NEAR,
                     mips && s_lodConst ? lod : 0.0f, mips ? (s_lodConst ? lod : maxLod) : 0.0f,
                     s_lodConst ? 0.0f : s_lodValue < -4.0f ? -4.0f : s_lodValue > 3.99f ? 3.99f : s_lodValue, GX_DISABLE, GX_DISABLE, GX_ANISO_1);
    GX_LoadTexObj(&o, GX_TEXMAP0);
    return true;
}

mutex_t s_touchLock = LWP_MUTEX_NULL;
std::vector<std::pair<const void*, size_t>> s_touched;
volatile bool s_touchPending = false;

void applyTouched() {
    if (!s_touchPending) return;
    LWP_MutexLock(s_touchLock);
    for (const auto& r : s_touched) {
        const unsigned char* a = (const unsigned char*)r.first;
        const unsigned char* e = a + r.second;
        for (GxTex& t : s_texCache)
            for (int l = 0; l <= t.src.levels; l++) {
                const unsigned char* b = (const unsigned char*)t.src.px[l];
                const int rowBytes = t.src.stride[l] * bitsPerTexel(t.src.fmt) / 8, h = t.src.h[l];
                if (rowBytes <= 0 || a >= b + (size_t)rowBytes * h || e <= b) continue;
                int y0 = a <= b ? 0 : (int)((a - b) / rowBytes), y1 = (int)((e - b + rowBytes - 1) / rowBytes);
                if (t.src.swizzled) { y0 &= ~7; y1 = (y1 + 7) & ~7; }
                if (y1 > h) y1 = h;
                if (t.y0[l] >= t.y1[l]) { t.y0[l] = y0; t.y1[l] = y1; }
                else { if (y0 < t.y0[l]) t.y0[l] = y0; if (y1 > t.y1[l]) t.y1[l] = y1; }
                t.dirty = true;
            }
    }
    s_touched.clear();
    s_touchPending = false;
    LWP_MutexUnlock(s_touchLock);
}

enum { FMT_STREAM = GX_VTXFMT0, FMT_CHUNK = GX_VTXFMT1 };
int s_vtxMode = -1;

void setVtxMode(int mode) {
    if (mode == s_vtxMode) return;
    s_vtxMode = mode;
    GX_ClearVtxDesc();
    const u8 how = mode >= 2 ? GX_INDEX16 : GX_DIRECT;
    GX_SetVtxDesc(GX_VA_POS, how);
    if (mode == 1 || mode == 2) GX_SetVtxDesc(GX_VA_NRM, how);
    GX_SetVtxDesc(GX_VA_CLR0, how);
    if (mode != 4) GX_SetVtxDesc(GX_VA_TEX0, how);
}

const int BLOCK_FACES = 60, BLOCK_BYTES = 1952, BLOCKS = 182;
unsigned char* s_indexList = 0;

void buildIndexList() {
    static_assert(BLOCK_FACES * 4 * 8 + 3 <= BLOCK_BYTES && BLOCK_BYTES % 32 == 0, "a block holds its faces");
    static_assert(BLOCKS * BLOCK_FACES * 4 <= 65535, "16-bit indices");
    s_indexList = (unsigned char*)memalign(32, BLOCKS * BLOCK_BYTES);
    if (!s_indexList) return;
    memset(s_indexList, 0, BLOCKS * BLOCK_BYTES);
    for (int b = 0, i = 0; b < BLOCKS; b++) {
        unsigned char* p = s_indexList + b * BLOCK_BYTES;
        *p++ = GX_QUADS | FMT_CHUNK;
        *p++ = 0; *p++ = BLOCK_FACES * 4;
        for (int v = 0; v < BLOCK_FACES * 4; v++, i++)
            for (int a = 0; a < 4; a++) { *p++ = (u8)(i >> 8); *p++ = (u8)i; }
    }
    DCFlushRange(s_indexList, BLOCKS * BLOCK_BYTES);
}

float s_model[16];
const ChunkFacing* s_facing = 0;

void drawFaces(const unsigned char* data, int left) {
    LOG_ADD(s_logFaces, left);
    while (left > 0) {
        const int n = left < BLOCKS * BLOCK_FACES ? left : BLOCKS * BLOCK_FACES, blocks = n / BLOCK_FACES;
        GX_SetArray(GX_VA_TEX0, (void*)data, 16);
        GX_SetArray(GX_VA_CLR0, (void*)(data + 4), 16);
        GX_SetArray(GX_VA_NRM, (void*)(data + 6), 16);
        GX_SetArray(GX_VA_POS, (void*)(data + 10), 16);
        GX_InvVtxCache();
        if (blocks) GX_CallDispList(s_indexList, blocks * BLOCK_BYTES);
        if (const int faces = n - blocks * BLOCK_FACES) {
            GX_Begin(GX_QUADS, FMT_CHUNK, faces * 4);
            for (int i = blocks * BLOCK_FACES * 4; i < n * 4; i++) {
                GX_Position1x16(i); GX_Normal1x16(i); GX_Color1x16(i); GX_TexCoord1x16(i);
            }
            GX_End();
        }
        data += (size_t)n * 4 * 16;
        left -= n;
    }
}

void drawChunk(const unsigned char* data, int count) {
    setVtxMode(2);
    const ChunkFacing* f = s_facing;
    s_facing = 0;
    unsigned int sum = 0;
    if (f) for (int d = 0; d < 7; d++) sum += f->n[d];
    if (!f || !s_cull || sum * 6 != (unsigned int)count) { drawFaces(data, count / 6); return; }

    int start = 0, run = 0;
    for (int d = 0, at = 0; d < 7; at += f->n[d], d++) {
        bool seen = true;
        if (d < 6) {
            const float* c = s_model + (d >> 1) * 4;
            const float* t = s_model + 12;
            const float eye = -(c[0] * t[0] + c[1] * t[1] + c[2] * t[2]) / (c[0] * c[0] + c[1] * c[1] + c[2] * c[2]) * 32768.0f;
            const bool above = ((d & 1) != 0) == s_frontCCW;
            seen = above ? eye > f->at[d] - 1 : eye < f->at[d] + 1;
        }
        if (seen) { if (!run) start = at; run += f->n[d]; }
        else if (f->n[d]) { drawFaces(data + (size_t)start * 64, run); run = 0; }
    }
    drawFaces(data + (size_t)start * 64, run);
}

unsigned int expand16(unsigned int p, int ct) {
    unsigned int r, g, b, a;
    if (ct == 4) { r = p & 31; g = (p >> 5) & 63; b = p >> 11; r = r << 3 | r >> 2; g = g << 2 | g >> 4; b = b << 3 | b >> 2; a = 255; }
    else if (ct == 5) { r = p & 31; g = (p >> 5) & 31; b = (p >> 10) & 31; r = r << 3 | r >> 2; g = g << 3 | g >> 2; b = b << 3 | b >> 2; a = p >> 15 ? 255 : 0; }
    else { r = (p & 15) * 17; g = ((p >> 4) & 15) * 17; b = ((p >> 8) & 15) * 17; a = (p >> 12) * 17; }
    return a << 24 | b << 16 | g << 8 | r;
}
float comp(const unsigned char* p, int size, bool norm, bool isUnsigned) {
    if (size == 4) { float f; memcpy(&f, p, 4); return f; }
    float v;
    if (size == 1) v = isUnsigned ? (float)*p : (float)(signed char)*p;
    else { short s; memcpy(&s, p, 2); v = isUnsigned ? (float)(unsigned short)s : (float)s; }
    return norm ? v / (size == 1 ? 128.0f : 32768.0f) : v;
}

struct Layout { int ts, cs, ct, ns, ps, to, co, no, po, stride; bool through; };
Layout layoutOf(int vt) {
    static const int kSize[4] = { 0, 1, 2, 4 };
    Layout L;
    L.ts = kSize[vt & 3]; L.ct = (vt >> 2) & 7; L.ns = kSize[(vt >> 5) & 3]; L.ps = kSize[(vt >> 7) & 3];
    L.cs = L.ct == 7 ? 4 : L.ct >= 4 ? 2 : 0;
    L.through = (vt >> 23) & 1;
    int off = 0, maxs = 1;
    auto place = [&](int size, int n) {
        if (!size) return -1;
        off = (off + size - 1) & ~(size - 1);
        const int at = off;
        off += size * n;
        if (size > maxs) maxs = size;
        return at;
    };
    L.to = place(L.ts, 2); L.co = place(L.cs, 1); L.no = place(L.ns, 3); L.po = place(L.ps, 3);
    L.stride = (off + maxs - 1) & ~(maxs - 1);
    return L;
}
struct DecVtx { float u, v; unsigned int c; float nx, ny, nz, x, y, z; };
inline void fetch(const Layout& L, const unsigned char* p, DecVtx& o) {
    o.u = L.to >= 0 ? comp(p + L.to, L.ts, !L.through, true) : 0;
    o.v = L.to >= 0 ? comp(p + L.to + L.ts, L.ts, !L.through, true) : 0;
    if (L.co < 0) o.c = s_colour;
    else if (L.cs == 4) memcpy(&o.c, p + L.co, 4);
    else { unsigned short s; memcpy(&s, p + L.co, 2); o.c = expand16(s, L.ct); }
    o.nx = L.no >= 0 ? comp(p + L.no, L.ns, true, false) : 0;
    o.ny = L.no >= 0 ? comp(p + L.no + L.ns, L.ns, true, false) : 0;
    o.nz = L.no >= 0 ? comp(p + L.no + 2 * L.ns, L.ns, true, false) : 1;
    o.x = comp(p + L.po, L.ps, !L.through, false);
    o.y = comp(p + L.po + L.ps, L.ps, !L.through, false);
    o.z = comp(p + L.po + 2 * L.ps, L.ps, !L.through, L.through);
}
inline void emit(const DecVtx& v, bool normal) {
    GX_Position3f32(v.x, v.y, v.z);
    if (normal) GX_Normal3f32(v.nx, v.ny, v.nz);
    GX_Color4u8((u8)v.c, (u8)(v.c >> 8), (u8)(v.c >> 16), (u8)(v.c >> 24));
    GX_TexCoord2f32(v.u, v.v);
}

void drawStream(Renderer::ePrimitiveType prim, int count, const unsigned char* data, const Layout& L, bool lit, bool fullRect) {
    setVtxMode(lit ? 1 : 0);
    DecVtx a, b;
    if (prim == Renderer::PRIMITIVE_TYPE_SPRITES) {
        for (int i = 0; i + 1 < count;) {
            int quads = (count - i) / 2;
            if (quads > 8192) quads = 8192;
            GX_Begin(GX_QUADS, FMT_STREAM, quads * 4);
            for (int q = 0; q < quads; q++, i += 2) {
                fetch(L, data + (size_t)i * L.stride, a);
                fetch(L, data + (size_t)(i + 1) * L.stride, b);
                if (fullRect) { a.x = -UI_OX / s_uiK; a.y = -UI_OY / s_uiK; b.x = a.x + FBW / s_uiK; b.y = a.y + FBH / s_uiK; }
                DecVtx c = b;
                c.x = a.x; c.y = a.y; c.u = a.u; c.v = a.v; emit(c, lit);
                c = b; c.y = a.y; c.v = a.v; emit(c, lit);
                emit(b, lit);
                c = b; c.x = a.x; c.u = a.u; emit(c, lit);
            }
            GX_End();
        }
        return;
    }
    u8 mode = GX_TRIANGLES;
    switch (prim) {
        case Renderer::PRIMITIVE_TYPE_LINE_LIST: mode = GX_LINES; break;
        case Renderer::PRIMITIVE_TYPE_LINE_STRIP: mode = GX_LINESTRIP; break;
        case Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP: mode = GX_TRIANGLESTRIP; break;
        case Renderer::PRIMITIVE_TYPE_TRIANGLE_FAN: mode = GX_TRIANGLEFAN; break;
        default: break;
    }

    for (int i = 0; i < count;) {
        const int n = count - i < 60000 ? count - i : 60000;
        GX_Begin(mode, FMT_STREAM, n);
        for (int k = 0; k < n; k++, i++) { fetch(L, data + (size_t)i * L.stride, a); emit(a, lit); }
        GX_End();
    }
}

const int IN_PLACE = 256;
bool canDrawInPlace(Renderer::ePrimitiveType prim, int count, const void* data, const Layout& L) {
    return prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST && count >= IN_PLACE && count < 60000 && !inArena(data) &&
           !L.through && L.ps == 4 && L.cs == 4 && L.no < 0 && (L.ts == 4 || (L.ts == 0 && !s_texEnable));
}
void drawInPlace(int count, const unsigned char* data, const Layout& L) {
    const bool uv = L.ts == 4;
    setVtxMode(uv ? 3 : 4);
    DCStoreRange((void*)data, (u32)count * L.stride);
    GX_SetArray(GX_VA_POS, (void*)(data + L.po), L.stride);
    GX_SetArray(GX_VA_CLR0, (void*)(data + L.co), L.stride);
    if (uv) GX_SetArray(GX_VA_TEX0, (void*)(data + L.to), L.stride);
    GX_InvVtxCache();
    GX_Begin(GX_TRIANGLES, FMT_STREAM, count);
    for (int i = 0; i < count; i++) {
        GX_Position1x16(i);
        GX_Color1x16(i);
        if (uv) GX_TexCoord1x16(i);
    }
    GX_End();
}

void rows34(Mtx out, const float* m) {
    for (int r = 0; r < 3; r++) for (int c = 0; c < 4; c++) out[r][c] = m[c * 4 + r];
}

bool plainPerspective(const float* m) {
    return m[11] == -1.0f && m[1] == 0 && m[2] == 0 && m[3] == 0 && m[4] == 0 && m[6] == 0 && m[7] == 0 &&
           m[12] == 0 && m[13] == 0 && m[15] == 0;
}
void splitProjection(const float* p, float* proj, float* rest) {
    identity(rest);
    memcpy(proj, p, 16 * sizeof(float));
    if (plainPerspective(p) || (p[3] == 0 && p[7] == 0 && p[11] == 0) || s_projBase[0] == 0) return;
    const float* b = s_projBase;
    for (int c = 0; c < 4; c++) {
        const float x = p[c * 4], y = p[c * 4 + 1], z = p[c * 4 + 2], w = p[c * 4 + 3];
        rest[c * 4] = x / b[0]; rest[c * 4 + 1] = y / b[5]; rest[c * 4 + 2] = -w;
        rest[c * 4 + 3] = (z + b[10] * w) / b[14];
    }
    memcpy(proj, b, 16 * sizeof(float));
}

const float Z_NEAR = 50000.0f, Z_FAR = 10000.0f;

void loadModel(const float* view, bool lit, bool chunk) {
    float* const m = s_model;
    Mtx mv;
    mul(m, view, top(Renderer::MATRIX_MODE_MODEL));
    rows34(mv, m);
    GX_LoadPosMtxImm(mv, GX_PNMTX0);
    if (!lit) return;

    const float k = chunk ? 64.0f / 127.0f : 1.0f;
    Mtx nm;
    memset(nm, 0, sizeof nm);
    for (int c = 0; c < 3; c++) {
        const float* v = m + c * 4;
        const float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
        for (int r = 0; r < 3; r++) nm[r][c] = l > 0 ? v[r] * k / l : 0;
    }
    GX_LoadNrmMtxImm(nm, GX_PNMTX0);
}

float s_eye[16];

bool lightOn(int i) { return s_light[i] && (s_lightColour[i] & 0xFFFFFF); }

void applyMatrices(bool through, bool lit, bool chunk, bool fogOn) {
    Mtx44 pm;
    Mtx mv;
    memset(pm, 0, sizeof pm);
    if (through) {
        float sx = s_uiK, sy = s_uiK, ox = UI_OX, oy = UI_OY;
        if (s_uiFill) {
            sx = sy = (float)FBW / SW > (float)FBH / SH ? (float)FBW / SW : (float)FBH / SH;
            ox = (FBW - SW * sx) * 0.5f; oy = (FBH - SH * sy) * 0.5f;
        }
        pm[0][0] = 2 * sx / FBW; pm[0][3] = 2 * ox / FBW - 1;
        pm[1][1] = -2 * sy / FBH; pm[1][3] = 1 - 2 * oy / FBH;
        pm[2][2] = -0.998f / 65535.0f;
        pm[2][3] = -0.001f;
        pm[3][3] = 1;
        GX_LoadProjectionMtx(pm, GX_ORTHOGRAPHIC);
        GX_SetViewport(VIEW_X, VIEW_Y, FBW, FBH, 0, 1);
        guMtxIdentity(mv);
        GX_LoadPosMtxImm(mv, GX_PNMTX0);
        GX_SetFog(GX_FOG_NONE, 0, 1, 0.1f, 1, gxColour(0));
        return;
    }
    float proj[16], rest[16];
    float* const view = s_eye;
    splitProjection(top(Renderer::MATRIX_MODE_PROJECTION), proj, rest);
    const bool persp = proj[11] != 0;

    for (int c = 0; c < 4; c++) {
        pm[0][c] = proj[c * 4] * (persp ? s_aspectK : 1.0f);
        pm[1][c] = proj[c * 4 + 1];
        pm[2][c] = 0.5f * (proj[c * 4 + 2] - proj[c * 4 + 3]);
        pm[3][c] = proj[c * 4 + 3];
    }
    GX_LoadProjectionMtx(pm, persp ? GX_PERSPECTIVE : GX_ORTHOGRAPHIC);
    const float zn = 1 - (Z_NEAR + s_depthBias) / 65535.0f, zf = 1 - (Z_FAR + s_depthBias) / 65535.0f;
    if (persp) GX_SetViewport(VIEW_X, VIEW_Y, FBW, FBH, zn, zf);
    else GX_SetViewport(VIEW_X + UI_OX, VIEW_Y + UI_OY, SW * s_uiK, SH * s_uiK, zn, zf);

    mul(view, rest, top(Renderer::MATRIX_MODE_VIEW));
    loadModel(view, lit, chunk);
    if (lit) {
        for (int i = 0; i < 4; i++) {
            if (!lightOn(i)) continue;

            const RenderVec3& d = s_lightDir[i];
            const float l = sqrtf(d.x * d.x + d.y * d.y + d.z * d.z), s = l > 0 ? 100000.0f / l : 0;
            GXLightObj o;
            memset(&o, 0, sizeof o);
            GX_InitLightPos(&o, (view[0] * d.x + view[4] * d.y + view[8] * d.z) * s,
                            (view[1] * d.x + view[5] * d.y + view[9] * d.z) * s,
                            (view[2] * d.x + view[6] * d.y + view[10] * d.z) * s);
            GXColor c = gxColour(s_lightColour[i]);
            if (chunk) std::swap(c.r, c.b);
            GX_InitLightColor(&o, c);
            GX_LoadLightObj(&o, GX_LIGHT0 << i);
        }
    }
    if (fogOn && persp) {

        const float n = proj[14] / (proj[10] - 1), f = proj[14] / (proj[10] + 1);
        const float z0 = 1 - Z_NEAR / 65535.0f, k = (Z_NEAR - Z_FAR) / 65535.0f;
        const float A = f * n / (f - n) * k, B = f / (f - n) * k + z0;
        GX_SetFog(GX_FOG_PERSP_LIN, s_fogNear, s_fogFar, A / B, A / (B - 1), gxColour(s_fogColour));
    } else GX_SetFog(GX_FOG_NONE, 0, 1, 0.1f, 1, gxColour(0));
}

void applyChannels(bool lit, bool chunk) {
    u8 mask = 0;
    if (lit) for (int i = 0; i < 4; i++) if (lightOn(i)) mask |= GX_LIGHT0 << i;
    GX_SetNumChans(1);
    GX_SetChanCtrl(GX_COLOR0, lit ? GX_ENABLE : GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, mask, GX_DF_CLAMP, GX_AF_NONE);
    GX_SetChanCtrl(GX_ALPHA0, GX_DISABLE, GX_SRC_REG, GX_SRC_VTX, 0, GX_DF_NONE, GX_AF_NONE);
    if (lit) {
        GXColor a = gxColour(s_ambient);
        if (chunk) std::swap(a.r, a.b);
        GX_SetChanAmbColor(GX_COLOR0A0, a);
    }
}

void applyTev(bool tex, u8 swapRas, bool fixScale) {
    const u8 st = GX_TEVSTAGE0;
    GX_SetTevOrder(st, tex ? GX_TEXCOORD0 : GX_TEXCOORDNULL, tex ? GX_TEXMAP0 : GX_TEXMAP_NULL, GX_COLOR0A0);
    GX_SetTevSwapMode(st, swapRas, GX_TEV_SWAP0);
    GX_SetTevColorOp(st, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    GX_SetTevAlphaOp(st, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
    if (!tex) GX_SetTevColorIn(st, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_RASC);
    else switch (s_texFunc) {
        case Renderer::TEXFUNC_DECAL:   GX_SetTevColorIn(st, GX_CC_RASC, GX_CC_TEXC, GX_CC_TEXA, GX_CC_ZERO); break;
        case Renderer::TEXFUNC_BLEND:
            GX_SetTevColor(GX_TEVREG0, gxColour(s_envColour));
            GX_SetTevColorIn(st, GX_CC_RASC, GX_CC_C0, GX_CC_TEXC, GX_CC_ZERO); break;
        case Renderer::TEXFUNC_REPLACE: GX_SetTevColorIn(st, GX_CC_ZERO, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC); break;
        case Renderer::TEXFUNC_ADD:     GX_SetTevColorIn(st, GX_CC_RASC, GX_CC_ZERO, GX_CC_ZERO, GX_CC_TEXC); break;
        default:                        GX_SetTevColorIn(st, GX_CC_ZERO, GX_CC_TEXC, GX_CC_RASC, GX_CC_ZERO); break;
    }
    if (!tex || !s_texAlpha || s_texFunc == Renderer::TEXFUNC_DECAL)
        GX_SetTevAlphaIn(st, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_RASA);
    else if (s_texFunc == Renderer::TEXFUNC_REPLACE)
        GX_SetTevAlphaIn(st, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_TEXA);
    else GX_SetTevAlphaIn(st, GX_CA_ZERO, GX_CA_TEXA, GX_CA_RASA, GX_CA_ZERO);
    if (fixScale) {
        GX_SetTevColor(GX_TEVREG1, gxColour(s_fixSrc));
        GX_SetTevOrder(GX_TEVSTAGE1, GX_TEXCOORDNULL, GX_TEXMAP_NULL, GX_COLORNULL);
        GX_SetTevSwapMode(GX_TEVSTAGE1, GX_TEV_SWAP0, GX_TEV_SWAP0);
        GX_SetTevColorOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GX_SetTevAlphaOp(GX_TEVSTAGE1, GX_TEV_ADD, GX_TB_ZERO, GX_CS_SCALE_1, GX_TRUE, GX_TEVPREV);
        GX_SetTevColorIn(GX_TEVSTAGE1, GX_CC_ZERO, GX_CC_CPREV, GX_CC_C1, GX_CC_ZERO);
        GX_SetTevAlphaIn(GX_TEVSTAGE1, GX_CA_ZERO, GX_CA_ZERO, GX_CA_ZERO, GX_CA_APREV);
    }
    GX_SetNumTevStages(fixScale ? 2 : 1);
}

void applyTexGen(bool tex, bool through) {
    GX_SetNumTexGens(tex ? 1 : 0);
    if (!tex) return;
    Mtx m;
    memset(m, 0, sizeof m);
    if (!through && s_texProj != Renderer::TEXPROJ_NONE) {
        rows34(m, s_texMatrix);
        const bool pos = s_texProj == Renderer::TEXPROJ_POSITION;
        if (!pos) for (int r = 0; r < 3; r++) m[r][2] = 0;
        GX_LoadTexMtxImm(m, GX_TEXMTX0, GX_MTX3x4);
        GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX3x4, pos ? GX_TG_POS : GX_TG_TEX0, GX_TEXMTX0);
        return;
    }
    m[0][0] = through ? 1.0f / s_tex.w[0] : s_texScale[0];
    m[1][1] = through ? 1.0f / s_tex.h[0] : s_texScale[1];
    if (!through) { m[0][3] = s_texOffset[0]; m[1][3] = s_texOffset[1]; }
    GX_LoadTexMtxImm(m, GX_TEXMTX0, GX_MTX2x4);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_TEXMTX0);
}

u8 blendFactor(int f, unsigned int fix, bool src) {
    switch (f) {
        case Renderer::BLEND_OTHER_COLOUR: return GX_BL_SRCCLR;
        case Renderer::BLEND_ONE_MINUS_OTHER_COLOUR: return GX_BL_INVSRCCLR;
        case Renderer::BLEND_SRC_ALPHA: return GX_BL_SRCALPHA;
        case Renderer::BLEND_ONE_MINUS_SRC_ALPHA: return GX_BL_INVSRCALPHA;
        case Renderer::BLEND_DST_ALPHA: return GX_BL_DSTALPHA;
        case Renderer::BLEND_ONE_MINUS_DST_ALPHA: return GX_BL_INVDSTALPHA;
        default: return (fix & 0xFFFFFF) == 0 ? GX_BL_ZERO : GX_BL_ONE;
    }
}

struct DrawState {
    float proj[16], view[16], fog[2], texScale[2], texOffset[2], aspect, lod;
    RenderVec3 lightDir[4];
    unsigned int lightColour[4], ambient, fogColour, fixSrc, fixDst, env;
    int alphaFunc, alphaRef, depthFunc, depthBias, blendSrc, blendDst, texFunc, texProj, minF, magF, shift[2];
    unsigned char on[21];
    Pending tex;
};
DrawState s_last;
bool s_lastValid = false;

void drawState(DrawState& k, bool lit, bool through, bool chunk, bool sprites, bool inPlace) {
    memset(&k, 0, sizeof k);
    memcpy(k.proj, top(Renderer::MATRIX_MODE_PROJECTION), sizeof k.proj);
    memcpy(k.view, top(Renderer::MATRIX_MODE_VIEW), sizeof k.view);
    k.fog[0] = s_fogNear; k.fog[1] = s_fogFar;
    memcpy(k.texScale, s_texScale, sizeof k.texScale); memcpy(k.texOffset, s_texOffset, sizeof k.texOffset);
    k.aspect = s_aspectK; k.lod = s_lodValue;
    memcpy(k.lightDir, s_lightDir, sizeof k.lightDir); memcpy(k.lightColour, s_lightColour, sizeof k.lightColour);
    k.ambient = s_ambient; k.fogColour = s_fogColour; k.fixSrc = s_fixSrc; k.fixDst = s_fixDst; k.env = s_envColour;
    k.alphaFunc = s_alphaFunc; k.alphaRef = s_alphaRef; k.depthFunc = s_depthFunc; k.depthBias = s_depthBias;
    k.blendSrc = s_blendSrc; k.blendDst = s_blendDst; k.texFunc = s_texFunc; k.texProj = s_texProj;
    k.minF = s_minFilter; k.magF = s_magFilter; k.shift[0] = s_uiShift[0] + (int)s_uiK * 4096; k.shift[1] = s_uiShift[1];
    const bool on[] = { s_blend, s_texEnable, lit, s_fog, s_cull, s_frontCCW, s_alphaTest, s_depthTest, s_depthWrite,
                        s_texAlpha, s_clamp, s_lodConst, s_light[0], s_light[1], s_light[2], s_light[3],
                        through, chunk, sprites, s_uiFill, inPlace };
    static_assert(sizeof on <= sizeof k.on, "room for every switch");
    memcpy(k.on, on, sizeof on);
    memcpy(&k.tex, &s_tex, sizeof k.tex);
}

void draw(Renderer::ePrimitiveType prim, int count, const void* data, int vType) {
    if (count <= 0 || !data || (vType == Renderer::VERTEX_TYPE_CHUNK && !s_indexList)) return;
    LOG_ADD(s_logDraws, 1); LOG_ADD(s_logVerts, count);
    if (s_touchPending) { applyTouched(); s_lastValid = false; }
    const Layout L = layoutOf(vType);
    const bool through = L.through, sprites = prim == Renderer::PRIMITIVE_TYPE_SPRITES;
    const bool lit = s_lighting && !through && L.no >= 0;
    const bool chunk = vType == Renderer::VERTEX_TYPE_CHUNK && prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST;
    static DrawState now;
    const bool inPlace = canDrawInPlace(prim, count, data, L);
    drawState(now, lit, through, chunk, sprites, inPlace);

    const bool same = s_lastValid && s_texProj == Renderer::TEXPROJ_NONE && memcmp(&now, &s_last, sizeof now) == 0;
    bool tex = s_texEnable;
    if (same) {
        if (!through) loadModel(s_eye, lit, chunk);
    } else {
    memcpy(&s_last, &now, sizeof now);
    LOG_ADD(s_logSets, 1);
    tex = s_texEnable && bindTexture();

    s_lastValid = !s_texEnable || (tex && s_tex.fmt != TEX_FMT_T8 && s_tex.fmt != TEX_FMT_T4 && !inArena(s_tex.px[0]));
    const unsigned int fix = s_fixSrc & 0xFFFFFF;
    const bool fixScale = s_blend && s_blendSrc == Renderer::BLEND_FIX && fix != 0 && fix != 0xFFFFFF;

    applyMatrices(through, lit, chunk, s_fog);
    applyChannels(lit, chunk);
    applyTexGen(tex, through);
    applyTev(tex, inPlace ? GX_TEV_SWAP2 : chunk ? GX_TEV_SWAP1 : GX_TEV_SWAP0, fixScale);
    if (s_blend) GX_SetBlendMode(GX_BM_BLEND, blendFactor(s_blendSrc, s_fixSrc, true), blendFactor(s_blendDst, s_fixDst, false), GX_LO_CLEAR);
    else GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    GX_SetAlphaCompare(s_alphaTest ? gxCompare(s_alphaFunc) : GX_ALWAYS, (u8)s_alphaRef, GX_AOP_AND, GX_ALWAYS, 0);
    GX_SetZCompLoc(s_alphaTest ? GX_FALSE : GX_TRUE);
    GX_SetZMode(s_depthTest ? GX_TRUE : GX_FALSE, gxDepthCompare(s_depthFunc), s_depthTest && s_depthWrite ? GX_TRUE : GX_FALSE);

    GX_SetCullMode(!s_cull || sprites ? GX_CULL_NONE : s_frontCCW ? GX_CULL_FRONT : GX_CULL_BACK);
    }

    if (chunk) { drawChunk((const unsigned char*)data, count); return; }
    if (inPlace) { drawInPlace(count, (const unsigned char*)data, L); return; }

    bool fullRect = false;
    if (sprites && through && !tex && !s_uiFill && count == 2) {
        DecVtx a, b;
        fetch(L, (const unsigned char*)data, a);
        fetch(L, (const unsigned char*)data + L.stride, b);
        fullRect = a.x <= 0 && a.y <= 0 && b.x >= SW && b.y >= SH;
    }
    drawStream(prim, count, (const unsigned char*)data, L, lit, fullRect);
}

void waitVblank() {
    VIDEO_WaitVSync();
    while (g_fpsCap30 && s_retraces - s_lastRetrace < 2) VIDEO_WaitVSync();
    s_lastRetrace = s_retraces;
}
}

void renderGxPixelsWritten(const void* p, size_t bytes) {
    if (!p || !bytes) return;
    DCStoreRange((void*)p, bytes);
    if (s_touchLock == LWP_MUTEX_NULL) return;
    LWP_MutexLock(s_touchLock);
    s_touched.push_back({ p, bytes });
    s_touchPending = true;
    LWP_MutexUnlock(s_touchLock);
}

void renderGxFacing(const ChunkFacing* f) { s_facing = f; }

void renderGxTexelsWritten(const void* px, int x, int y, int w, int h) {
    if (!px) return;
    for (GxTex& t : s_texCache) {

        if (px == t.src.px[0] && gxFormat(t.src.fmt) == GX_TF_RGBA8) {
            static unsigned int count = 0;
            count++;
            const int step = levelBytes(t.src.w[0], t.src.h[0], GX_TF_RGBA8) / 1024 * 8;
            for (int i = 0; i < 8 && step >= 8; i++) {
                unsigned char& red = t.data[i / 4 * step + i % 4 * 2 + 1];
                red = (red & ~1) | (count >> i & 1);
            }
            if (step >= 8) { DCStoreRange(t.data, 32); DCStoreRange(t.data + (step & ~31), 32); }
        }
        unsigned char* d = t.data;
        for (int l = 0; l <= t.src.levels; l++) {
            if (t.src.px[l] == px && !(t.dirty && t.y0[l] < t.y1[l])) {
                if (t.src.swizzled) { t.y0[l] = 0; t.y1[l] = t.src.h[l]; t.dirty = true; s_lastValid = false; }
                else { tileLevel(t.src, l, d, y, y + h, x, x + w); GX_InvalidateTexAll(); }
            }
            d += levelBytes(t.src.w[l], t.src.h[l], gxFormat(t.src.fmt));
        }
    }
}

static GXRModeObj* s_tv = 0;
static bool s_deflicker = false;
static int s_filterSet = -1;
void renderGxSetDeflicker(bool on) { s_deflicker = on; }

static int s_margin = 0;
void renderGxSetMargins(bool on) { s_margin = on ? 24 : 0; }
int renderGxMargins() { return s_margin; }

void renderGxSetWidescreen(bool wide) {
    s_tvK = (480.0f / 272.0f) / (wide ? 16.0f / 9.0f : 4.0f / 3.0f);
    if (FBW == FRAME_W && FBH == FRAME_H) s_aspectK = s_tvK;
}

#if defined(PLATFORM_GC)
bool renderGxTvIsWide() { return false; }
#else
bool renderGxTvIsWide() { return CONF_GetAspectRatio() == CONF_ASPECT_16_9; }
#endif

void Renderer::Initialise() {
    VIDEO_Init();
    GXRModeObj* rm = VIDEO_GetPreferredMode(0);
#if defined(PLATFORM_GC)

    if (rm->xfbHeight > 480) rm = VIDEO_HaveComponentCable() ? &TVEurgb60Hz480Prog : &TVEurgb60Hz480IntDf;
#endif
    memset(s_xfb, 0, sizeof s_xfb);
    DCFlushRange(s_xfb, sizeof s_xfb);
    VIDEO_Configure(rm);
    VIDEO_SetPostRetraceCallback(onRetrace);
    VIDEO_ClearFrameBuffer(rm, MEM_K0_TO_K1(s_xfb[0]), COLOR_BLACK);
    VIDEO_ClearFrameBuffer(rm, MEM_K0_TO_K1(s_xfb[1]), COLOR_BLACK);
    VIDEO_SetNextFramebuffer(MEM_K0_TO_K1(s_xfb[0]));
    VIDEO_SetBlack(false);
    VIDEO_Flush();
    VIDEO_WaitVSync();
    if (rm->viTVMode & VI_NON_INTERLACE) VIDEO_WaitVSync();

    DCInvalidateRange(s_fifo, sizeof s_fifo);
    GX_Init(MEM_K0_TO_K1(s_fifo), sizeof s_fifo);
    GX_SetPixelFmt(GX_PF_RGB8_Z24, GX_ZC_LINEAR);
    GX_SetDispCopySrc(0, 0, FRAME_W, FRAME_H);
    GX_SetDispCopyDst(rm->fbWidth, GX_SetDispCopyYScale(GX_GetYScaleFactor(FRAME_H, rm->xfbHeight)));
    s_tv = rm;
    s_filterSet = -1;
    GX_SetFieldMode(rm->field_rendering, rm->viHeight == 2 * rm->xfbHeight ? GX_ENABLE : GX_DISABLE);
    GX_SetDispCopyGamma(GX_GM_1_0);
    GX_SetCopyClear(gxColour(0xFF000000u), GX_MAX_Z24);
    GX_SetColorUpdate(GX_TRUE);
    GX_SetAlphaUpdate(GX_FALSE);
    GX_SetDither(GX_FALSE);
    GX_SetLineWidth(8, GX_TO_ZERO);
    GX_SetNumIndStages(0);
    GX_SetTevSwapModeTable(GX_TEV_SWAP0, GX_CH_RED, GX_CH_GREEN, GX_CH_BLUE, GX_CH_ALPHA);
    GX_SetTevSwapModeTable(GX_TEV_SWAP1, GX_CH_BLUE, GX_CH_GREEN, GX_CH_RED, GX_CH_ALPHA);
    GX_SetTevSwapModeTable(GX_TEV_SWAP2, GX_CH_ALPHA, GX_CH_BLUE, GX_CH_GREEN, GX_CH_RED);
    GX_SetVtxAttrFmt(FMT_STREAM, GX_VA_POS, GX_POS_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(FMT_STREAM, GX_VA_NRM, GX_NRM_XYZ, GX_F32, 0);
    GX_SetVtxAttrFmt(FMT_STREAM, GX_VA_CLR0, GX_CLR_RGBA, GX_RGBA8, 0);
    GX_SetVtxAttrFmt(FMT_STREAM, GX_VA_TEX0, GX_TEX_ST, GX_F32, 0);
    GX_SetVtxAttrFmt(FMT_CHUNK, GX_VA_POS, GX_POS_XYZ, GX_S16, 15);
    GX_SetVtxAttrFmt(FMT_CHUNK, GX_VA_NRM, GX_NRM_XYZ, GX_S8, 0);
    GX_SetVtxAttrFmt(FMT_CHUNK, GX_VA_CLR0, GX_CLR_RGB, GX_RGB565, 0);
    GX_SetVtxAttrFmt(FMT_CHUNK, GX_VA_TEX0, GX_TEX_ST, GX_U16, 15);
    GX_InvalidateTexAll();
    buildIndexList();
    LWP_MutexInit(&s_touchLock, false);

    for (int m = 0; m < 3; m++) { s_stack[m].top = 0; identity(s_stack[m].m[0].m); }
    identity(s_texMatrix);
    s_lastRetrace = s_retraces;
    printf("render: GX up, %dx%d -> xfb %d lines\n", FRAME_W, FRAME_H, rm->xfbHeight);
}
void Renderer::Terminate() { GX_DrawDone(); VIDEO_SetBlack(true); VIDEO_Flush(); VIDEO_WaitVSync(); }
bool Renderer::StartFrame(unsigned int clearAbgr) {
    s_lastValid = false;
    s_arenaUsed = 0;
    s_uiShift[0] = s_uiShift[1] = 0;
    s_uiFill = false;
    if (s_frameId % 256 == 0) dropIdle(TEX_IDLE_FRAMES);

    StateSetDepthFunc(CMP_GEQUAL);
    StateSetDepthTestEnable(true);
    StateSetDepthWrite(true);
    StateSetFaceCull(true);
    StateSetFrontFaceCCW(false);
    StateSetBlendEnable(true);
    StateSetBlendFunc(BLEND_SRC_ALPHA, BLEND_ONE_MINUS_SRC_ALPHA);
    StateSetAlphaTestEnable(true);
    StateSetAlphaFunc(CMP_GREATER, 0);
    StateSetFogEnable(false);
    StateSetTextureEnable(true);
    StateSetScissor(0, 0, SW, SH);
    s_clearColour = clearAbgr;
    StateSetClearDepth(0);
    Clear(CLEAR_COLOUR | CLEAR_DEPTH);
    return true;
}
#if !defined(PLATFORM_GC)

static float s_gammaExp = 1;
void renderGxSetGamma(float slider) { s_gammaExp = 1.0f / (slider * 1.5f + 0.5f); }
static void gammaPass() {
    static unsigned char* s_plane[3] = { 0, 0, 0 };
    alignas(32) static u16 s_curve[256];
    static float s_curveExp = 0;
    if (s_gammaExp == 1) return;
    if (!s_plane[0]) {
        unsigned char* const p = (unsigned char*)memalign(32, 3 * FRAME_W * FRAME_H);
        if (!p) return;
        DCInvalidateRange(p, 3 * FRAME_W * FRAME_H);
        for (int c = 0; c < 3; c++) s_plane[c] = p + c * FRAME_W * FRAME_H;
    }
    if (s_curveExp != s_gammaExp) {
        s_curveExp = s_gammaExp;
        for (int i = 0; i < 256; i++) s_curve[i] = 0xFF00 | (u16)(powf(i / 255.0f, s_curveExp) * 255 + 0.5f);
        DCFlushRange(s_curve, sizeof s_curve);
    }
    static const u32 kCopy[3] = { GX_CTF_R8, GX_CTF_G8, GX_CTF_B8 };
    GX_SetCopyFilter(GX_FALSE, s_tv->sample_pattern, GX_FALSE, 0);
    s_filterSet = -1;
    GX_SetTexCopySrc(0, 0, FRAME_W, FRAME_H);
    for (int c = 0; c < 3; c++) {
        GX_SetTexCopyDst(FRAME_W, FRAME_H, kCopy[c], GX_FALSE);
        GX_CopyTex(s_plane[c], GX_FALSE);
    }
    GX_PixModeSync();
    GX_InvalidateTexAll();
    GXTlutObj curve;
    GX_InitTlutObj(&curve, s_curve, GX_TL_IA8, 256);
    GX_LoadTlut(&curve, GX_TLUT0);

    Mtx44 pm;
    Mtx mv;
    guOrtho(pm, 0, FRAME_H, 0, FRAME_W, 0, 1);
    guMtxIdentity(mv);
    GX_LoadProjectionMtx(pm, GX_ORTHOGRAPHIC);
    GX_LoadPosMtxImm(mv, GX_PNMTX0);
    GX_SetViewport(0, 0, FRAME_W, FRAME_H, 0, 1);
    GX_SetFog(GX_FOG_NONE, 0, 1, 0.1f, 1, gxColour(0));
    applyChannels(false, false);
    GX_SetNumTexGens(1);
    GX_SetTexCoordGen(GX_TEXCOORD0, GX_TG_MTX2x4, GX_TG_TEX0, GX_IDENTITY);
    applyTev(true, GX_TEV_SWAP0, false);
    GX_SetTevColorIn(GX_TEVSTAGE0, GX_CC_ZERO, GX_CC_TEXC, GX_CC_C0, GX_CC_ZERO);
    GX_SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GX_SetZMode(GX_FALSE, GX_ALWAYS, GX_FALSE);
    GX_SetCullMode(GX_CULL_NONE);
    setVtxMode(0);
    for (int c = 0; c < 3; c++) {
        GXTexObj o;
        GX_InitTexObjCI(&o, s_plane[c], FRAME_W, FRAME_H, GX_TF_CI8, GX_CLAMP, GX_CLAMP, GX_FALSE, GX_TLUT0);
        GX_InitTexObjLOD(&o, GX_NEAR, GX_NEAR, 0, 0, 0, GX_FALSE, GX_FALSE, GX_ANISO_1);
        GX_LoadTexObj(&o, GX_TEXMAP0);
        GX_SetTevColor(GX_TEVREG0, gxColour(0xFF000000u | 0xFFu << (8 * c)));
        GX_SetBlendMode(c ? GX_BM_BLEND : GX_BM_NONE, GX_BL_ONE, c ? GX_BL_ONE : GX_BL_ZERO, GX_LO_CLEAR);
        GX_Begin(GX_QUADS, FMT_STREAM, 4);
        for (int i = 0; i < 4; i++) {
            const float u = i == 1 || i == 2, v = i >= 2;
            GX_Position3f32(u * FRAME_W, v * FRAME_H, 0);
            GX_Color4u8(255, 255, 255, 255);
            GX_TexCoord2f32(u, v);
        }
        GX_End();
    }
}
#endif

void Renderer::EndFrame() {
    GX_SetScissor(0, 0, FRAME_W, FRAME_H);
#if !defined(PLATFORM_GC)
    gammaPass();
#endif
    GX_SetZMode(GX_TRUE, GX_LEQUAL, GX_TRUE);
    GX_SetColorUpdate(GX_TRUE);
    const int soft = s_deflicker && !(s_tv->viTVMode & VI_NON_INTERLACE);
    if (soft != s_filterSet) {
        static u8 lines[7] = { 8, 8, 10, 12, 10, 8, 8 };
        GX_SetCopyFilter(GX_FALSE, s_tv->sample_pattern, soft ? GX_TRUE : GX_FALSE, lines);
        s_filterSet = soft;
    }
    s_xfbIdx ^= 1;
    GX_CopyDisp(MEM_K0_TO_K1(s_xfb[s_xfbIdx]), GX_TRUE);
#if defined(WII_LOG_FRAMES)
    const unsigned long long tDone0 = sysTimeUs64();
#endif
    GX_DrawDone();
#if defined(WII_LOG_FRAMES)
    const unsigned long long tDone1 = sysTimeUs64();
#endif
    for (void* p : s_freeLater) chunkMeshFree(p);
    s_freeLater.clear();
    VIDEO_SetNextFramebuffer(MEM_K0_TO_K1(s_xfb[s_xfbIdx]));
    VIDEO_Flush();
    profBegin(PROF_VBLANK);
    waitVblank();
    profEnd(PROF_VBLANK);
    profFrameEnd();
#if defined(WII_LOG_FRAMES)

    s_logCpu += tDone0 - s_logStart; s_logGpu += tDone1 - tDone0;
    if (s_frameId % 60 == 0) {
        printf("render: frame %u, retrace %u, cpu %u us, gpu wait %u us, draws %u, verts %u, tiled %u KB, textures %u, full states %u, chunk faces drawn %u\n", s_frameId,
               s_retraces, (unsigned)(s_logCpu / 60), (unsigned)(s_logGpu / 60), s_logDraws / 60, s_logVerts / 60, s_logTiled / 1024, (unsigned)s_texCache.size(), s_logSets / 60, s_logFaces / 60);

        printf("render: free heap holes %u KB, MEM1 %u KB, MEM2 %u KB\n", (unsigned)mallinfo().fordblks / 1024,
               (unsigned)SYS_GetArena1Size() / 1024,
#if defined(PLATFORM_GC)
               0u);
#else
               (unsigned)SYS_GetArena2Size() / 1024);
#endif
        s_logCpu = s_logGpu = 0; s_logDraws = s_logVerts = s_logTiled = s_logSets = s_logFaces = 0;
    }
    s_logStart = sysTimeUs64();
#endif
    s_frameId++;
}
void Renderer::FinishFrame() { GX_DrawDone(); }
void Renderer::ListSync() {}
void Renderer::DeferFree(void* p) { if (p) s_freeLater.push_back(p); }
int  Renderer::FrameSteps() { return g_fpsCap30 ? 2 : 1; }
void Renderer::SetupPerspective(float fovDeg, float zNear, float zFar) {
    MatrixMode(MATRIX_MODE_PROJECTION);
    MatrixSetIdentity();
    MatrixPerspective(fovDeg, s_viewAspect, zNear, zFar);
    MatrixMode(MATRIX_MODE_VIEW);
    MatrixSetIdentity();
    MatrixMode(MATRIX_MODE_MODEL);
    MatrixSetIdentity();
}
void Renderer::SetupOrtho2D() {
    MatrixMode(MATRIX_MODE_PROJECTION);
    MatrixSetIdentity();
    MatrixOrthogonal(0, SW, SH, 0, -1.0f, 1.0f);
    MatrixMode(MATRIX_MODE_VIEW);
    MatrixSetIdentity();
    MatrixMode(MATRIX_MODE_MODEL);
    MatrixSetIdentity();
}
void Renderer::DebugCheckState(eFramePhase) {}
unsigned int Renderer::DebugCanaryBroken() { return 0; }
void Renderer::SuspendForDialog() {}
void Renderer::ResumeFromDialog() {}
void Renderer::ResumeFromSleep() {}
void Renderer::DialogBegin(unsigned int clearAbgr) { StartFrame(clearAbgr); }
void Renderer::DialogEnd() {}
void Renderer::DialogPresent() { EndFrame(); }
void Renderer::WaitDrawBufferHidden() {}

#if defined(PLATFORM_GC)
char* g_iconPng = 0;
size_t g_iconPngSize = 0;
#endif
bool Renderer::ScreenshotPng(const char* path, int shrink, int outW, int outH) {
    if (shrink < 1) shrink = 1;
    if (outW <= 0) outW = shrink == 1 ? FRAME_W : SW / shrink;
    if (outH <= 0) outH = shrink == 1 ? FRAME_H : SH / shrink;
    shrink = FRAME_H / outH < FRAME_W / outW ? FRAME_H / outH : FRAME_W / outW;
    if (shrink < 1) return false;
    const int x0 = (FRAME_W - outW * shrink) / 2, y0 = (FRAME_H - outH * shrink) / 2;
    GX_DrawDone();
#if defined(PLATFORM_GC)

    extern bool g_photoIsIcon;
    if (g_photoIsIcon) { free(g_iconPng); g_iconPng = 0; }
    FILE* f = g_photoIsIcon ? open_memstream(&g_iconPng, &g_iconPngSize) : fopen(path, "wb");
#else
    FILE* f = fopen(path, "wb");
#endif
    if (!f) return false;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
    png_infop info = png ? png_create_info_struct(png) : 0;
    std::vector<unsigned char> row((size_t)outW * 3);
    if (!png || !info || setjmp(png_jmpbuf(png))) {
        if (png) png_destroy_write_struct(&png, info ? &info : 0);
        fclose(f);
        return false;
    }
    png_init_io(png, f);
    png_set_IHDR(png, info, outW, outH, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT,
                 PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    const unsigned int n = (unsigned int)(shrink * shrink);
    for (int y = 0; y < outH; y++) {
        for (int x = 0; x < outW; x++) {
            unsigned int s[3] = { 0, 0, 0 };
            for (int sy = 0; sy < shrink; sy++)
                for (int sx = 0; sx < shrink; sx++) {
                    GXColor c;
                    GX_PeekARGB((u16)(x0 + x * shrink + sx), (u16)(y0 + y * shrink + sy), &c);
                    s[0] += c.r; s[1] += c.g; s[2] += c.b;
                }
            for (int c = 0; c < 3; c++) row[x * 3 + c] = (unsigned char)(s[c] / n);
        }
        png_write_row(png, row.data());
    }
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    fclose(f);
    return true;
}

void Renderer::MatrixMode(eMatrixMode mode) { s_mode = mode; }
void Renderer::MatrixSetIdentity() { identity(cur()); }
void Renderer::MatrixPush() {
    Stack& s = s_stack[s_mode];
    if (s.top < 31) { s.m[s.top + 1] = s.m[s.top]; s.top++; }
}
void Renderer::MatrixPop() { Stack& s = s_stack[s_mode]; if (s.top > 0) s.top--; }
void Renderer::MatrixTranslate(float x, float y, float z) {
    float m[16];
    identity(m);
    m[12] = x; m[13] = y; m[14] = z;
    postMul(m);
}
void Renderer::MatrixScale(float x, float y, float z) {
    float m[16];
    identity(m);
    m[0] = x; m[5] = y; m[10] = z;
    postMul(m);
}
void Renderer::MatrixTranslateV(const RenderVec3* v) { MatrixTranslate(v->x, v->y, v->z); }
void Renderer::MatrixScaleV(const RenderVec3* v) { MatrixScale(v->x, v->y, v->z); }
void Renderer::MatrixRotateX(float rad) { rotate(1, 2, rad); }
void Renderer::MatrixRotateY(float rad) { rotate(2, 0, rad); }
void Renderer::MatrixRotateZ(float rad) { rotate(0, 1, rad); }
void Renderer::MatrixGet(float* m16) { memcpy(m16, cur(), 16 * sizeof(float)); }
void Renderer::MatrixMult(const float* m16) { postMul(m16); }
void Renderer::MatrixLoad(const float* m16) { memcpy(cur(), m16, 16 * sizeof(float)); }
void Renderer::MatrixOrthogonal(float l, float r, float b, float t, float n, float f) {
    float m[16];
    identity(m);
    m[0] = 2 / (r - l); m[5] = 2 / (t - b); m[10] = -2 / (f - n);
    m[12] = -(r + l) / (r - l); m[13] = -(t + b) / (t - b); m[14] = -(f + n) / (f - n);
    postMul(m);
}
void Renderer::MatrixPerspective(float fovy, float aspect, float n, float f) {
    const float a = fovy * (float)M_PI / 360.0f, ct = cosf(a) / sinf(a);
    float m[16];
    memset(m, 0, sizeof m);
    m[0] = ct / aspect; m[5] = ct;
    m[10] = (f + n) / (n - f); m[11] = -1;
    m[14] = 2 * f * n / (n - f);
    if (s_mode == MATRIX_MODE_PROJECTION) memcpy(s_projBase, m, sizeof m);
    postMul(m);
}
void Renderer::MatrixLookAt(float ex, float ey, float ez, float cx, float cy, float cz, float ux, float uy, float uz) {
    float fw[3] = { cx - ex, cy - ey, cz - ez };
    float l = sqrtf(fw[0] * fw[0] + fw[1] * fw[1] + fw[2] * fw[2]);
    if (l > 0) for (float& c : fw) c /= l;
    float s[3] = { fw[1] * uz - fw[2] * uy, fw[2] * ux - fw[0] * uz, fw[0] * uy - fw[1] * ux };
    l = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]);
    if (l > 0) for (float& c : s) c /= l;
    const float u[3] = { s[1] * fw[2] - s[2] * fw[1], s[2] * fw[0] - s[0] * fw[2], s[0] * fw[1] - s[1] * fw[0] };
    float m[16];
    identity(m);
    for (int i = 0; i < 3; i++) { m[i * 4] = s[i]; m[i * 4 + 1] = u[i]; m[i * 4 + 2] = -fw[i]; }
    postMul(m);
    MatrixTranslate(-ex, -ey, -ez);
}
void Renderer::MatrixLookAtV(const RenderVec3* e, const RenderVec3* c, const RenderVec3* u) {
    MatrixLookAt(e->x, e->y, e->z, c->x, c->y, c->z, u->x, u->y, u->z);
}

void Renderer::StateSetColour(unsigned int abgr) { s_colour = abgr; }
void Renderer::StateSetFaceCull(bool on) { s_cull = on; }
void Renderer::StateSetTextureEnable(bool on) { s_texEnable = on; }
void Renderer::StateSetFrontFaceCCW(bool ccw) { s_frontCCW = ccw; }
void Renderer::StateSetBlendEnable(bool on) { s_blend = on; }
void Renderer::StateSetBlendFunc(eBlendFactor src, eBlendFactor dst, unsigned int fixSrc, unsigned int fixDst) {
    s_blendSrc = src; s_blendDst = dst; s_fixSrc = fixSrc; s_fixDst = fixDst;
}
void Renderer::StateSetAlphaTestEnable(bool on) { s_alphaTest = on; }
void Renderer::StateSetAlphaFunc(eCompare func, int ref, int) { s_alphaFunc = func; s_alphaRef = ref; }
void Renderer::StateSetDepthTestEnable(bool on) { s_depthTest = on; }
void Renderer::StateSetDepthWrite(bool on) { s_depthWrite = on; }
void Renderer::StateSetDepthFunc(eCompare func) { s_depthFunc = func; }
void Renderer::StateSetDepthBias(int offset) { s_depthBias = offset; }
void Renderer::StateSetTextureWrap(bool clamp) { s_clamp = clamp; }
void Renderer::StateSetTextureFunc(eTexFunc func, bool useTextureAlpha) { s_texFunc = func; s_texAlpha = useTextureAlpha; }
void Renderer::StateSetTextureLodSlope(float, float bias) { s_lodConst = false; s_lodValue = bias; }
void Renderer::StateSetFogEnable(bool on) { s_fog = on; }
void Renderer::StateSetFog(float n, float f, unsigned int abgr) { s_fogNear = n; s_fogFar = f; s_fogColour = abgr; }
void Renderer::StateSetLightingEnable(bool on) { s_lighting = on; }
void Renderer::StateSetLightEnable(int light, bool on) { s_light[light & 3] = on; }
void Renderer::StateSetLightDirection(int light, const RenderVec3* d) { s_lightDir[light & 3] = *d; }
void Renderer::StateSetLightColour(int light, unsigned int abgr) { s_lightColour[light & 3] = abgr; }
void Renderer::StateSetLightAmbientColour(unsigned int abgr) { s_ambient = abgr; }
void Renderer::StateSetLightMaterialFromVertex() {}
void Renderer::StateSetTextureOffset(float u, float v) { s_texOffset[0] = u; s_texOffset[1] = v; }
void Renderer::StateSetTextureMatrix(const float* m16) { memcpy(s_texMatrix, m16, sizeof s_texMatrix); }
void Renderer::StateSetTextureEnvColour(unsigned int abgr) { s_envColour = abgr; }
void Renderer::StateSetScissor(int x, int y, int w, int h) {
    if (x <= 0 && y <= 0 && x + w >= SW && y + h >= SH) { GX_SetScissor(VIEW_X, VIEW_Y, FBW, FBH); return; }
    int x0 = (int)(UI_OX + x * s_uiK), y0 = (int)(UI_OY + y * s_uiK), x1 = (int)(x0 + w * s_uiK), y1 = (int)(y0 + h * s_uiK);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > FBW) x1 = FBW;
    if (y1 > FBH) y1 = FBH;
    if (x1 <= x0 || y1 <= y0) { x0 = y0 = 0; x1 = y1 = 1; }
    GX_SetScissor(VIEW_X + x0, VIEW_Y + y0, x1 - x0, y1 - y0);
}
void Renderer::StateSetClearDepth(unsigned int depth) { s_clearDepth = depth; }
void Renderer::StateSetClearColour(unsigned int abgr) { s_clearColour = abgr; }
void Renderer::Clear(int flags) {
    s_lastValid = false;
    if (!(flags & (CLEAR_COLOUR | CLEAR_DEPTH))) return;
    const int shift[2] = { s_uiShift[0], s_uiShift[1] };
    s_uiShift[0] = s_uiShift[1] = 0;
    const float wasK = s_uiK; s_uiK = 1; applyMatrices(true, false, false, false); s_uiK = wasK;
    s_uiShift[0] = shift[0]; s_uiShift[1] = shift[1];
    applyChannels(false, false);
    applyTexGen(false, true);
    applyTev(false, false, false);
    GX_SetBlendMode(GX_BM_NONE, GX_BL_ONE, GX_BL_ZERO, GX_LO_CLEAR);
    GX_SetAlphaCompare(GX_ALWAYS, 0, GX_AOP_AND, GX_ALWAYS, 0);
    GX_SetZCompLoc(GX_TRUE);
    GX_SetZMode(GX_TRUE, GX_ALWAYS, flags & CLEAR_DEPTH ? GX_TRUE : GX_FALSE);
    GX_SetColorUpdate(flags & CLEAR_COLOUR ? GX_TRUE : GX_FALSE);
    GX_SetCullMode(GX_CULL_NONE);
    setVtxMode(0);

    const float x0 = -(float)FBW, y0 = -(float)FBH, x1 = 2.0f * FBW, y1 = 2.0f * FBH, z = (float)s_clearDepth;
    const float xy[4][2] = { { x0, y0 }, { x1, y0 }, { x1, y1 }, { x0, y1 } };
    GX_Begin(GX_QUADS, FMT_STREAM, 4);
    for (const float* p : xy) {
        const DecVtx v = { 0, 0, s_clearColour, 0, 0, 1, p[0], p[1], z };
        emit(v, false);
    }
    GX_End();
    GX_SetColorUpdate(GX_TRUE);
}
bool Renderer::StateGetBlendEnable() { return s_blend; }

void Renderer::DrawVertices(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }
void Renderer::DrawVerticesNoKick(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }
void Renderer::DrawVerticesScreen(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }

void Renderer::TextureSetFormat(int fmt, int mipLevels, bool swizzled) {
    s_tex.fmt = fmt;
    s_tex.levels = mipLevels < 0 ? 0 : mipLevels > TEXTURE_MAX_MIPS ? TEXTURE_MAX_MIPS : mipLevels;
    s_tex.swizzled = swizzled;
    for (int l = s_tex.levels + 1; l <= TEXTURE_MAX_MIPS; l++) s_tex.px[l] = 0;
}
void Renderer::TextureSetLevel(int level, int w, int h, int stride, const void* pixels) {
    if (level < 0 || level > TEXTURE_MAX_MIPS) return;
    s_tex.w[level] = w; s_tex.h[level] = h; s_tex.stride[level] = stride; s_tex.px[level] = pixels;
}
void Renderer::TextureFlush() {}
void Renderer::TextureSetPalette(const unsigned int* abgr, int entries) { s_tex.pal = abgr; s_tex.palEntries = entries; }
void Renderer::StateSetTextureFilter(eTexFilter min, eTexFilter mag) { s_minFilter = min; s_magFilter = mag; }
void Renderer::StateSetTextureLodAuto(float bias) { s_lodConst = false; s_lodValue = bias; }
void Renderer::StateSetTextureLodConst(float lod) { s_lodConst = true; s_lodValue = lod; }
void Renderer::StateSetTextureScale(float u, float v) { s_texScale[0] = u; s_texScale[1] = v; }
void Renderer::StateSetTextureProjection(eTexProjection src) { s_texProj = src; }
void* Renderer::TextureMemAlloc(unsigned int) { return 0; }
void Renderer::TextureMemFree(void*) {}
void Renderer::TextureForget(const void* p) {
    s_lastValid = false;
    for (size_t i = 0; i < s_texCache.size();) {
        bool uses = false;
        for (int l = 0; l <= s_texCache[i].src.levels; l++) uses |= s_texCache[i].src.px[l] == p;
        if (uses) {
            s_freeLater.push_back(s_texCache[i].data);
            s_texCache[i] = s_texCache.back();
            s_texCache.pop_back();
        } else i++;
    }
}

void* Renderer::FrameCopy(const void* src, int bytes) {
    void* p = arenaAlloc(bytes);
    if (p) memcpy(p, src, bytes);
    return p;
}
void* Renderer::FrameAlloc(int bytes) { return arenaAlloc(bytes); }
void* Renderer::FrameAllocPriority(int bytes) { return arenaAlloc(bytes); }
void* Renderer::ListAlloc(int bytes) { return arenaAlloc(bytes); }
unsigned int Renderer::FrameId() { return s_frameId; }
void Renderer::UiSpare(int* x, int* y) { *x = (int)((FBW / s_uiK - SW) / 2) - (int)(s_margin / s_uiK); *y = (int)((FBH / s_uiK - SH) / 2) - (int)(s_margin / s_uiK); }
void Renderer::UiScale(float k) { s_uiK = k; }
void Renderer::UiShift(int dx, int dy) { s_uiShift[0] = dx; s_uiShift[1] = dy; }
void Renderer::UiFill(bool on) { s_uiFill = on; }
#if MAX_LOCAL_PLAYERS > 1
void Renderer::ViewSet(int slot, int count, bool side) {
    const bool split = count > 1;
    const float tv = (480.0f / 272.0f) / s_tvK;
    FBW = split && side ? FRAME_W / 2 : FRAME_W;
    FBH = split && !side ? FRAME_H / 2 : FRAME_H;
    VIEW_X = side ? FBW * slot : 0;
    VIEW_Y = side ? 0 : FBH * slot;
    s_aspectK = split ? 1.0f : s_tvK;
    s_viewAspect = !split ? 480.0f / 272.0f : side ? tv / 2 : tv * 2;
    s_uiShift[0] = s_uiShift[1] = 0;
    s_lastValid = false;
    StateSetScissor(0, 0, SW, SH);
}
float Renderer::ViewAspect() { return s_viewAspect; }
#endif
