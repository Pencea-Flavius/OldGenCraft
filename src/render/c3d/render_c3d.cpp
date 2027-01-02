
#include "util/prof.h"
#include "render/render_manager.h"
#include "render/c3d/ctr_screens.h"
#include "platform/ctr/photo_ctr.h"
#include "render/gx/chunk_facing.h"
#include "util/mat4.h"
#include "gpu/texture.h"
#include <3ds.h>
#include <citro3d.h>
#include <png.h>
#include "platform/sys.h"
#include "shader_shbin.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

int g_fpsCap30 = 0;
extern bool g_worldBuilt;
static int s_steps = 1;
unsigned int g_vcSameRefresh, g_vcDrops, g_postLate, g_listBadFinish, g_listBadFinishSite;
unsigned int g_guStompPhase, g_guStompWhat, g_guStompCount, g_guRepairCount;
unsigned int g_frameAllocFails, g_frameAllocListFails, g_frameAllocNull, g_drawLiveHits, g_drawLiveDrv;
void chunkMeshFree(void* p);
unsigned int g_deferStalls, g_callCanaryBroken, g_listPeakBytes, g_listOverruns;
int g_vcLast, g_vcMin, g_vcMax, g_listBadFinishRet;

extern "C" u32 __ctru_linear_heap, __ctru_linear_heap_size;

static void flushCache(const void* p, u32 bytes) {
    static const bool direct = !envIsHomebrew();
    if (!direct || R_FAILED(svcFlushProcessDataCache(CUR_PROCESS_HANDLE, (u32)p, bytes))) GSPGPU_FlushDataCache(p, bytes);
}

namespace {
const int SW = Renderer::SCREEN_WIDTH, SH = Renderer::SCREEN_HEIGHT;
const int SCRH = 240;
int scrW(int s) { return s == CTR_TOP ? 400 : 320; }
C3D_RenderTarget* s_target[2];
bool s_drawnOn[2];
int s_on = -1;
bool s_inFrame = false;
unsigned int s_clearColour = 0, s_clearDepth = 0;
typedef CtrPlace Place;
float* s_measure = 0;
bool s_ui2d = false;
Place s_ui = { CTR_TOP, 0, 0, 1 };
int s_uiShift[2] = { 0, 0 };
bool s_uiFill = false, s_ui3d = false;

DVLB_s* s_dvlb;
shaderProgram_s s_prog;
int u_mvp, u_texm, u_dirx, u_diry, u_dirz, u_light, u_ambient, u_fog, u_packed;
C3D_Tex s_fogRamp;

const int ARENA_BYTES = 3 * 512 * 1024;
unsigned char* s_arena = 0;
int s_arenaUsed = 0;
unsigned int s_frameId = 1;
std::vector<void*> s_freeLater;
std::vector<C3D_Tex> s_texLater;

void* arenaAlloc(int bytes) {
    const int n = (bytes + 31) & ~31;
    if (bytes <= 0 || !s_arena || s_arenaUsed + n > ARENA_BYTES) return 0;
    void* p = s_arena + s_arenaUsed;
    s_arenaUsed += n;
    return p;
}
bool inArena(const void* p) { return p >= (const void*)s_arena && p < (const void*)(s_arena + ARENA_BYTES); }

struct Stack { RenderMatrix m[32]; int top; };
Stack s_stack[3];
int s_mode = Renderer::MATRIX_MODE_MODEL;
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
template <class T, class U> void put(T& v, U n);
bool s_changed = true;
template <class T, class U> void put(T& v, U n) { if (v != (T)n) { v = (T)n; s_changed = true; } }
void matrixSet() { if (s_mode != Renderer::MATRIX_MODE_MODEL) s_changed = true; }
void postMul(const float* m) { mul(cur(), cur(), m); matrixSet(); }
void rotate(int a, int b, float rad) {
    float* const m = cur();
    const float c = cosf(rad), s = sinf(rad);
    for (int i = 0; i < 4; i++) {
        const float p = m[a * 4 + i], q = m[b * 4 + i];
        m[a * 4 + i] = p * c + q * s;
        m[b * 4 + i] = q * c - p * s;
    }
    matrixSet();
}

unsigned int s_colour = 0xFFFFFFFFu;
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

GPU_TESTFUNC gpuCompare(int c) {
    static const GPU_TESTFUNC k[8] = { GPU_NEVER, GPU_ALWAYS, GPU_EQUAL, GPU_NOTEQUAL, GPU_LESS, GPU_LEQUAL, GPU_GREATER, GPU_GEQUAL };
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

bool s_lastValid = false;
struct CtrTex {
    Pending src;
    unsigned int palHash, usedFrame;
    C3D_Tex tex;
    int levels;
    int y0[TEXTURE_MAX_MIPS + 1], y1[TEXTURE_MAX_MIPS + 1];
    bool dirty;

    C3D_Tex fast;
    int up0[TEXTURE_MAX_MIPS + 1], up1[TEXTURE_MAX_MIPS + 1];
};

std::vector<CtrTex> s_texCache;
const unsigned int TEX_IDLE_FRAMES = 1800;

int bitsPerTexel(int fmt) {
    switch (fmt) {
        case TEX_FMT_8888: case TEX_FMT_T32: return 32;
        case TEX_FMT_T8: return 8;
        case TEX_FMT_T4: return 4;
        default: return 16;
    }
}
GPU_TEXCOLOR gpuFormat(int fmt) {
    return fmt == TEX_FMT_5650 ? GPU_RGB565 : fmt == TEX_FMT_5551 ? GPU_RGBA5551 : fmt == TEX_FMT_4444 ? GPU_RGBA4 : GPU_RGBA8;
}
int pow2(int n) { int p = 8; while (p < n) p *= 2; return p; }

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

unsigned char s_morton[8][8];

void tilesWritten(CtrTex& e, int l, unsigned char* dst, int a, int b);

void tileLevel(CtrTex& e, int l, int y0, int y1, int x0 = 0, int x1 = 1 << 30) {
    static unsigned char buf[4096];
    const Pending& t = e.src;
    const int w = t.w[l], h = t.h[l], tw = e.tex.width >> l, th = e.tex.height >> l;
    if (w > 1024 || !e.tex.data) return;
    unsigned char* const dst = (unsigned char*)C3D_TexGetImagePtr((C3D_Tex*)&e.tex, e.tex.data, l, 0);

    if (y1 >= h) y1 = th;
    if (x1 >= w) x1 = tw;
    const bool wide = gpuFormat(t.fmt) == GPU_RGBA8;
    for (int y = y0; y < y1; y++) {
        const unsigned char* row = fetchRow(t, l, y < h ? y : h - 1, buf);
        const unsigned char* mo = s_morton[y & 7];
        const int line = (y >> 3) * tw * 8;
        for (int x = x0; x < x1; x++) {
            const int sx = x < w ? x : w - 1, at = line + (x >> 3) * 64 + mo[x & 7];
            if (wide) {
                unsigned int c;
                if (t.fmt == TEX_FMT_8888 || t.fmt == TEX_FMT_T32) c = ((const unsigned int*)row)[sx];
                else {
                    const int i = t.fmt == TEX_FMT_T8 ? row[sx] : (row[sx / 2] >> ((sx & 1) * 4)) & 15;
                    c = t.pal && i < t.palEntries ? t.pal[i] : 0;
                }
                ((unsigned int*)dst)[at] = __builtin_bswap32(c);
            } else {
                const unsigned int p = ((const unsigned short*)row)[sx];
                unsigned int o;
                if (t.fmt == TEX_FMT_5650) o = (p & 31) << 11 | (p & 0x07E0) | p >> 11;
                else if (t.fmt == TEX_FMT_5551) o = (p & 31) << 11 | ((p >> 5) & 31) << 6 | ((p >> 10) & 31) << 1 | p >> 15;
                else o = (p & 15) << 12 | (p & 0xF0) << 4 | (p >> 4 & 0xF0) | p >> 12;
                ((unsigned short*)dst)[at] = (unsigned short)o;
            }
        }
    }
    const int bpp = wide ? 4 : 2;
    tilesWritten(e, l, dst, (y0 >> 3) * tw * 8 * bpp, ((y1 + 7) >> 3) * tw * 8 * bpp);
}

void tilesWritten(CtrTex& e, int l, unsigned char* dst, int a, int b) {
    if (!e.fast.data) { flushCache(dst + a, b - a); return; }
    const int base = (int)(dst - (unsigned char*)e.tex.data);
    if (e.up0[l] >= e.up1[l]) { e.up0[l] = base + a; e.up1[l] = base + b; }
    else { if (base + a < e.up0[l]) e.up0[l] = base + a; if (base + b > e.up1[l]) e.up1[l] = base + b; }
    s_lastValid = false;
}

int s_copies = 0;
bool toVram(CtrTex& e) {
    int need = 0;
    for (int l = 0; l <= e.levels; l++) if (e.up0[l] < e.up1[l]) {
        need++;
        flushCache((char*)e.tex.data + e.up0[l], e.up1[l] - e.up0[l]);
    }
    if (s_copies + need > 11) return false;
    s_copies += need;
    for (int l = 0; l <= e.levels; l++) {
        if (e.up0[l] < e.up1[l])
            C3D_SyncTextureCopy((u32*)((char*)e.tex.data + e.up0[l]), 0, (u32*)((char*)e.fast.data + e.up0[l]), 0, e.up1[l] - e.up0[l], 8);
        e.up0[l] = e.up1[l] = 0;
    }
    return true;
}
void tileDirty(CtrTex& e) {
    for (int l = 0; l <= e.levels; l++) {
        if (e.y0[l] < e.y1[l]) tileLevel(e, l, e.y0[l], e.y1[l]);
        e.y0[l] = e.y1[l] = 0;
    }
    e.dirty = false;
}
void dropTex(size_t i) {
    s_texLater.push_back(s_texCache[i].tex);
    if (s_texCache[i].fast.data) s_texLater.push_back(s_texCache[i].fast);
    s_texCache[i] = s_texCache.back();
    s_texCache.pop_back();
}
void dropIdle(unsigned int idle) {
    for (size_t i = 0; i < s_texCache.size();)
        if (s_frameId - s_texCache[i].usedFrame > idle) dropTex(i); else i++;
}
bool newTex(CtrTex& n) {
    memset(&n, 0, sizeof n);
    n.src = s_tex;
    const int w = pow2(s_tex.w[0]), h = pow2(s_tex.h[0]);
    if (w > 1024 || h > 1024) return false;
    n.levels = w == s_tex.w[0] && h == s_tex.h[0] ? s_tex.levels : 0;
    while (n.levels > 0 && (w < h ? w : h) >> n.levels < 8) n.levels--;
    C3D_TexInitParams p = { (u16)w, (u16)h, (u8)n.levels, gpuFormat(s_tex.fmt), GPU_TEX_2D, false };
    if (!C3D_TexInitWithParams(&n.tex, 0, p)) return false;
    for (int l = 0; l <= n.levels; l++) n.y1[l] = s_tex.h[l];
    n.dirty = true;
    return true;
}

bool s_noTex = false;
float s_texPad[2] = { 1, 1 };
float s_texSize[2] = { 1, 1 };
bool bindTexture() {
    if (!s_tex.px[0]) return false;
    for (int l = 1; l <= s_tex.levels; l++) if (!s_tex.px[l]) s_tex.levels = l - 1;
    static CtrTex once;
    CtrTex* t = 0;
    if (inArena(s_tex.px[0])) {
        if (!newTex(once)) return false;
        s_texLater.push_back(once.tex);
        t = &once;
    } else {
        const unsigned int ph = palHash(s_tex);
        for (CtrTex& e : s_texCache)
            if (e.src.px[0] == s_tex.px[0] && e.src.fmt == s_tex.fmt && e.src.w[0] == s_tex.w[0] && e.src.h[0] == s_tex.h[0] &&
                e.src.levels == s_tex.levels && e.src.swizzled == s_tex.swizzled && e.palHash == ph) { t = &e; break; }
        if (!t) {
            CtrTex n;
            if (!newTex(n)) { dropIdle(2); s_noTex = true; return false; }
            n.palHash = ph;
            C3D_TexInitParams p = { n.tex.width, n.tex.height, (u8)n.levels, n.tex.fmt, GPU_TEX_2D, true };
            if (!C3D_TexInitWithParams(&n.fast, 0, p)) n.fast.data = 0;
            s_texCache.push_back(n);
            t = &s_texCache.back();
        }
        t->src.pal = s_tex.pal;
        t->usedFrame = s_frameId;
    }
    if (t->dirty) tileDirty(*t);
    C3D_Tex& x = t->fast.data && toVram(*t) ? t->fast : t->tex;
    const bool mips = t->levels > 0 && (s_minFilter & 4);
    const bool soft = s_ui2d && s_ui.k != (float)(int)s_ui.k;
    C3D_TexSetFilter(&x, soft || s_magFilter & 1 ? GPU_LINEAR : GPU_NEAREST, soft || s_minFilter & 1 ? GPU_LINEAR : GPU_NEAREST);
    C3D_TexSetFilterMipmap(&x, s_minFilter & 2 ? GPU_LINEAR : GPU_NEAREST);
    const bool wrap = !s_clamp && x.width == s_tex.w[0], wrapV = !s_clamp && x.height == s_tex.h[0];
    C3D_TexSetWrap(&x, wrap ? GPU_REPEAT : GPU_CLAMP_TO_EDGE, wrapV ? GPU_REPEAT : GPU_CLAMP_TO_EDGE);
    int lo = 0, hi = mips ? t->levels : 0;
    if (mips && s_lodConst) { lo = (int)(s_lodValue + 0.5f); lo = lo < 0 ? 0 : lo > hi ? hi : lo; hi = lo; }
    x.minLevel = (u8)lo; x.maxLevel = (u8)hi;
    const float bias = mips && !s_lodConst ? s_lodValue : 0;
    x.lodBias = (u16)((int)(bias * 256.0f) & 0x1FFF);
    s_texSize[0] = x.width; s_texSize[1] = x.height;
    s_texPad[0] = (float)s_tex.w[0] / x.width; s_texPad[1] = (float)s_tex.h[0] / x.height;
    C3D_TexBind(0, &x);
    x.maxLevel = (u8)t->levels;
    return true;
}

LightLock s_touchLock;
bool s_touchReady = false;
std::vector<std::pair<const void*, size_t>> s_touched;
volatile bool s_touchPending = false;

void applyTouched() {
    if (!s_touchPending) return;
    LightLock_Lock(&s_touchLock);
    for (const auto& r : s_touched) {
        const unsigned char* a = (const unsigned char*)r.first;
        const unsigned char* e = a + r.second;
        for (CtrTex& t : s_texCache)
            for (int l = 0; l <= t.levels; l++) {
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
    LightLock_Unlock(&s_touchLock);
}

}
#if PROF
unsigned g_ctrStat[CTRS_N];
#define CTR_STAT(i, n) (g_ctrStat[i] += (unsigned)(n))
#else
#define CTR_STAT(i, n) ((void)0)
#endif
namespace {

struct Vtx { float x, y, z, u, v; unsigned int c; signed char n[4]; };
static_assert(sizeof(Vtx) == 28, "the streamed vertex is packed");
int s_vtxMode = -1;
unsigned short* s_quads = 0;
const int MAX_FACES = 16383;
float s_model[16];
const float s_vtxUnit = 32768.0f;
const ChunkFacing* s_facing = 0;

void setVtxMode(int mode) {
    if (mode == s_vtxMode) return;
    s_vtxMode = mode;
    C3D_AttrInfo* a = C3D_GetAttrInfo();
    AttrInfo_Init(a);
    if (mode == 1) {
        AttrInfo_AddLoader(a, 1, GPU_SHORT, 2);
        AttrInfo_AddLoader(a, 2, GPU_UNSIGNED_BYTE, 2);
        AttrInfo_AddLoader(a, 3, GPU_BYTE, 4);
        AttrInfo_AddLoader(a, 0, GPU_SHORT, 3);
    } else if (mode == 2) {
        AttrInfo_AddLoader(a, 1, GPU_FLOAT, 2);
        AttrInfo_AddLoader(a, 3, GPU_BYTE, 4);
        AttrInfo_AddLoader(a, 0, GPU_FLOAT, 3);
        AttrInfo_AddFixed(a, 2);
    } else {
        AttrInfo_AddLoader(a, 0, GPU_FLOAT, 3);
        AttrInfo_AddLoader(a, 1, GPU_FLOAT, 2);
        AttrInfo_AddLoader(a, 2, GPU_UNSIGNED_BYTE, 4);
        AttrInfo_AddLoader(a, 3, GPU_BYTE, 4);
    }
}
void vertsAt(const void* p, int stride) {
    C3D_BufInfo* b = C3D_GetBufInfo();
    BufInfo_Init(b);
    BufInfo_Add(b, p, stride, 4, 0x3210);
}

void drawFaces(const unsigned char* data, int left) {
    while (left > 0) {
        const int n = left < MAX_FACES ? left : MAX_FACES;
        vertsAt(data, 16);
        CTR_STAT(CTRS_FACES, n); CTR_STAT(CTRS_DRAWS, 1);
        C3D_DrawElements(GPU_TRIANGLES, n * 6, C3D_UNSIGNED_SHORT, s_quads);
        data += (size_t)n * 64;
        left -= n;
    }
}

void drawChunk(const unsigned char* data, int count) {
    setVtxMode(1);
    const ChunkFacing* f = s_facing;
    s_facing = 0;
    unsigned int sum = 0;
    if (f) for (int d = 0; d < 7; d++) sum += f->n[d];
    if (!f || !s_cull || sum * 6 != (unsigned int)count) { drawFaces(data, count / 6); return; }

    int start = 0, run = 0;
    float at3[3];
    mat4Eye(s_model, at3);
    for (int d = 0, at = 0; d < 7; at += f->n[d], d++) {
        bool seen = true;
        if (d < 6) {
            const float eye = at3[d >> 1] * s_vtxUnit;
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
    if (L.through || s_texProj == Renderer::TEXPROJ_NONE) return;
    const bool pos = s_texProj == Renderer::TEXPROJ_POSITION;
    const float a = pos ? o.x : o.u, b = pos ? o.y : o.v, c = pos ? o.z : 0;
    const float* m = s_texMatrix;
    o.u = m[0] * a + m[4] * b + m[8] * c + m[12];
    o.v = m[1] * a + m[5] * b + m[9] * c + m[13];
}
inline void emit(Vtx*& o, const DecVtx& v) {
    o->x = v.x; o->y = v.y; o->z = v.z; o->u = v.u; o->v = v.v; o->c = v.c;
    o->n[0] = (signed char)(v.nx * 127); o->n[1] = (signed char)(v.ny * 127); o->n[2] = (signed char)(v.nz * 127); o->n[3] = 0;
    o++;
}

float s_clip[16];

void drawLines(bool strip, int count, const unsigned char* data, const Layout& L) {
    const int lines = strip ? count - 1 : count / 2;
    if (lines <= 0) return;
    Vtx* const first = (Vtx*)arenaAlloc(lines * 4 * sizeof(Vtx));
    if (!first) return;
    Vtx* o = first;
    const float pw = 2.0f / scrW(s_on), ph = 2.0f / SCRH, half = 0.6f;
    for (int i = 0; i < lines; i++) {
        DecVtx d[2];
        float c[2][4];
        for (int e = 0; e < 2; e++) {
            fetch(L, data + (size_t)(strip ? i + e : i * 2 + e) * L.stride, d[e]);
            for (int r = 0; r < 4; r++) c[e][r] = s_clip[r] * d[e].x + s_clip[4 + r] * d[e].y + s_clip[8 + r] * d[e].z + s_clip[12 + r];
        }
        const float NEAR_W = 0.02f;
        if (c[0][3] < NEAR_W && c[1][3] < NEAR_W) continue;
        for (int e = 0; e < 2; e++) if (c[e][3] < NEAR_W) {
            const float t = (NEAR_W - c[e][3]) / (c[e ^ 1][3] - c[e][3]);
            for (int r = 0; r < 4; r++) c[e][r] += (c[e ^ 1][r] - c[e][r]) * t;
        }
        float x[2], y[2], z[2];
        for (int e = 0; e < 2; e++) { x[e] = c[e][0] / c[e][3]; y[e] = c[e][1] / c[e][3]; z[e] = c[e][2] / c[e][3]; }
        float dx = (x[1] - x[0]) / pw, dy = (y[1] - y[0]) / ph;
        const float l = sqrtf(dx * dx + dy * dy);
        if (l > 0) { dx *= half / l; dy *= half / l; } else { dx = half; dy = 0; }
        static const signed char side[4][2] = { { 0, 1 }, { 1, 1 }, { 1, -1 }, { 0, -1 } };
        for (const auto& s : side) {
            const int e = s[0];
            DecVtx v = d[e];
            v.x = x[e] - dy * s[1] * pw + (e ? dx : -dx) * pw;
            v.y = y[e] + dx * s[1] * ph + (e ? dy : -dy) * ph;
            v.z = z[e];
            emit(o, v);
        }
    }
    if (o == first) return;
    setVtxMode(0);
    vertsAt(first, sizeof(Vtx));
    C3D_CullFace(GPU_CULL_NONE);
    C3D_DrawElements(GPU_TRIANGLES, (int)(o - first) / 4 * 6, C3D_UNSIGNED_SHORT, s_quads);
}

Vtx* s_batch = 0;
int s_batchQuads = 0;
void flushBatch() {
    if (!s_batchQuads) return;
    setVtxMode(0);
    vertsAt(s_batch, sizeof(Vtx));
    C3D_DrawElements(GPU_TRIANGLES, s_batchQuads * 6, C3D_UNSIGNED_SHORT, s_quads);
    CTR_STAT(CTRS_DRAWS, 1);
    s_batchQuads = 0;
}

Vtx* s_block = 0;
int s_blockLeft = 0;
Vtx* batchQuads(int quads) {
    if (quads > s_blockLeft) {
        flushBatch();
        const int n = quads > 128 ? quads : 128;
        s_block = (Vtx*)arenaAlloc(n * 4 * sizeof(Vtx));
        s_blockLeft = s_block ? n : 0;
        if (!s_block) return 0;
    }
    if (!s_batchQuads) s_batch = s_block;
    Vtx* const at = s_block;
    s_block += quads * 4; s_blockLeft -= quads; s_batchQuads += quads;
    return at;
}

struct Kept { const void* src; Vtx* v; int count, cap; unsigned int colour; };
Kept s_kept[8] = {};
Kept* keptOf(const void* p) { if (p) for (Kept& k : s_kept) if (k.src == p) return &k; return 0; }

struct Again { const void* src; const Vtx* v; int count; unsigned int frame; };
Again s_again[32];
Again& againOf(const void* p) { return s_again[(u32)p >> 5 & 31]; }

void drawStream(Renderer::ePrimitiveType prim, int count, const unsigned char* data, const Layout& L, bool fullRect) {
    CTR_STAT(CTRS_VERTS, count); CTR_STAT(CTRS_DRAWS, prim != Renderer::PRIMITIVE_TYPE_SPRITES);
    DecVtx a, b;
    if (prim == Renderer::PRIMITIVE_TYPE_SPRITES) {
        for (int left = count / 2; left > 0;) {
            const int quads = left < MAX_FACES ? left : MAX_FACES;
            Vtx* o = batchQuads(quads);
            if (!o) return;
            for (int q = 0; q < quads; q++, data += 2 * L.stride) {
                fetch(L, data, a);
                fetch(L, data + L.stride, b);
                if (fullRect) { a.x = a.y = -2000.0f; b.x = b.y = 4000.0f; }
                DecVtx c = b;
                c.x = a.x; c.y = a.y; c.u = a.u; c.v = a.v; emit(o, c);
                c = b; c.y = a.y; c.v = a.v; emit(o, c);
                emit(o, b);
                c = b; c.x = a.x; c.u = a.u; emit(o, c);
            }
            left -= quads;
        }
        return;
    }
    if (prim == Renderer::PRIMITIVE_TYPE_LINE_LIST || prim == Renderer::PRIMITIVE_TYPE_LINE_STRIP) {
        drawLines(prim == Renderer::PRIMITIVE_TYPE_LINE_STRIP, count, data, L);
        return;
    }

    struct Pct { float u, v; unsigned int c; float x, y, z; };
    if (prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST && count % 6 == 0 && count / 6 <= MAX_FACES && L.ts == 4 && L.cs == 4 && L.ps == 4 &&
        L.no < 0 && L.stride == (int)sizeof(Pct) && !L.through && s_texProj == Renderer::TEXPROJ_NONE && !((size_t)data & 3) && !keptOf(data)) {
        const Pct* p = (const Pct*)data;
        const int quads = count / 6;
        Again& was = againOf(data);
        if (was.src == data && was.count == count && was.frame == s_frameId) {
            setVtxMode(0);
            vertsAt(was.v, sizeof(Vtx));
            C3D_DrawElements(GPU_TRIANGLES, count, C3D_UNSIGNED_SHORT, s_quads);
            return;
        }
        int q = 0;
        for (; q < quads; q++)
            if (memcmp(&p[q * 6], &p[q * 6 + 3], sizeof(Pct)) || memcmp(&p[q * 6 + 2], &p[q * 6 + 4], sizeof(Pct))) break;
        Vtx* const first = q == quads ? (Vtx*)arenaAlloc(quads * 4 * (int)sizeof(Vtx)) : 0;
        if (first) {
            Vtx* o = first;
            for (q = 0; q < quads; q++, p += 6)
                for (int i = 0; i < 4; i++, o++) {
                    const Pct& v = p[i < 3 ? i : 5];
                    o->x = v.x; o->y = v.y; o->z = v.z; o->u = v.u; o->v = v.v; o->c = v.c;
                    o->n[0] = o->n[1] = 0; o->n[2] = 127; o->n[3] = 0;
                }
            if (inArena(data)) { was.src = data; was.v = first; was.count = count; was.frame = s_frameId; }
            setVtxMode(0);
            vertsAt(first, sizeof(Vtx));
            C3D_DrawElements(GPU_TRIANGLES, count, C3D_UNSIGNED_SHORT, s_quads);
            return;
        }
    }
    const GPU_Primitive_t mode = prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP ? GPU_TRIANGLE_STRIP :
                                 prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_FAN ? GPU_TRIANGLE_FAN : GPU_TRIANGLES;
    Kept* k = keptOf(data);
    if (k && count > k->cap) {
        linearFree(k->v);
        k->v = (Vtx*)linearAlloc(count * sizeof(Vtx));
        k->cap = k->v ? count : 0;
        k->count = 0;
    }
    if (k && !k->v) k = 0;
    Vtx* const first = k ? k->v : (Vtx*)arenaAlloc(count * (int)sizeof(Vtx));
    if (!first) return;
    if (!k || k->count != count || (L.co < 0 && k->colour != s_colour)) {
        Vtx* o = first;
        for (int i = 0; i < count; i++, data += L.stride) { fetch(L, data, a); emit(o, a); }
        if (k) { k->count = count; k->colour = s_colour; flushCache(first, count * sizeof(Vtx)); }
    }
    setVtxMode(0);
    vertsAt(first, sizeof(Vtx));
    C3D_DrawArrays(mode, 0, count);
}

struct Box { const void* src; unsigned char* v; unsigned int frame; volatile bool fresh; };
const int BOXES = 512, BOX_VERTS = 36, BOX_BYTES = BOX_VERTS * 24;
Box s_box[BOXES];
bool drawBox(const unsigned char* data) {
    unsigned int at = ((u32)data >> 5) * 2654435761u >> 23;
    int tries = 0;
    while (s_box[at].src && s_box[at].src != data) { if (++tries == 16) return false; at = (at + 1) % BOXES; }
    Box& b = s_box[at];
    if (!b.v) b.v = (unsigned char*)linearAlloc(BOX_BYTES);
    if (!b.v) return false;
    b.src = data;
    if (b.fresh && (memcmp(b.v, data, 24) || memcmp(b.v + BOX_BYTES - 24, data + BOX_BYTES - 24, 24))) b.fresh = false;
#if CTR_CHECK_STATE
    if (b.fresh && memcmp(b.v, data, BOX_BYTES)) printf("BOX STALE\n");
#endif
    if (!b.fresh) {
        if (b.frame == s_frameId) return false;
        b.fresh = true;
        memcpy(b.v, data, BOX_BYTES);
        flushCache(b.v, BOX_BYTES);
    }
    b.frame = s_frameId;
    setVtxMode(2);
    C3D_BufInfo* i = C3D_GetBufInfo();
    BufInfo_Init(i);
    BufInfo_Add(i, b.v, 24, 3, 0x210);
    C3D_FixedAttribSet(3, (float)(s_colour & 255), (float)(s_colour >> 8 & 255), (float)(s_colour >> 16 & 255), (float)(s_colour >> 24));
    C3D_DrawArrays(GPU_TRIANGLES, 0, BOX_VERTS);
    CTR_STAT(CTRS_DRAWS, 1);
    return true;
}

const float Z_NEAR = 50000.0f, Z_FAR = 10000.0f;
void unif(int id, float x, float y, float z, float w) { C3D_FVUnifSet(GPU_VERTEX_SHADER, id, x, y, z, w); }

void loadClip(const float* m) {
    unif(u_mvp, m[1], m[5], m[9], m[13]);
    unif(u_mvp + 1, -m[0], -m[4], -m[8], -m[12]);
    unif(u_mvp + 2, 0.5f * (m[2] - m[3]), 0.5f * (m[6] - m[7]), 0.5f * (m[10] - m[11]), 0.5f * (m[14] - m[15]));
    unif(u_mvp + 3, m[3], m[7], m[11], m[15]);
}

float s_eye[16], s_proj[16];

bool lightOn(int i) { return s_light[i] && (s_lightColour[i] & 0xFFFFFF); }

void loadModel(bool lit, bool chunk) {
    const float* model = top(Renderer::MATRIX_MODE_MODEL);
    mul(s_model, s_eye, model);
    mul(s_clip, s_proj, s_model);
    if (chunk) {
        float m[16];
        for (int i = 0; i < 16; i++) m[i] = i < 12 ? s_clip[i] / 32768.0f : s_clip[i];
        loadClip(m);
    } else loadClip(s_clip);
    if (!lit) return;

    float d[3][4], len[4];
    for (int i = 0; i < 4; i++) {
        const RenderVec3& w = s_lightDir[i];
        len[i] = lightOn(i) ? sqrtf(w.x * w.x + w.y * w.y + w.z * w.z) : 0;
    }
    for (int c = 0; c < 3; c++) {
        const float* v = model + c * 4;
        const float l = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), k = l > 0 ? 1.0f / (127.0f * l) : 0;
        for (int i = 0; i < 4; i++) {
            const RenderVec3& w = s_lightDir[i];
            d[c][i] = len[i] > 0 ? (v[0] * w.x + v[1] * w.y + v[2] * w.z) * k / len[i] : 0;
        }
    }
    unif(u_dirx, d[0][0], d[0][1], d[0][2], d[0][3]);
    unif(u_diry, d[1][0], d[1][1], d[1][2], d[1][3]);
    unif(u_dirz, d[2][0], d[2][1], d[2][2], d[2][3]);
}

void uiPlace(float* k, float* x, float* y) {
    *k = s_ui.k; *x = s_ui.x + s_uiShift[0] * s_ui.k; *y = s_ui.y + s_uiShift[1] * s_ui.k;
    if (!s_uiFill) return;
    const float w = (float)scrW(s_ui.screen);
    *k = w / SW > (float)SCRH / SH ? w / SW : (float)SCRH / SH;
    *x = (w - SW * *k) * 0.5f; *y = (SCRH - SH * *k) * 0.5f;
}

void applyMatrices(bool through, bool lit, bool chunk, bool fogOn) {
    const float W = (float)scrW(s_on), H = (float)SCRH;
    float k, ox, oy;
    uiPlace(&k, &ox, &oy);
    if (through) {
        float m[16];
        memset(m, 0, sizeof m);
        m[0] = 2 * k / W; m[12] = 2 * ox / W - 1;
        m[5] = -2 * k / H; m[13] = 1 - 2 * oy / H;
        m[10] = -2.0f / 65535.0f; m[14] = 1; m[15] = 1;
        loadClip(m);
        C3D_DepthMap(true, -1.0f, 0.0f);
    } else {
        memcpy(s_proj, top(Renderer::MATRIX_MODE_PROJECTION), sizeof s_proj);
        memcpy(s_eye, top(Renderer::MATRIX_MODE_VIEW), sizeof s_eye);
        const bool world = s_proj[11] != 0 && s_on == CTR_TOP;

        const float kx = world ? ((float)SW / SH) / (W / H) : k * SW / W, ky = world ? 1.0f : k * SH / H;
        const float tx = world ? 0 : (2 * ox + k * SW) / W - 1, ty = world ? 0 : 1 - (2 * oy + k * SH) / H;
        for (int c = 0; c < 4; c++) {
            float* p = s_proj + c * 4;
            p[0] = p[0] * kx + p[3] * tx;
            p[1] = p[1] * ky + p[3] * ty;
        }
        loadModel(lit, chunk);
        C3D_DepthMap(true, -(Z_NEAR - Z_FAR) / 65535.0f, (Z_FAR + s_depthBias) / 65535.0f);
    }
    if (lit) {
        float a[3];
        for (int c = 0; c < 3; c++) a[c] = (float)(s_ambient >> (8 * c) & 255) / 255.0f;
        unif(u_ambient, a[0], a[1], a[2], 0);
        for (int i = 0; i < 4; i++) {
            const unsigned int c = lightOn(i) ? s_lightColour[i] : 0;
            unif(u_light + i, (c & 255) / 255.0f, (c >> 8 & 255) / 255.0f, (c >> 16 & 255) / 255.0f, 0);
        }
    } else {
        unif(u_ambient, 1, 1, 1, 0);
        unif(u_dirx, 0, 0, 0, 0); unif(u_diry, 0, 0, 0, 0); unif(u_dirz, 0, 0, 0, 0);
    }
    if (fogOn) {
        const float f = 1.0f / (s_fogFar > s_fogNear ? s_fogFar - s_fogNear : 1.0f), s = 63.0f / 64.0f;
        unif(u_fog, f * s, 0.5f / 64.0f - s_fogNear * f * s, 0, 0);
    }
}

void applyTexEnv(bool tex, bool fogOn) {
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e);
    if (!tex) C3D_TexEnvSrc(e, C3D_Both, GPU_PRIMARY_COLOR);
    else {
        C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR);
        switch (s_texFunc) {
            case Renderer::TEXFUNC_DECAL:
                C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, GPU_TEXTURE0);
                C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
                C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE); break;
            case Renderer::TEXFUNC_BLEND:
                C3D_TexEnvSrc(e, C3D_RGB, GPU_CONSTANT, GPU_PRIMARY_COLOR, GPU_TEXTURE0);
                C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
                C3D_TexEnvColor(e, s_envColour); break;
            case Renderer::TEXFUNC_REPLACE: C3D_TexEnvFunc(e, C3D_RGB, GPU_REPLACE); break;
            case Renderer::TEXFUNC_ADD:     C3D_TexEnvFunc(e, C3D_RGB, GPU_ADD); break;
            default:                        C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE); break;
        }
        if (!s_texAlpha || s_texFunc == Renderer::TEXFUNC_DECAL) C3D_TexEnvSrc(e, C3D_Alpha, GPU_PRIMARY_COLOR);
        else if (s_texFunc != Renderer::TEXFUNC_REPLACE) C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
    }
    e = C3D_GetTexEnv(1);
    C3D_TexEnvInit(e);
    if (!fogOn) return;
    C3D_TexEnvSrc(e, C3D_RGB, GPU_CONSTANT, GPU_PREVIOUS, GPU_TEXTURE1);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    C3D_TexEnvColor(e, s_fogColour);
}

GPU_BLENDFACTOR blendFactor(int f, unsigned int fix, bool src) {
    switch (f) {
        case Renderer::BLEND_OTHER_COLOUR: return src ? GPU_DST_COLOR : GPU_SRC_COLOR;
        case Renderer::BLEND_ONE_MINUS_OTHER_COLOUR: return src ? GPU_ONE_MINUS_DST_COLOR : GPU_ONE_MINUS_SRC_COLOR;
        case Renderer::BLEND_SRC_ALPHA: return GPU_SRC_ALPHA;
        case Renderer::BLEND_ONE_MINUS_SRC_ALPHA: return GPU_ONE_MINUS_SRC_ALPHA;
        case Renderer::BLEND_DST_ALPHA: return GPU_DST_ALPHA;
        case Renderer::BLEND_ONE_MINUS_DST_ALPHA: return GPU_ONE_MINUS_DST_ALPHA;
        default: break;
    }
    fix &= 0xFFFFFF;
    if (!fix) return GPU_ZERO;
    if (fix == 0xFFFFFF) return GPU_ONE;
    C3D_BlendingColor(fix | 0xFF000000u);
    return GPU_CONSTANT_COLOR;
}

int s_scissor[4] = { 0, 0, SW, SH };
void applyScissor() {
    const int W = scrW(s_on);
    if (s_scissor[0] <= 0 && s_scissor[1] <= 0 && s_scissor[0] + s_scissor[2] >= SW && s_scissor[1] + s_scissor[3] >= SH) {
        C3D_SetScissor(GPU_SCISSOR_DISABLE, 0, 0, 0, 0);
        return;
    }
    float k, ox, oy;
    uiPlace(&k, &ox, &oy);
    int x0 = (int)floorf(ox + s_scissor[0] * k), y0 = (int)floorf(oy + s_scissor[1] * k);
    int x1 = (int)ceilf(ox + (s_scissor[0] + s_scissor[2]) * k), y1 = (int)ceilf(oy + (s_scissor[1] + s_scissor[3]) * k);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > SCRH) y1 = SCRH;
    if (x1 <= x0 || y1 <= y0) { x0 = y0 = 0; x1 = y1 = 1; }
    C3D_SetScissor(GPU_SCISSOR_NORMAL, SCRH - y1, W - x1, SCRH - y0, W - x0);
}

struct DrawState {
    float proj[16], view[16], fog[2], texScale[2], texOffset[2], lod;
    RenderVec3 lightDir[4];
    unsigned int lightColour[4], ambient, fogColour, fixSrc, fixDst, env;
    int alphaFunc, alphaRef, depthFunc, depthBias, blendSrc, blendDst, texFunc, texProj, minF, magF, shift[2], scissor[4];
    Place ui;
    unsigned char on[21];
    Pending tex;
};
DrawState s_last;

void drawState(DrawState& k, bool lit, bool through, bool chunk, bool sprites) {
    memset(&k, 0, sizeof k);
    memcpy(k.proj, top(Renderer::MATRIX_MODE_PROJECTION), sizeof k.proj);
    memcpy(k.view, top(Renderer::MATRIX_MODE_VIEW), sizeof k.view);
    k.fog[0] = s_fogNear; k.fog[1] = s_fogFar;
    memcpy(k.texScale, s_texScale, sizeof k.texScale); memcpy(k.texOffset, s_texOffset, sizeof k.texOffset);
    k.lod = s_lodValue;
    memcpy(k.lightDir, s_lightDir, sizeof k.lightDir); memcpy(k.lightColour, s_lightColour, sizeof k.lightColour);
    k.ambient = s_ambient; k.fogColour = s_fogColour; k.fixSrc = s_fixSrc; k.fixDst = s_fixDst; k.env = s_envColour;
    k.alphaFunc = s_alphaFunc; k.alphaRef = s_alphaRef; k.depthFunc = s_depthFunc; k.depthBias = s_depthBias;
    k.blendSrc = s_blendSrc; k.blendDst = s_blendDst; k.texFunc = s_texFunc; k.texProj = s_texProj;
    k.minF = s_minFilter; k.magF = s_magFilter; k.shift[0] = s_uiShift[0]; k.shift[1] = s_uiShift[1];
    memcpy(k.scissor, s_scissor, sizeof k.scissor);
    k.ui.screen = s_ui.screen; k.ui.x = s_ui.x; k.ui.y = s_ui.y; k.ui.k = s_ui.k;
    const bool on[] = { s_blend, s_texEnable, lit, s_fog, s_cull, s_frontCCW, s_alphaTest, s_depthTest, s_depthWrite,
                        s_texAlpha, s_clamp, s_lodConst, s_light[0], s_light[1], s_light[2], s_light[3],
                        through, chunk, sprites, s_uiFill };
    static_assert(sizeof on <= sizeof k.on, "room for every switch");
    memcpy(k.on, on, sizeof on);
    memcpy(&k.tex, &s_tex, sizeof k.tex);
}

void drawOn(int screen) {
    if (screen == s_on) return;
    flushBatch();
    s_on = screen;
    s_lastValid = false;
    if (!s_drawnOn[screen]) {
        s_drawnOn[screen] = true;
        const unsigned int c = screen == CTR_TOP ? s_clearColour : 0;
        C3D_RenderTargetClear(s_target[screen], C3D_CLEAR_ALL, __builtin_bswap32(c | 0xFF000000u), 0);
    }
    C3D_FrameDrawOn(s_target[screen]);
}

void draw(Renderer::ePrimitiveType prim, int count, const void* data, int vType) {
    if (count <= 0 || !data || !s_inFrame) return;
    if (s_touchPending) { applyTouched(); s_lastValid = false; }
    const Layout L = layoutOf(vType);
    const bool through = L.through, sprites = prim == Renderer::PRIMITIVE_TYPE_SPRITES;
    const bool lines = prim == Renderer::PRIMITIVE_TYPE_LINE_LIST || prim == Renderer::PRIMITIVE_TYPE_LINE_STRIP;
    const bool world = !through && top(Renderer::MATRIX_MODE_PROJECTION)[11] != 0;
    drawOn(world && !s_ui3d ? CTR_TOP : s_ui.screen);
    const bool lit = s_lighting && !through && L.no >= 0;
    const bool chunk = vType == Renderer::VERTEX_TYPE_CHUNK && prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST;
    const bool fogOn = s_fog && world && !lines;
    static DrawState now;

    static int lastKind = -1;
    const int kind = chunk | sprites << 1 | through << 2 | lit << 3 | fogOn << 4 | vType << 5;
    const bool run = !lines && kind == lastKind && s_lastValid && !s_changed;
    if (!run || !sprites || !through) flushBatch();
#if CTR_CHECK_STATE
    if (run) { drawState(now, lit, through, chunk, sprites); if (memcmp(&now, &s_last, sizeof now)) printf("STATE MISSED\n"); static int n; if (++n % 5000 == 0) printf("STATE %d runs\n", n); }
#endif
    if (!run) { drawState(now, lit, through, chunk, sprites); CTR_STAT(CTRS_STATES, 1); }
    s_changed = false; lastKind = kind;

    bool tex = s_texEnable;
    if (run || (s_lastValid && memcmp(&now, &s_last, sizeof now) == 0)) {
        if (!through) loadModel(lit, chunk);
    } else {
        memcpy(&s_last, &now, sizeof now);
        s_ui2d = through;
        tex = s_texEnable && bindTexture();

        s_lastValid = !lines && (!s_texEnable || (tex && s_tex.fmt != TEX_FMT_T8 && s_tex.fmt != TEX_FMT_T4 && !inArena(s_tex.px[0])));
        applyMatrices(through, lit, chunk, fogOn);
        C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_packed, chunk);
        if (tex) {
            const float u = through ? 1.0f / s_texSize[0] : s_texScale[0] * s_texPad[0] / (chunk ? 32768.0f : 1.0f);
            const float v = through ? 1.0f / s_texSize[1] : s_texScale[1] * s_texPad[1] / (chunk ? 32768.0f : 1.0f);

            if (!through && s_texProj != Renderer::TEXPROJ_NONE) unif(u_texm, s_texPad[0], -s_texPad[1], 0, 1);
            else unif(u_texm, u, -v, through ? 0 : s_texOffset[0] * s_texPad[0], 1 - (through ? 0 : s_texOffset[1] * s_texPad[1]));
        }
        applyTexEnv(tex, fogOn);
        if (s_blend) {
            const GPU_BLENDFACTOR a = blendFactor(s_blendSrc, s_fixSrc, true), b = blendFactor(s_blendDst, s_fixDst, false);
            C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, a, b, a, b);
        } else C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
        C3D_AlphaTest(s_alphaTest, gpuCompare(s_alphaFunc), s_alphaRef);
        C3D_DepthTest(s_depthTest, gpuCompare(s_depthFunc), s_depthTest && s_depthWrite ? GPU_WRITE_ALL : GPU_WRITE_COLOR);

        C3D_CullFace(!s_cull || sprites ? GPU_CULL_NONE : s_frontCCW ? GPU_CULL_BACK_CCW : GPU_CULL_FRONT_CCW);
        applyScissor();
    }
    if (lines) {
        if (through) {
            float k, ox, oy;
            uiPlace(&k, &ox, &oy);
            memset(s_clip, 0, sizeof s_clip);
            s_clip[0] = 2 * k / scrW(s_on); s_clip[12] = 2 * ox / scrW(s_on) - 1;
            s_clip[5] = -2 * k / SCRH; s_clip[13] = 1 - 2 * oy / SCRH;
            s_clip[10] = -2.0f / 65535.0f; s_clip[14] = 1; s_clip[15] = 1;
        }
        float id[16];
        identity(id);
        loadClip(id);
    }
    if (chunk) { drawChunk((const unsigned char*)data, count); return; }

    bool fullRect = false;
    if (sprites && through && !tex && !s_uiFill && count == 2) {
        DecVtx a, b;
        fetch(L, (const unsigned char*)data, a);
        fetch(L, (const unsigned char*)data + L.stride, b);
        fullRect = a.x <= 0 && a.y <= 0 && b.x >= SW && b.y >= SH;
    }
    if (s_measure && s_ui.screen == CTR_BOTTOM && through && !fullRect && !s_uiFill)
        for (int i = 0; i < count; i++) {
            DecVtx a;
            fetch(L, (const unsigned char*)data + i * L.stride, a);
            const float x0 = (float)s_scissor[0], y0 = (float)s_scissor[1], x1 = x0 + s_scissor[2], y1 = y0 + s_scissor[3];
            const float up = (float)s_uiShift[1];
            const float x = a.x < x0 ? x0 : a.x > x1 ? x1 : a.x, y = (a.y < y0 ? y0 : a.y > y1 ? y1 : a.y) + up;
            if (x < s_measure[0]) s_measure[0] = x;
            if (y < s_measure[1]) s_measure[1] = y;
            if (x > s_measure[2]) s_measure[2] = x;
            if (y > s_measure[3]) s_measure[3] = y;
        }
    if (vType == Renderer::VERTEX_TYPE_PTN && count == BOX_VERTS && prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST &&
        s_texProj == Renderer::TEXPROJ_NONE && !inArena(data) && drawBox((const unsigned char*)data)) return;
    drawStream(prim, count, (const unsigned char*)data, L, fullRect);
}
}

void renderC3dPixelsWritten(const void* p, size_t bytes) {
    if (!p || !bytes) return;
    if (Kept* k = keptOf(p)) k->count = 0;
    if ((u32)p - __ctru_linear_heap < __ctru_linear_heap_size) { flushCache(p, bytes); return; }
    if (!s_touchReady) return;
    for (Box& b : s_box) if (b.src && (u32)b.src < (u32)p + bytes && (u32)p < (u32)b.src + BOX_BYTES) b.fresh = false;
    LightLock_Lock(&s_touchLock);
    s_touched.push_back({ p, bytes });
    s_touchPending = true;
    LightLock_Unlock(&s_touchLock);
}

void renderC3dKeep(const void* mesh) {
    if (!mesh) { for (Kept& k : s_kept) { k.src = 0; k.count = 0; } return; }
    if (keptOf(mesh)) return;
    for (Kept& k : s_kept) if (!k.src) { k.src = mesh; k.count = 0; return; }
}
void renderGxFacing(const ChunkFacing* f) { s_facing = f; }

bool renderC3dTiles(const void* px, int x, int y, int size, unsigned int* store, bool save) {
    if (!px || !store) return false;
    unsigned int* const from = store;
    bool any = false;

    for (CtrTex& t : s_texCache)
        for (int l = 0; l <= t.levels; l++) {
            if (t.src.px[l] != px) continue;
            const int tw = t.tex.width >> l, th = t.tex.height >> l, b = size < 8 ? size : 8;
            if (!t.tex.data || t.src.fmt != TEX_FMT_8888 || t.src.w[l] != tw || t.src.h[l] != th) return false;
            if (t.dirty && t.y0[l] < t.y1[l]) return false;
            unsigned char* const dst = (unsigned char*)C3D_TexGetImagePtr(&t.tex, t.tex.data, l, 0);
            store = from;
            for (int by = y; by < y + size; by += b)
                for (int bx = x; bx < x + size; bx += b, store += b * b) {
                    unsigned int* const at = (unsigned int*)dst + (by >> 3) * tw * 8 + (bx >> 3) * 64 + s_morton[by & 7][bx & 7];
                    if (save) memcpy(store, at, b * b * 4); else memcpy(at, store, b * b * 4);
                }
            if (!save) tilesWritten(t, l, dst, (y >> 3) * tw * 32, ((y + size + 7) >> 3) * tw * 32);
            if (save) return true;
            any = true;
        }
    return any;
}

void renderGxTexelsWritten(const void* px, int x, int y, int w, int h) {
    if (!px) return;
    for (CtrTex& t : s_texCache)
        for (int l = 0; l <= t.levels; l++) {
            if (t.src.px[l] != px || (t.dirty && t.y0[l] < t.y1[l])) continue;
            if (t.src.swizzled) { t.y0[l] = 0; t.y1[l] = t.src.h[l]; t.dirty = true; s_lastValid = false; }
            else tileLevel(t, l, y, y + h, x, x + w);
        }
}

CtrPlace ctrUi(int screen, float x, float y, float k) {
    const CtrPlace was = s_ui;
    s_changed = true;
    s_ui.screen = screen; s_ui.x = x; s_ui.y = y; s_ui.k = k;
    return was;
}
void ctrMeasure(float* box) { s_measure = box; }
void ctrUi3d(bool on) { s_ui3d = on; }

static bool s_hidden = false;

static volatile u32 s_refreshes = 0, s_refreshAt[2];
static u32 s_startedAt = 0, s_sentAt = 0;
static const u32 GEN_SHARE = 6000;
static u32 nowTicks() { return (u32)(svcGetSystemTick() >> 8); }
static void onRefresh(void* screen) {
    s_refreshAt[screen != 0] = nowTicks();
    if (!screen) s_refreshes++;
}
static void send() {
    flushBatch();
    flushCache(s_arena, s_arenaUsed ? s_arenaUsed : 32);
    profBegin(PROF_VBLANK);
    const u32 done = s_sentAt + (u32)(C3D_GetDrawingTime() * (float)(CPU_TICKS_PER_MSEC / 256.0)) + 1;

    while (!s_hidden && nowTicks() - s_sentAt < 200000u && ((s32)(s_refreshAt[0] - done) < 0 || (s32)(s_refreshAt[1] - done) < 0)) gspWaitForAnyEvent();
    profEnd(PROF_VBLANK);
    CTR_STAT(CTRS_GPU_US, C3D_GetDrawingTime() * 1000.0f);
    s_sentAt = nowTicks();
    C3D_FrameEnd(0);
    CTR_STAT(CTRS_END_US, nowTicks() - s_sentAt);
    s_inFrame = false;
}
static void showOn(bool on) {
    const u32 flags = GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) |
                      GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) |
                      GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO);
    for (int s = 0; s < 2; s++)
        C3D_RenderTargetSetOutput(on ? s_target[s] : 0, s == CTR_TOP ? GFX_TOP : GFX_BOTTOM, GFX_LEFT, flags);
}
void Renderer::Initialise() {
    gfxInitDefault();
    gfxSet3D(false);
    C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 3);
    for (int s = 0; s < 2; s++) {
        s_target[s] = C3D_RenderTargetCreate(SCRH, scrW(s), GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
    }
    showOn(true);
    s_dvlb = DVLB_ParseFile((u32*)shader_shbin, shader_shbin_size);
    shaderProgramInit(&s_prog);
    shaderProgramSetVsh(&s_prog, &s_dvlb->DVLE[0]);
    C3D_BindProgram(&s_prog);
    const auto at = [](const char* n) { return shaderInstanceGetUniformLocation(s_prog.vertexShader, n); };
    u_mvp = at("mvp"); u_texm = at("texm"); u_dirx = at("dirx"); u_diry = at("diry"); u_dirz = at("dirz");
    u_light = at("light"); u_ambient = at("ambient"); u_fog = at("fog"); u_packed = at("packed565");

    s_arena = (unsigned char*)linearMemAlign(ARENA_BYTES, 64);
    s_quads = (unsigned short*)linearAlloc(MAX_FACES * 12);
    static const unsigned char corner[6] = { 0, 1, 2, 2, 3, 0 };
    for (int i = 0; s_quads && i < MAX_FACES * 6; i++) s_quads[i] = (unsigned short)(i / 6 * 4 + corner[i % 6]);
    flushCache(s_quads, MAX_FACES * 12);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++) {
            int m = 0;
            for (int b = 0; b < 3; b++) m |= (x >> b & 1) << (2 * b) | (y >> b & 1) << (2 * b + 1);
            s_morton[y][x] = (unsigned char)m;
        }
    C3D_TexInit(&s_fogRamp, 64, 8, GPU_A8);
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 64; x++) ((unsigned char*)s_fogRamp.data)[x / 8 * 64 + s_morton[y][x & 7]] = (unsigned char)(x * 255 / 63);
    C3D_TexSetFilter(&s_fogRamp, GPU_LINEAR, GPU_LINEAR);
    C3D_TexSetWrap(&s_fogRamp, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    C3D_TexFlush(&s_fogRamp);
    C3D_TexBind(1, &s_fogRamp);
    LightLock_Init(&s_touchLock);
    s_touchReady = true;

    for (int m = 0; m < 3; m++) { s_stack[m].top = 0; identity(s_stack[m].m[0].m); }
    identity(s_texMatrix);
    printf("render: PICA up, arena %d, quads %d, linear left %u KB, VRAM left %u KB\n", s_arena != 0, s_quads != 0,
           (unsigned)linearSpaceFree() / 1024, (unsigned)vramSpaceFree() / 1024);
}
void Renderer::Terminate() {
    if (s_inFrame) C3D_FrameEnd(0);
    s_inFrame = false;
    C3D_Fini();
    gfxExit();
}

static void gpuStopped() {
    consoleInit(GFX_BOTTOM, 0);
    bool n3ds = false;
    APT_CheckNew3DS(&n3ds);
    printf("\n The graphics chip stopped.\n\n Please send a photo of this:\n\n"
           " frame %u, copies %d, %s 3DS\n system %08lX\n linear %lu KB, vram %lu KB\n\n"
           " Hold POWER to turn the console off.\n",
           (unsigned)s_frameId, s_copies, n3ds ? "New" : "old", (unsigned long)osGetFirmVersion(),
           (unsigned long)linearSpaceFree() / 1024, (unsigned long)vramSpaceFree() / 1024);
}
bool Renderer::StartFrame(unsigned int clearAbgr) {

    if (aptShouldClose()) return false;
    if (s_inFrame) { C3D_FrameEnd(0); s_inFrame = false; }
    gspSetEventCallback(GSPGPU_EVENT_VBlank0, onRefresh, 0, false);
    gspSetEventCallback(GSPGPU_EVENT_VBlank1, onRefresh, (void*)1, false);
    profBegin(PROF_VBLANK);
    const unsigned int step = g_fpsCap30 && g_worldBuilt ? 2 : 1;
    const u32 waitFrom = nowTicks();
    while (!ctrFrameUnseen() && s_refreshes - s_startedAt < step) gspWaitForAnyEvent();

    extern bool g_new3ds, worldGenBusy();
    const u32 waited = nowTicks() - waitFrom;
    if (!g_new3ds && waited < GEN_SHARE && worldGenBusy()) svcSleepThread((s64)(GEN_SHARE - waited) * 1000);
    profEnd(PROF_VBLANK);
    profBegin(PROF_GESYNC);
    for (int tries = 0; !C3D_FrameBegin(C3D_FRAME_NONBLOCK); ) {
        svcSleepThread(200000);
        if (++tries == 25000) gpuStopped();
    }
    profEnd(PROF_GESYNC);
    s_steps = s_refreshes - s_startedAt < 1 ? 1 : s_refreshes - s_startedAt > 4 ? 4 : (int)(s_refreshes - s_startedAt);
    s_startedAt = s_refreshes;
    s_copies = 0;
    if (s_hidden) { s_hidden = false; showOn(true); }
    s_inFrame = true;
    for (void* p : s_freeLater) chunkMeshFree(p);
    s_freeLater.clear();
    for (C3D_Tex& t : s_texLater) C3D_TexDelete(&t);
    s_texLater.clear();
    s_lastValid = false;
    s_arenaUsed = 0;
    s_blockLeft = 0;
    s_uiShift[0] = s_uiShift[1] = 0;
    s_uiFill = s_ui3d = false;
    s_drawnOn[0] = s_drawnOn[1] = false;
    s_on = -1;
    s_vtxMode = -1;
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
    ctrFrameStart();
    if (!ctrPlaying()) drawOn(CTR_BOTTOM);
    drawOn(CTR_TOP);
    return true;
}
void Renderer::EndFrame() {

    static unsigned int hid = 0;
    static int row = 0;
    if (s_frameId - hid > 60) row = 0;
    const bool noTex = s_noTex && row < 3;
    if (noTex) { hid = s_frameId; row++; }
    s_noTex = false;
    if (noTex || ctrFrameUnseen()) FinishFrame();
    if (s_inFrame) {
        send();
    }
    profFrameEnd();
    s_frameId++;
}

void Renderer::FinishFrame() {
    if (!s_inFrame) return;
    showOn(false);
    s_hidden = true;
    send();
}
void Renderer::ListSync() {}
void Renderer::DeferFree(void* p) { if (p) s_freeLater.push_back(p); }
int  Renderer::FrameSteps() { return s_steps; }
void Renderer::SetupPerspective(float fovDeg, float zNear, float zFar) {
    MatrixMode(MATRIX_MODE_PROJECTION);
    MatrixSetIdentity();
    MatrixPerspective(fovDeg, (float)SW / (float)SH, zNear, zFar);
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

static unsigned char* topPicture() {
    unsigned char* px = (unsigned char*)linearMemAlign(400 * SCRH * 4, 128);
    if (!px) return 0;
    C3D_SyncDisplayTransfer((u32*)s_target[CTR_TOP]->frameBuf.colorBuf, GX_BUFFER_DIM(SCRH, 400), (u32*)px, GX_BUFFER_DIM(SCRH, 400),
                            GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8));
    GSPGPU_InvalidateDataCache(px, 400 * SCRH * 4);
    return px;
}
bool ctrPhoto() {
    g_renderer.FinishFrame();
    unsigned char* px = topPicture();
    if (!px) return false;
    std::vector<unsigned char> rgb(400 * SCRH * 3);
    for (int y = 0; y < SCRH; y++) for (int x = 0; x < 400; x++) {
        const unsigned char* p = px + (x * SCRH + SCRH - 1 - y) * 4;
        unsigned char* o = &rgb[(y * 400 + x) * 3];
        o[0] = p[3]; o[1] = p[2]; o[2] = p[1];
    }
    linearFree(px);
    return photoToAlbum(rgb.data(), 400, SCRH);
}
bool Renderer::ScreenshotPng(const char* path, int shrink, int outW, int outH) {
    const int FW = 400, FH = SCRH;
    if (shrink < 1) shrink = 1;
    if (outW <= 0) outW = shrink == 1 ? FW : SW / shrink;
    if (outH <= 0) outH = shrink == 1 ? FH : SH / shrink;
    shrink = FH / outH < FW / outW ? FH / outH : FW / outW;
    if (shrink < 1) return false;
    const int x0 = (FW - outW * shrink) / 2, y0 = (FH - outH * shrink) / 2;
    FinishFrame();
    unsigned char* px = topPicture();
    if (!px) return false;
    FILE* f = fopen(path, "wb");
    if (!f) { linearFree(px); return false; }
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
    png_infop info = png ? png_create_info_struct(png) : 0;
    std::vector<unsigned char> row((size_t)outW * 3);
    if (!png || !info || setjmp(png_jmpbuf(png))) {
        if (png) png_destroy_write_struct(&png, info ? &info : 0);
        fclose(f);
        linearFree(px);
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
                    const unsigned char* p = px + ((x0 + x * shrink + sx) * SCRH + (SCRH - 1 - (y0 + y * shrink + sy))) * 4;
                    s[0] += p[3]; s[1] += p[2]; s[2] += p[1];
                }
            for (int c = 0; c < 3; c++) row[x * 3 + c] = (unsigned char)(s[c] / n);
        }
        png_write_row(png, row.data());
    }
    png_write_end(png, info);
    png_destroy_write_struct(&png, &info);
    fclose(f);
    linearFree(px);
    return true;
}

void Renderer::MatrixMode(eMatrixMode mode) { s_mode = mode; }
void Renderer::MatrixSetIdentity() { identity(cur()); matrixSet(); }
void Renderer::MatrixPush() {
    Stack& s = s_stack[s_mode];
    if (s.top < 31) { s.m[s.top + 1] = s.m[s.top]; s.top++; }
}
void Renderer::MatrixPop() { Stack& s = s_stack[s_mode]; if (s.top > 0) s.top--; matrixSet(); }
void Renderer::MatrixTranslate(float x, float y, float z) {
    float* const m = cur();
    for (int i = 0; i < 4; i++) m[12 + i] += m[i] * x + m[4 + i] * y + m[8 + i] * z;
    matrixSet();
}
void Renderer::MatrixScale(float x, float y, float z) {
    float* const m = cur();
    for (int i = 0; i < 4; i++) { m[i] *= x; m[4 + i] *= y; m[8 + i] *= z; }
    matrixSet();
}
void Renderer::MatrixTranslateV(const RenderVec3* v) { MatrixTranslate(v->x, v->y, v->z); }
void Renderer::MatrixScaleV(const RenderVec3* v) { MatrixScale(v->x, v->y, v->z); }
void Renderer::MatrixRotateX(float rad) { rotate(1, 2, rad); }
void Renderer::MatrixRotateY(float rad) { rotate(2, 0, rad); }
void Renderer::MatrixRotateZ(float rad) { rotate(0, 1, rad); }
void Renderer::MatrixGet(float* m16) { memcpy(m16, cur(), 16 * sizeof(float)); }
void Renderer::MatrixMult(const float* m16) { postMul(m16); }
void Renderer::MatrixLoad(const float* m16) { memcpy(cur(), m16, 16 * sizeof(float)); matrixSet(); }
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
void Renderer::StateSetFaceCull(bool on) { put(s_cull, on); }
void Renderer::StateSetTextureEnable(bool on) { put(s_texEnable, on); }
void Renderer::StateSetFrontFaceCCW(bool ccw) { put(s_frontCCW, ccw); }
void Renderer::StateSetBlendEnable(bool on) { put(s_blend, on); }
void Renderer::StateSetBlendFunc(eBlendFactor src, eBlendFactor dst, unsigned int fixSrc, unsigned int fixDst) {
    put(s_blendSrc, src); put(s_blendDst, dst); put(s_fixSrc, fixSrc); put(s_fixDst, fixDst);
}
void Renderer::StateSetAlphaTestEnable(bool on) { put(s_alphaTest, on); }
void Renderer::StateSetAlphaFunc(eCompare func, int ref, int) { put(s_alphaFunc, func); put(s_alphaRef, ref); }
void Renderer::StateSetDepthTestEnable(bool on) { put(s_depthTest, on); }
void Renderer::StateSetDepthWrite(bool on) { put(s_depthWrite, on); }
void Renderer::StateSetDepthFunc(eCompare func) { put(s_depthFunc, func); }
void Renderer::StateSetDepthBias(int offset) { put(s_depthBias, offset); }
void Renderer::StateSetTextureWrap(bool clamp) { put(s_clamp, clamp); }
void Renderer::StateSetTextureFunc(eTexFunc func, bool useTextureAlpha) { put(s_texFunc, func); put(s_texAlpha, useTextureAlpha); }

float g_terrainLodBias = -1.5f;
void Renderer::StateSetTextureLodSlope(float, float bias) { put(s_lodConst, false); put(s_lodValue, bias + g_terrainLodBias); }
void Renderer::StateSetFogEnable(bool on) { put(s_fog, on); }
void Renderer::StateSetFog(float n, float f, unsigned int abgr) { put(s_fogNear, n); put(s_fogFar, f); put(s_fogColour, abgr); }
void Renderer::StateSetLightingEnable(bool on) { s_lighting = on; }
void Renderer::StateSetLightEnable(int light, bool on) { put(s_light[light & 3], on); }
void Renderer::StateSetLightDirection(int light, const RenderVec3* d) { s_changed = true; s_lightDir[light & 3] = *d; }
void Renderer::StateSetLightColour(int light, unsigned int abgr) { put(s_lightColour[light & 3], abgr); }
void Renderer::StateSetLightAmbientColour(unsigned int abgr) { put(s_ambient, abgr); }
void Renderer::StateSetLightMaterialFromVertex() {}
void Renderer::StateSetTextureOffset(float u, float v) { put(s_texOffset[0], u); put(s_texOffset[1], v); }
void Renderer::StateSetTextureMatrix(const float* m16) { memcpy(s_texMatrix, m16, sizeof s_texMatrix); }
void Renderer::StateSetTextureEnvColour(unsigned int abgr) { put(s_envColour, abgr); }
void Renderer::StateSetScissor(int x, int y, int w, int h) { put(s_scissor[0], x); put(s_scissor[1], y); put(s_scissor[2], w); put(s_scissor[3], h); }
void Renderer::StateSetClearDepth(unsigned int depth) { s_clearDepth = depth; }
void Renderer::Clear(int flags) {
    if (!s_inFrame || !(flags & (CLEAR_COLOUR | CLEAR_DEPTH)) || s_on < 0) return;
    flushBatch();
    Vtx* const v = (Vtx*)arenaAlloc(4 * sizeof(Vtx));
    if (!v) return;
    s_lastValid = false;
    float id[16];
    identity(id);
    loadClip(id);
    static const signed char xy[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    for (int i = 0; i < 4; i++) {
        memset(&v[i], 0, sizeof v[i]);
        v[i].x = xy[i][0]; v[i].y = xy[i][1]; v[i].z = 1 - 2.0f * s_clearDepth / 65535.0f; v[i].c = s_clearColour;
    }
    C3D_DepthMap(true, -1.0f, 0.0f);
    unif(u_ambient, 1, 1, 1, 0);
    unif(u_dirx, 0, 0, 0, 0); unif(u_diry, 0, 0, 0, 0); unif(u_dirz, 0, 0, 0, 0);
    C3D_BoolUnifSet(GPU_VERTEX_SHADER, u_packed, false);
    applyTexEnv(false, false);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(true, GPU_ALWAYS, flags & CLEAR_COLOUR ? (flags & CLEAR_DEPTH ? GPU_WRITE_ALL : GPU_WRITE_COLOR) : GPU_WRITE_DEPTH);
    C3D_CullFace(GPU_CULL_NONE);
    applyScissor();
    setVtxMode(0);
    vertsAt(v, sizeof(Vtx));
    C3D_DrawElements(GPU_TRIANGLES, 6, C3D_UNSIGNED_SHORT, s_quads);
}
bool Renderer::StateGetBlendEnable() { return s_blend; }

void Renderer::DrawVertices(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }
void Renderer::DrawVerticesNoKick(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }
void Renderer::DrawVerticesScreen(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }

void Renderer::TextureSetFormat(int fmt, int mipLevels, bool swizzled) {
    put(s_tex.fmt, fmt);
    put(s_tex.levels, mipLevels < 0 ? 0 : mipLevels > TEXTURE_MAX_MIPS ? TEXTURE_MAX_MIPS : mipLevels);
    put(s_tex.swizzled, swizzled);
    for (int l = s_tex.levels + 1; l <= TEXTURE_MAX_MIPS; l++) put(s_tex.px[l], (const void*)0);
}
void Renderer::TextureSetLevel(int level, int w, int h, int stride, const void* pixels) {
    if (level < 0 || level > TEXTURE_MAX_MIPS) return;
    put(s_tex.w[level], w); put(s_tex.h[level], h); put(s_tex.stride[level], stride); put(s_tex.px[level], pixels);
}
void Renderer::TextureFlush() {}
void Renderer::TextureSetPalette(const unsigned int* abgr, int entries) { put(s_tex.pal, abgr); put(s_tex.palEntries, entries); }
void Renderer::StateSetTextureFilter(eTexFilter min, eTexFilter mag) { put(s_minFilter, min); put(s_magFilter, mag); }
void Renderer::StateSetTextureLodAuto(float bias) { put(s_lodConst, false); put(s_lodValue, bias); }
void Renderer::StateSetTextureLodConst(float lod) { put(s_lodConst, true); put(s_lodValue, lod); }
void Renderer::StateSetTextureScale(float u, float v) { put(s_texScale[0], u); put(s_texScale[1], v); }
void Renderer::StateSetTextureProjection(eTexProjection src) { put(s_texProj, src); }
void* Renderer::TextureMemAlloc(unsigned int) { return 0; }
void Renderer::TextureMemFree(void*) {}
void Renderer::TextureForget(const void* p) {
    s_lastValid = false;
    for (size_t i = 0; i < s_texCache.size();) {
        bool uses = false;
        for (int l = 0; l <= s_texCache[i].src.levels; l++) uses |= s_texCache[i].src.px[l] == p;
        if (uses) dropTex(i); else i++;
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
void Renderer::UiSpare(int* x, int* y) { *x = *y = 0; }
void Renderer::UiShift(int dx, int dy) { put(s_uiShift[0], dx); put(s_uiShift[1], dy); }
void Renderer::UiFill(bool on) { put(s_uiFill, on); }
