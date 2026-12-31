
#include "util/prof.h"
#include "render/render_manager.h"
#include "render/gx/chunk_facing.h"
#include "gpu/texture.h"
#include "platform/sys.h"
#include <hal/video.h>
#include <pbkit/pbkit.h>
#include <pbkit/nv_regs.h>
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include <png.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>
#include <vector>

int g_fpsCap30 = 0;
unsigned int g_vcSameRefresh, g_vcDrops, g_postLate, g_listBadFinish, g_listBadFinishSite;
unsigned int g_guStompPhase, g_guStompWhat, g_guStompCount, g_guRepairCount;
unsigned int g_frameAllocFails, g_frameAllocListFails, g_frameAllocNull, g_drawLiveHits, g_drawLiveDrv;
void chunkMeshFree(void* p);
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

#if defined(XBOX_LOG_FRAMES)
unsigned long long s_logStart, s_logCpu, s_logGpu;
unsigned int s_logDraws, s_logVerts, s_logTexels, s_logSets, s_logFaces;
#define LOG_ADD(what, n) (what += (n))
#else
#define LOG_ADD(what, n) ((void)0)
#endif

void* gpuAlloc(unsigned int bytes) {
    return MmAllocateContiguousMemoryEx(bytes, 0, 0x03FFAFFF, 0, PAGE_READWRITE | PAGE_WRITECOMBINE);
}
bool gpuReads(const void* p) { return ((unsigned int)p & 0xF0000000u) == 0x80000000u; }
unsigned int gpuAddr(const void* p) { return (unsigned int)p & 0x03FFFFFFu; }

const int ARENA_BYTES = 1024 * 1024, RING_BYTES = 2 * 1024 * 1024;
alignas(64) unsigned char s_arena[ARENA_BYTES];
int s_arenaUsed = 0, s_ringUsed = 0;
unsigned char* s_ring = 0;
unsigned int s_frameId = 1;
std::vector<void*> s_freeLater, s_texFreeLater;

void* arenaAlloc(int bytes) {
    const int n = (bytes + 63) & ~63;
    if (bytes <= 0 || s_arenaUsed + n > ARENA_BYTES) return 0;
    void* p = s_arena + s_arenaUsed;
    s_arenaUsed += n;
    return p;
}
bool inArena(const void* p) { return p >= (const void*)s_arena && p < (const void*)(s_arena + ARENA_BYTES); }
unsigned char* ringAlloc(int bytes, int align = 32) {
    const int at = (s_ringUsed + align - 1) & ~(align - 1);
    if (!s_ring || at + bytes > RING_BYTES) return 0;
    s_ringUsed = at + bytes;
    return s_ring + at;
}

const unsigned int PUSH_BYTES = 1024 * 1024;
uint32_t *s_head = 0, *s_p = 0, *s_kicked = 0;

void kick() {
    if (s_p == s_kicked) return;
    pb_end(s_p);
    s_kicked = s_p;
    s_ringUsed = (s_ringUsed + 4095) & ~4095;
}
void waitIdle() {
    kick();
    while (pb_busy()) Sleep(1);
}
void rewind() { pb_reset(); s_head = s_p = s_kicked = pb_begin(); }

void room() {
    if (s_p - s_kicked > 512) kick();
    if ((unsigned int)((char*)s_p - (char*)s_head) > PUSH_BYTES - 64 * 1024) { waitIdle(); rewind(); }
}
inline void words(unsigned int method, int n) { *s_p++ = (unsigned int)n << 18 | method; }
inline void set(unsigned int method, unsigned int v) { words(method, 1); *s_p++ = v; }
inline void setF(unsigned int method, float v) { words(method, 1); memcpy(s_p++, &v, 4); }
void constant(int index, const float* v, int vec4s) {
    set(NV097_SET_TRANSFORM_CONSTANT_LOAD, 96 + index);
    words(NV097_SET_TRANSFORM_CONSTANT, vec4s * 4);
    memcpy(s_p, v, vec4s * 16);
    s_p += vec4s * 4;
}

const unsigned int kPrograms[] = {
#include "chunk.vsh.inl"
#include "stream.vsh.inl"
#include "lit.vsh.inl"
#include "gen.vsh.inl"
#include "litgen.vsh.inl"
};
const unsigned int kChunk[] = {
#include "chunk.vsh.inl"
}, kStream[] = {
#include "stream.vsh.inl"
}, kLit[] = {
#include "lit.vsh.inl"
}, kGen[] = {
#include "gen.vsh.inl"
};
enum { VP_CHUNK, VP_STREAM, VP_LIT, VP_GEN, VP_LITGEN };
const int kStart[] = { 0, sizeof kChunk / 16, (sizeof kChunk + sizeof kStream) / 16, (sizeof kChunk + sizeof kStream + sizeof kLit) / 16,
                       (sizeof kChunk + sizeof kStream + sizeof kLit + sizeof kGen) / 16 };
static_assert(sizeof kPrograms <= 136 * 16, "the chip holds 136 instructions");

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

unsigned int compare(int c) {
    static const unsigned short k[8] = { 0x200, 0x207, 0x202, 0x205, 0x201, 0x203, 0x204, 0x206 };
    return k[c & 7];
}
unsigned int depthCompare(int c) {
    static const unsigned short k[8] = { 0x200, 0x207, 0x202, 0x205, 0x204, 0x206, 0x201, 0x203 };
    return k[c & 7];
}
unsigned int argb(unsigned int abgr) { return (abgr & 0xFF00FF00u) | (abgr & 0xFF) << 16 | ((abgr >> 16) & 0xFF); }

struct Pending {
    int fmt, levels;
    bool swizzled;
    int w[TEXTURE_MAX_MIPS + 1], h[TEXTURE_MAX_MIPS + 1], stride[TEXTURE_MAX_MIPS + 1];
    const void* px[TEXTURE_MAX_MIPS + 1];
    const unsigned int* pal;
    int palEntries;
} s_tex;

struct NvTex {
    Pending src;
    unsigned int palHash, usedFrame;
    unsigned char* data;
    int y0[TEXTURE_MAX_MIPS + 1], y1[TEXTURE_MAX_MIPS + 1];
    bool dirty;
};

std::vector<NvTex> s_texCache;
const unsigned int TEX_IDLE_FRAMES = 1800;

int bitsPerTexel(int fmt) {
    switch (fmt) {
        case TEX_FMT_8888: case TEX_FMT_T32: return 32;
        case TEX_FMT_T8: return 8;
        case TEX_FMT_T4: return 4;
        default: return 16;
    }
}
bool pow2(int n) { return (n & (n - 1)) == 0; }
int log2i(int n) { int l = 0; while (n > 1) { n >>= 1; l++; } return l; }
bool linear(const Pending& t) { return !pow2(t.w[0]) || !pow2(t.h[0]); }
int texelBytes(int fmt) { return fmt == TEX_FMT_5650 || fmt == TEX_FMT_5551 || fmt == TEX_FMT_4444 ? 2 : 4; }
int pitchOf(const Pending& t) { return (t.w[0] * texelBytes(t.fmt) + 63) & ~63; }
int levelBytes(const Pending& t, int l) { return linear(t) ? pitchOf(t) * t.h[l] : t.w[l] * t.h[l] * texelBytes(t.fmt); }
int textureBytes(const Pending& t) {
    int n = 0;
    for (int l = 0; l <= t.levels; l++) n += levelBytes(t, l);
    return n;
}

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

void swizzleMasks(int w, int h, unsigned int& mx, unsigned int& my) {
    mx = my = 0;
    unsigned int out = 1;
    for (int bit = 1; bit < w || bit < h; bit <<= 1) {
        if (bit < w) { mx |= out; out <<= 1; }
        if (bit < h) { my |= out; out <<= 1; }
    }
}
unsigned int spread(unsigned int v, unsigned int mask) {
    unsigned int r = 0;
    for (; mask; mask &= mask - 1, v >>= 1) if (v & 1) r |= mask & -mask;
    return r;
}

void convertLevel(const Pending& t, int l, unsigned char* dst, int y0, int y1, int x0 = 0, int x1 = 1 << 30) {
    static unsigned char buf[4096];
    const int w = t.w[l];
    if (x1 > w) x1 = w;
    if (y1 > t.h[l]) y1 = t.h[l];
    if (w > 1024 || t.stride[l] * bitsPerTexel(t.fmt) / 8 > (int)sizeof buf) return;
    const bool lin = linear(t);
    unsigned int mx = 0, my = 0;
    if (!lin) swizzleMasks(w, t.h[l], mx, my);
    const unsigned int sx0 = spread(x0, mx);
    LOG_ADD(s_logTexels, (y1 - y0) * (x1 - x0));
    for (int y = y0; y < y1; y++) {
        const unsigned char* s = fetchRow(t, l, y, buf);
        unsigned int at = sx0;
        const unsigned int sy = lin ? 0 : spread(y, my);
        if (texelBytes(t.fmt) == 2) {
            unsigned short* const d = (unsigned short*)(dst + (lin ? y * pitchOf(t) : 0)) + sy;
            const unsigned short* p = (const unsigned short*)s;
            for (int x = x0; x < x1; x++, at = (at - mx) & mx) {
                const unsigned int c = p[x];
                d[lin ? (unsigned int)x : at] = (unsigned short)(t.fmt == TEX_FMT_5650 ? (c & 31) << 11 | (c & 0x07E0) | c >> 11 :
                    t.fmt == TEX_FMT_5551 ? (c & 0x83E0) | (c & 31) << 10 | ((c >> 10) & 31) : (c & 0xF0F0) | (c & 15) << 8 | ((c >> 8) & 15));
            }
            continue;
        }
        unsigned int* const d = (unsigned int*)(dst + (lin ? y * pitchOf(t) : 0)) + sy;
        for (int x = x0; x < x1; x++, at = (at - mx) & mx) {
            unsigned int c;
            if (t.fmt == TEX_FMT_T8 || t.fmt == TEX_FMT_T4) {
                const int i = t.fmt == TEX_FMT_T8 ? s[x] : (s[x / 2] >> ((x & 1) * 4)) & 15;
                c = t.pal && i < t.palEntries ? t.pal[i] : 0;
            } else c = ((const unsigned int*)s)[x];
            d[lin ? (unsigned int)x : at] = c;
        }
    }
}

void convertDirty(NvTex& e) {
    unsigned char* d = e.data;
    for (int l = 0; l <= e.src.levels; l++) {
        if (e.y0[l] < e.y1[l]) convertLevel(e.src, l, d, e.y0[l], e.y1[l]);
        e.y0[l] = e.y1[l] = 0;
        d += levelBytes(e.src, l);
    }
    e.dirty = false;
}
void dropTexture(size_t i) {
    s_texFreeLater.push_back(s_texCache[i].data);
    s_texCache[i] = s_texCache.back();
    s_texCache.pop_back();
}
void dropIdle(unsigned int idle) {
    for (size_t i = 0; i < s_texCache.size();)
        if (s_frameId - s_texCache[i].usedFrame > idle) dropTexture(i); else i++;
}

bool bindTexture() {
    if (!s_tex.px[0]) return false;
    for (int l = 1; l <= s_tex.levels; l++) if (!s_tex.px[l]) s_tex.levels = l - 1;
    if (linear(s_tex)) s_tex.levels = 0;
    unsigned char* data = 0;
    if (inArena(s_tex.px[0])) {
        data = ringAlloc(textureBytes(s_tex), 128);
        if (!data) return false;
        unsigned char* d = data;
        for (int l = 0; l <= s_tex.levels; l++) { convertLevel(s_tex, l, d, 0, s_tex.h[l]); d += levelBytes(s_tex, l); }
    } else {
        const unsigned int ph = palHash(s_tex);
        NvTex* t = 0;
        for (NvTex& e : s_texCache)
            if (e.src.px[0] == s_tex.px[0] && e.src.fmt == s_tex.fmt && e.src.w[0] == s_tex.w[0] && e.src.h[0] == s_tex.h[0] &&
                e.src.levels == s_tex.levels && e.src.swizzled == s_tex.swizzled && e.palHash == ph) { t = &e; break; }
        if (!t) {
            NvTex n;
            memset(&n, 0, sizeof n);
            n.src = s_tex;
            n.palHash = ph;
            n.data = (unsigned char*)gpuAlloc(textureBytes(s_tex));
            if (!n.data) { dropIdle(2); return false; }
            for (int l = 0; l <= s_tex.levels; l++) n.y1[l] = s_tex.h[l];
            n.dirty = true;
            s_texCache.push_back(n);
            t = &s_texCache.back();
        }
        t->src.pal = s_tex.pal;
        t->usedFrame = s_frameId;
        if (t->dirty) convertDirty(*t);
        data = t->data;
    }
    const bool lin = linear(s_tex), mips = s_tex.levels > 0;
    const int sixteen = s_tex.fmt == TEX_FMT_5650 ? 0 : s_tex.fmt == TEX_FMT_5551 ? 1 : s_tex.fmt == TEX_FMT_4444 ? 2 : 3;
    static const unsigned char kSwz[4] = { NV097_SET_TEXTURE_FORMAT_COLOR_SZ_R5G6B5, NV097_SET_TEXTURE_FORMAT_COLOR_SZ_A1R5G5B5,
        NV097_SET_TEXTURE_FORMAT_COLOR_SZ_A4R4G4B4, NV097_SET_TEXTURE_FORMAT_COLOR_SZ_A8B8G8R8 };
    static const unsigned char kLin[4] = { NV097_SET_TEXTURE_FORMAT_COLOR_LU_IMAGE_R5G6B5, NV097_SET_TEXTURE_FORMAT_COLOR_LU_IMAGE_A1R5G5B5,
        NV097_SET_TEXTURE_FORMAT_COLOR_LU_IMAGE_A4R4G4B4, NV097_SET_TEXTURE_FORMAT_COLOR_LU_IMAGE_A8B8G8R8 };
    set(NV097_SET_TEXTURE_OFFSET, gpuAddr(data));
    set(NV097_SET_TEXTURE_FORMAT, 0x2A | (lin ? kLin : kSwz)[sixteen] << 8 | (s_tex.levels + 1) << 16 |
        (lin ? 0 : log2i(s_tex.w[0]) << 20 | log2i(s_tex.h[0]) << 24));
    if (lin) {
        set(NV097_SET_TEXTURE_CONTROL1, pitchOf(s_tex) << 16);
        set(NV097_SET_TEXTURE_IMAGE_RECT, s_tex.w[0] << 16 | s_tex.h[0]);
    }
    set(NV097_SET_TEXTURE_ADDRESS, s_clamp || lin ? 0x030303 : 0x030101);
    float lod = s_lodValue < 0 ? 0 : s_lodValue;
    if (lod > s_tex.levels) lod = (float)s_tex.levels;
    const unsigned int lo = mips && s_lodConst ? (unsigned int)(lod * 256) : 0, hi = mips ? (s_lodConst ? lo : s_tex.levels * 256) : 0;
    set(NV097_SET_TEXTURE_CONTROL0, NV097_SET_TEXTURE_CONTROL0_ENABLE | lo << 18 | hi << 6);
    static const unsigned char kMin[8] = { 1, 2, 1, 2, 3, 4, 5, 6 };
    const float b = s_lodConst || !mips ? 0 : s_lodValue < -15 ? -15 : s_lodValue > 15 ? 15 : s_lodValue;
    set(NV097_SET_TEXTURE_FILTER, 0x2000 | ((unsigned int)(int)(b * 256) & 0x1FFF) |
        (mips ? kMin[s_minFilter & 7] : (s_minFilter & 1) + 1) << 16 | ((s_magFilter & 1) + 1) << 24);
    return true;
}

SysSema s_touchLock = -1;
std::vector<std::pair<const void*, size_t>> s_touched;
volatile bool s_touchPending = false;

void applyTouched() {
    sysSemaWait(s_touchLock);
    for (const auto& r : s_touched) {
        const unsigned char* a = (const unsigned char*)r.first;
        const unsigned char* e = a + r.second;
        for (NvTex& t : s_texCache)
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
    sysSemaSignal(s_touchLock);
}

struct Layout { int ts, cs, ns, ps, to, co, no, po, stride; bool through; };
Layout layoutOf(int vt) {
    static const int kSize[4] = { 0, 1, 2, 4 };
    Layout L;
    L.ts = kSize[vt & 3]; L.ns = kSize[(vt >> 5) & 3]; L.ps = kSize[(vt >> 7) & 3];
    L.cs = ((vt >> 2) & 7) == 7 ? 4 : 0;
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

enum { AT_POS = 0, AT_UV = 1, AT_NORMAL = 2, AT_COLOUR = 3, AT_COUNT = 4 };
enum { T_FLOAT = 2, T_UBYTE = 4, T_SHORT = 5 };
unsigned int s_format[AT_COUNT];
void attribute(int i, unsigned int type, int size, int stride) {
    const unsigned int f = size ? (unsigned int)stride << 8 | size << 4 | type : T_FLOAT;
    if (f == s_format[i]) return;
    s_format[i] = f;
    set(NV097_SET_VERTEX_DATA_ARRAY_FORMAT + i * 4, f);
}
void attributeAt(int i, unsigned int addr) { set(NV097_SET_VERTEX_DATA_ARRAY_OFFSET + i * 4, addr); }

enum { P_LINES = 2, P_LINESTRIP = 4, P_TRIS = 5, P_STRIP = 6, P_FAN = 7, P_QUADS = 8 };
void arrays(int start, int count) {
    while (count > 0) {
        const int runs = (count + 255) / 256, n = runs > 64 ? 64 : runs;
        words(0x40000000 | NV097_DRAW_ARRAYS, n);
        for (int i = 0; i < n; i++) {
            const int k = count < 256 ? count : 256;
            *s_p++ = (unsigned int)(k - 1) << 24 | start;
            start += k; count -= k;
        }
    }
}

float s_model[16];
const ChunkFacing* s_facing = 0;

void drawChunk(const unsigned char* data, int count) {
    const ChunkFacing* f = s_facing;
    s_facing = 0;
    int faces = count / 6;
    attribute(AT_POS, T_SHORT, 4, 16); attribute(AT_UV, T_SHORT, 2, 16);
    attribute(AT_NORMAL, 0, 0, 0); attribute(AT_COLOUR, T_UBYTE, 4, 16);

    int start[8], run[8], runs = 0;
    unsigned int sum = 0;
    if (f) for (int d = 0; d < 7; d++) sum += f->n[d];
    if (!f || !s_cull || (int)sum != faces) { start[0] = 0; run[0] = faces; runs = 1; }
    else {
        bool open = false;
        for (int d = 0, at = 0; d < 7; at += f->n[d], d++) {
            bool seen = true;
            if (d < 6) {
                const float* c = s_model + (d >> 1) * 4;
                const float* t = s_model + 12;
                const float eye = -(c[0] * t[0] + c[1] * t[1] + c[2] * t[2]) / (c[0] * c[0] + c[1] * c[1] + c[2] * c[2]) * 32768.0f;
                const bool above = ((d & 1) != 0) == s_frontCCW;
                seen = above ? eye > f->at[d] - 1 : eye < f->at[d] + 1;
            }
            if (!f->n[d]) continue;
            if (!seen) { open = false; continue; }
            if (!open) { start[runs] = at; run[runs++] = 0; open = true; }
            run[runs - 1] += f->n[d];
        }
    }
    const int MOST = 65536 / 4;
    int base = -1;
    for (int r = 0; r < runs; r++) {
        LOG_ADD(s_logFaces, run[r]);
        for (int at = start[r], left = run[r]; left > 0;) {
            if (base < 0 || at + (left < MOST ? left : MOST) > base + MOST) {
                base = at;
                const unsigned int a = gpuAddr(data) + (unsigned int)base * 64;
                attributeAt(AT_POS, a); attributeAt(AT_UV, a + 8); attributeAt(AT_COLOUR, a + 12);
            }
            const int n = left < base + MOST - at ? left : base + MOST - at;
            set(NV097_SET_BEGIN_END, P_QUADS);
            arrays((at - base) * 4, n * 4);
            set(NV097_SET_BEGIN_END, 0);
            at += n; left -= n;
        }
    }
}

struct QuadVtx { float u, v; unsigned int c; float x, y, z; };

void drawStream(Renderer::ePrimitiveType prim, int count, const unsigned char* data, Layout L, bool lit, bool fullRect) {
    int mode = P_TRIS;
    switch (prim) {
        case Renderer::PRIMITIVE_TYPE_LINE_LIST: mode = P_LINES; break;
        case Renderer::PRIMITIVE_TYPE_LINE_STRIP: mode = P_LINESTRIP; break;
        case Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP: mode = P_STRIP; break;
        case Renderer::PRIMITIVE_TYPE_TRIANGLE_FAN: mode = P_FAN; break;
        default: break;
    }
    if (prim == Renderer::PRIMITIVE_TYPE_SPRITES) {
        const int quads = count / 2;
        QuadVtx* q = (QuadVtx*)ringAlloc(quads * 4 * (int)sizeof(QuadVtx));
        if (!q) { g_frameAllocFails++; return; }
        for (int i = 0; i < quads; i++, q += 4) {
            const unsigned char *pa = data + (size_t)i * 2 * L.stride, *pb = pa + L.stride;
            float a[3], b[3], ta[2] = { 0, 0 }, tb[2] = { 0, 0 };
            unsigned int c = s_colour;
            memcpy(a, pa + L.po, 12); memcpy(b, pb + L.po, 12);
            if (L.ts == 4) { memcpy(ta, pa + L.to, 8); memcpy(tb, pb + L.to, 8); }
            if (L.co >= 0) memcpy(&c, pb + L.co, 4);
            if (fullRect) { a[0] = -UI_OX / s_uiK; a[1] = -UI_OY / s_uiK; b[0] = a[0] + FBW / s_uiK; b[1] = a[1] + FBH / s_uiK; }
            q[0] = { ta[0], ta[1], c, a[0], a[1], b[2] };
            q[1] = { tb[0], ta[1], c, b[0], a[1], b[2] };
            q[2] = { tb[0], tb[1], c, b[0], b[1], b[2] };
            q[3] = { ta[0], tb[1], c, a[0], b[1], b[2] };
        }
        data = (const unsigned char*)(q - quads * 4);
        count = quads * 4;
        L.ts = 4; L.to = 0; L.cs = 4; L.co = 8; L.no = -1; L.po = 12; L.stride = sizeof(QuadVtx);
        mode = P_QUADS;
    } else if (!gpuReads(data)) {
        unsigned char* r = ringAlloc(count * L.stride);
        if (!r) { g_frameAllocFails++; return; }
        memcpy(r, data, (size_t)count * L.stride);
        data = r;
    }
    attribute(AT_POS, T_FLOAT, 3, L.stride);
    attribute(AT_UV, L.ts == 2 ? T_SHORT : T_FLOAT, L.ts ? 2 : 0, L.stride);
    attribute(AT_NORMAL, T_UBYTE, lit ? 4 : 0, L.stride);
    attribute(AT_COLOUR, T_UBYTE, L.co >= 0 ? 4 : 0, L.stride);
    if (L.co < 0) set(NV097_SET_VERTEX_DATA4UB + AT_COLOUR * 4, s_colour);

    for (int i = 0; i < count;) {
        const int n = count - i < 60000 ? count - i : 60000;
        const unsigned int a = gpuAddr(data) + (unsigned int)i * L.stride;
        attributeAt(AT_POS, a + L.po);
        if (L.ts) attributeAt(AT_UV, a + L.to);
        if (lit) attributeAt(AT_NORMAL, a + L.no);
        if (L.co >= 0) attributeAt(AT_COLOUR, a + L.co);
        set(NV097_SET_BEGIN_END, mode);
        arrays(0, n);
        set(NV097_SET_BEGIN_END, 0);
        i += n;
    }
}

const float Z_NEAR = 50000.0f, Z_FAR = 10000.0f;
const float Z_MAX = 16777215.0f;
float s_screen[16];
bool s_persp = false;

bool lightOn(int i) { return s_light[i] && (s_lightColour[i] & 0xFFFFFF); }

void loadModel(bool lit, bool chunk) {
    const float* const model = top(Renderer::MATRIX_MODE_MODEL);
    float m[16], r[16];
    mul(m, s_screen, model);

    if (chunk) mul(s_model, top(Renderer::MATRIX_MODE_VIEW), model);
    const float k = chunk ? 1.0f / 32768.0f : 1.0f;
    for (int row = 0; row < 4; row++) {
        for (int c = 0; c < 3; c++) r[row * 4 + c] = m[c * 4 + row] * k;
        r[row * 4 + 3] = m[12 + row];
    }
    constant(0, r, 4);
    if (!lit || chunk) return;

    float d[16];
    memset(d, 0, sizeof d);
    for (int i = 0; i < 4; i++) {
        if (!lightOn(i)) continue;
        const RenderVec3& l = s_lightDir[i];
        const float len = sqrtf(l.x * l.x + l.y * l.y + l.z * l.z);
        for (int c = 0; c < 3 && len > 0; c++) {
            const float* v = model + c * 4;
            const float n = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
            if (n > 0) d[i * 4 + c] = (v[0] * l.x + v[1] * l.y + v[2] * l.z) / (n * len);
        }
    }
    constant(10, d, 4);
}

void uiPlace(float& sx, float& sy, float& ox, float& oy) {
    sx = sy = s_uiK; ox = UI_OX; oy = UI_OY;
    if (!s_uiFill) return;
    sx = sy = (float)FBW / SW > (float)FBH / SH ? (float)FBW / SW : (float)FBH / SH;
    ox = (FBW - SW * sx) * 0.5f; oy = (FBH - SH * sy) * 0.5f;
}
void clipDepth(float lo, float hi) {
    words(NV097_SET_CLIP_MIN, 2);
    const float v[2] = { lo < 0 ? 0 : lo * Z_MAX, hi > 1 ? Z_MAX : hi * Z_MAX };
    memcpy(s_p, v, 8); s_p += 2;
}

void applyMatrices(bool through, bool lit, bool chunk, bool fogOn) {
    if (through) {
        float sx, sy, ox, oy;
        uiPlace(sx, sy, ox, oy);

        const float r[16] = { sx, 0, 0, VIEW_X + ox,  0, sy, 0, VIEW_Y + oy,  0, 0, -Z_MAX * 0.998f / 65535.0f, Z_MAX * 0.999f,  0, 0, 0, 1 };
        constant(0, r, 4);
        clipDepth(0, 1);
        set(NV097_SET_FOG_ENABLE, 0);
        return;
    }
    const float* p = top(Renderer::MATRIX_MODE_PROJECTION);
    s_persp = p[3] != 0 || p[7] != 0 || p[11] != 0;
    const float zn = 1 - (Z_NEAR + s_depthBias) / 65535.0f, zf = 1 - (Z_FAR + s_depthBias) / 65535.0f;

    float hw = FBW * 0.5f, hh = FBH * 0.5f, cx = hw, cy = hh;
    const float kx = s_persp ? s_aspectK : 1.0f;
    if (!s_persp) { hw = SW * s_uiK * 0.5f; hh = SH * s_uiK * 0.5f; cx = UI_OX + hw; cy = UI_OY + hh; }
    float v[16];
    memset(v, 0, sizeof v);
    v[0] = hw * kx; v[5] = -hh; v[10] = (zf - zn) * 0.5f * Z_MAX;
    v[12] = VIEW_X + cx; v[13] = VIEW_Y + cy; v[14] = (zf + zn) * 0.5f * Z_MAX; v[15] = 1;
    mul(s_screen, v, p);
    mul(s_screen, s_screen, top(Renderer::MATRIX_MODE_VIEW));
    clipDepth(zn - 0.0005f, zf + 0.0005f);
    loadModel(lit, chunk);
    const bool fog = fogOn && s_persp;
    set(NV097_SET_FOG_ENABLE, fog);
    if (fog) {
        const float d = s_fogFar - s_fogNear, y = -1.0f / (d > 0.001f ? d : 0.001f);
        const float par[3] = { 1 - s_fogFar * y, y, 0 };
        set(NV097_SET_FOG_COLOR, s_fogColour);
        words(NV097_SET_FOG_PARAMS, 3); memcpy(s_p, par, 12); s_p += 3;
    }
}

void colourTo(float* o, unsigned int abgr, float k) {
    for (int i = 0; i < 3; i++) o[i] = ((abgr >> (8 * i)) & 255) * k / 255.0f;
    o[3] = 1;
}
void applyLights(bool lit, bool chunk) {
    if (!lit) return;
    float c[16];
    memset(c, 0, sizeof c);
    colourTo(c, s_ambient, 1);
    if (!chunk) {
        constant(7, c, 1);
        for (int i = 0; i < 4; i++) if (lightOn(i)) colourTo(c + i * 4, s_lightColour[i], 1); else memset(c + i * 4, 0, 16);
        constant(14, c, 4);
        return;
    }

    for (int i = 0; i < 4; i++) {
        if (!lightOn(i)) continue;
        float l[4];
        colourTo(l, s_lightColour[i], i < 2 ? 1 / 127.0f : 255 / 127.0f);
        for (int a = 0; a < 3; a++) c[(i < 2 ? 4 : 8) + a] += l[a];
    }
    constant(7, c, 3);
}

void applyCombiners(bool tex, bool fixScale, bool fog) {
    enum { ZERO = 0, C0 = 1, C1 = 2, FOG = 3, VTX = 4, TEX = 8, SUM = 0xC, INV = 0x20, ALPHA = 0x10, ONE = ZERO | INV };
    const auto in = [](int a, int b, int c, int d) { return (unsigned int)(a << 24 | b << 16 | c << 8 | d); };
    unsigned int c = in(VTX, ONE, 0, 0), a = in(VTX | ALPHA, ONE | ALPHA, 0, 0);
    if (tex) {
        switch (s_texFunc) {
            case Renderer::TEXFUNC_DECAL:   c = in(VTX, TEX | ALPHA | INV, TEX, TEX | ALPHA); break;
            case Renderer::TEXFUNC_BLEND:   c = in(VTX, TEX | INV, C0, TEX); break;
            case Renderer::TEXFUNC_REPLACE: c = in(TEX, ONE, 0, 0); break;
            case Renderer::TEXFUNC_ADD:     c = in(TEX, ONE, VTX, ONE); break;
            default:                        c = in(TEX, VTX, 0, 0); break;
        }
        if (s_texAlpha && s_texFunc == Renderer::TEXFUNC_REPLACE) a = in(TEX | ALPHA, ONE | ALPHA, 0, 0);
        else if (s_texAlpha && s_texFunc != Renderer::TEXFUNC_DECAL) a = in(TEX | ALPHA, VTX | ALPHA, 0, 0);
    }
    set(NV097_SET_SHADER_STAGE_PROGRAM, tex ? 1 : 0);
    if (!tex) set(NV097_SET_TEXTURE_CONTROL0, 0);
    set(NV097_SET_COMBINER_COLOR_ICW, c);
    set(NV097_SET_COMBINER_ALPHA_ICW, a);
    set(NV097_SET_COMBINER_FACTOR0, argb(s_envColour));
    if (fixScale) {
        set(NV097_SET_COMBINER_COLOR_ICW + 4, in(SUM, C1, 0, 0));
        set(NV097_SET_COMBINER_ALPHA_ICW + 4, in(SUM | ALPHA, ONE | ALPHA, 0, 0));
        set(NV097_SET_COMBINER_FACTOR1, argb(s_fixSrc));
    }
    set(NV097_SET_COMBINER_CONTROL, fixScale ? 2 : 1);

    set(NV097_SET_COMBINER_SPECULAR_FOG_CW0, fog ? in(FOG | ALPHA, SUM, FOG, 0) : in(0, 0, SUM, 0));
    set(NV097_SET_COMBINER_SPECULAR_FOG_CW1, in(0, 0, SUM | ALPHA, 0));
}

bool generated(bool through) { return !through && s_texProj != Renderer::TEXPROJ_NONE; }
void applyTexCoords(const Layout& L, bool chunk) {
    float w = 1, h = 1;
    const bool lin = linear(s_tex);
    if (generated(L.through)) {
        const bool pos = s_texProj == Renderer::TEXPROJ_POSITION;
        if (lin) { w = (float)s_tex.w[0]; h = (float)s_tex.h[0]; }
        const float k[2] = { w, h };
        float r[16];
        for (int row = 0; row < 3; row++)
            for (int c = 0; c < 4; c++) r[row * 4 + c] = s_texMatrix[c * 4 + row] * (row < 2 ? k[row] : 1);
        r[12] = pos; r[13] = !pos; r[14] = r[15] = 0;
        constant(18, r, 4);
        return;
    }
    if (L.through) { if (!lin) { w = 1.0f / s_tex.w[0]; h = 1.0f / s_tex.h[0]; } }
    else if (lin) { w = (float)s_tex.w[0]; h = (float)s_tex.h[0]; }
    const float s = chunk || L.ts == 2 ? 1 / 32767.0f : 1;
    const bool t = L.through;
    const float uv[4] = { w * s * (t ? 1 : s_texScale[0]), h * s * (t ? 1 : s_texScale[1]), t ? 0 : w * s_texOffset[0], t ? 0 : h * s_texOffset[1] };
    constant(4, uv, 1);
}

unsigned int blendFactor(int f, unsigned int fix, bool src) {
    switch (f) {
        case Renderer::BLEND_OTHER_COLOUR: return src ? 0x306 : 0x300;
        case Renderer::BLEND_ONE_MINUS_OTHER_COLOUR: return src ? 0x307 : 0x301;
        case Renderer::BLEND_SRC_ALPHA: return 0x302;
        case Renderer::BLEND_ONE_MINUS_SRC_ALPHA: return 0x303;
        case Renderer::BLEND_DST_ALPHA: return 0x304;
        case Renderer::BLEND_ONE_MINUS_DST_ALPHA: return 0x305;
        default: break;
    }
    fix &= 0xFFFFFF;
    return fix == 0 ? 0 : fix == 0xFFFFFF || src ? 1 : 0x8001;
}

struct DrawState {
    float proj[16], view[16], fog[2], texScale[2], texOffset[2], aspect, lod, uiK;
    unsigned int lightColour[4], ambient, fogColour, fixSrc, fixDst, env;
    int alphaFunc, alphaRef, depthFunc, depthBias, blendSrc, blendDst, texFunc, texProj, minF, magF, shift[2], uvSize;
    unsigned char on[20];
    Pending tex;
};
DrawState s_last;
bool s_lastValid = false;

void drawState(DrawState& k, const Layout& L, bool lit, bool chunk, bool sprites) {
    memset(&k, 0, sizeof k);
    memcpy(k.proj, top(Renderer::MATRIX_MODE_PROJECTION), sizeof k.proj);
    memcpy(k.view, top(Renderer::MATRIX_MODE_VIEW), sizeof k.view);
    k.fog[0] = s_fogNear; k.fog[1] = s_fogFar;
    memcpy(k.texScale, s_texScale, sizeof k.texScale); memcpy(k.texOffset, s_texOffset, sizeof k.texOffset);
    k.aspect = s_aspectK; k.lod = s_lodValue; k.uiK = s_uiK;
    memcpy(k.lightColour, s_lightColour, sizeof k.lightColour);
    k.ambient = s_ambient; k.fogColour = s_fogColour; k.fixSrc = s_fixSrc; k.fixDst = s_fixDst; k.env = s_envColour;
    k.alphaFunc = s_alphaFunc; k.alphaRef = s_alphaRef; k.depthFunc = s_depthFunc; k.depthBias = s_depthBias;
    k.blendSrc = s_blendSrc; k.blendDst = s_blendDst; k.texFunc = s_texFunc; k.texProj = s_texProj;
    k.minF = s_minFilter; k.magF = s_magFilter; k.shift[0] = s_uiShift[0]; k.shift[1] = s_uiShift[1]; k.uvSize = L.ts;
    const bool on[] = { s_blend, s_texEnable, lit, s_fog, s_cull, s_frontCCW, s_alphaTest, s_depthTest, s_depthWrite,
                        s_texAlpha, s_clamp, s_lodConst, s_light[0], s_light[1], s_light[2], s_light[3],
                        L.through, chunk, sprites, s_uiFill };
    static_assert(sizeof on <= sizeof k.on, "room for every switch");
    memcpy(k.on, on, sizeof on);
    memcpy(&k.tex, &s_tex, sizeof k.tex);
}

void draw(Renderer::ePrimitiveType prim, int count, const void* data, int vType) {
    if (count <= 0 || !data) return;
    LOG_ADD(s_logDraws, 1); LOG_ADD(s_logVerts, count);
    room();
    if (s_touchPending) { applyTouched(); s_lastValid = false; }
    const bool chunk = vType == Renderer::VERTEX_TYPE_CHUNK;
    const Layout L = layoutOf(vType);
    const bool through = L.through, sprites = prim == Renderer::PRIMITIVE_TYPE_SPRITES;
    const bool lit = chunk || (s_lighting && !through && L.no >= 0);
    static DrawState now;
    drawState(now, L, lit, chunk, sprites);

    const bool same = s_lastValid && s_texProj == Renderer::TEXPROJ_NONE && memcmp(&now, &s_last, sizeof now) == 0;
    bool tex = s_texEnable;
    if (same) {
        if (!through) loadModel(lit, chunk);
    } else {
        memcpy(&s_last, &now, sizeof now);
        LOG_ADD(s_logSets, 1);
        tex = s_texEnable && bindTexture();

        s_lastValid = !s_texEnable || (tex && s_tex.fmt != TEX_FMT_T8 && s_tex.fmt != TEX_FMT_T4 && !inArena(s_tex.px[0]));
        const unsigned int fix = s_fixSrc & 0xFFFFFF;
        const bool fixScale = s_blend && s_blendSrc == Renderer::BLEND_FIX && fix != 0 && fix != 0xFFFFFF;
        const bool gen = tex && !chunk && generated(through);

        applyMatrices(through, lit, chunk, s_fog);
        applyLights(lit, chunk);
        if (tex) applyTexCoords(L, chunk);
        applyCombiners(tex, fixScale, s_fog && !through && s_persp);
        set(NV097_SET_TRANSFORM_PROGRAM_START, kStart[chunk ? VP_CHUNK : lit ? (gen ? VP_LITGEN : VP_LIT) : gen ? VP_GEN : VP_STREAM]);
        set(NV097_SET_BLEND_ENABLE, s_blend);
        if (s_blend) {
            set(NV097_SET_BLEND_FUNC_SFACTOR, blendFactor(s_blendSrc, s_fixSrc, true));
            set(NV097_SET_BLEND_FUNC_DFACTOR, blendFactor(s_blendDst, s_fixDst, false));
            set(NV097_SET_BLEND_COLOR, argb(s_fixDst));
        }
        set(NV097_SET_ALPHA_TEST_ENABLE, s_alphaTest);
        set(NV097_SET_ALPHA_FUNC, compare(s_alphaFunc));
        set(NV097_SET_ALPHA_REF, s_alphaRef & 255);
        set(NV097_SET_DEPTH_TEST_ENABLE, s_depthTest);
        set(NV097_SET_DEPTH_FUNC, depthCompare(s_depthFunc));
        set(NV097_SET_DEPTH_MASK, s_depthTest && s_depthWrite);
        set(NV097_SET_CULL_FACE_ENABLE, s_cull && !sprites);
        set(NV097_SET_FRONT_FACE, s_frontCCW ? NV097_SET_FRONT_FACE_V_CCW : NV097_SET_FRONT_FACE_V_CW);
    }

    if (chunk) { drawChunk((const unsigned char*)data, count); return; }

    bool fullRect = false;
    if (sprites && through && !tex && !s_uiFill && count == 2) {
        float a[2], b[2];
        memcpy(a, (const char*)data + L.po, 8);
        memcpy(b, (const char*)data + L.stride + L.po, 8);
        fullRect = a[0] <= 0 && a[1] <= 0 && b[0] >= SW && b[1] >= SH;
    }
    drawStream(prim, count, (const unsigned char*)data, L, lit, fullRect);
}

int s_clip[4] = { 0, 0, FRAME_W, FRAME_H };
void applyClip() {
    for (int i = 0; i < 8; i++) {
        set(NV097_SET_WINDOW_CLIP_HORIZONTAL + i * 4, (s_clip[2] - 1) << 16 | s_clip[0]);
        set(NV097_SET_WINDOW_CLIP_VERTICAL + i * 4, (s_clip[3] - 1) << 16 | s_clip[1]);
    }
}

void baseline() {
    set(NV097_SET_CONTROL0, 0x00100001);
    set(NV097_SET_STENCIL_TEST_ENABLE, 0);
    set(NV097_SET_DITHER_ENABLE, 0);
    set(NV097_SET_WINDOW_CLIP_TYPE, 0);
    set(NV097_BREAK_VERTEX_BUFFER_CACHE, 0);
}
void setupOnce() {
    set(NV097_SET_TRANSFORM_EXECUTION_MODE, NV097_SET_TRANSFORM_EXECUTION_MODE_MODE_PROGRAM | NV097_SET_TRANSFORM_EXECUTION_MODE_RANGE_MODE_PRIV << 2);
    set(NV097_SET_TRANSFORM_PROGRAM_CXT_WRITE_EN, 0);
    set(NV097_SET_TRANSFORM_PROGRAM_LOAD, 0);
    for (unsigned int i = 0; i < sizeof kPrograms / 16; i++) {
        words(NV097_SET_TRANSFORM_PROGRAM, 4);
        memcpy(s_p, kPrograms + i * 4, 16);
        s_p += 4;
    }

    const float k[8] = { 0, 0, 0, 0, 255 / 127.0f, -256 / 127.0f, 0.5f, 1 };
    constant(5, k, 2);
    for (int i = 0; i < 16; i++) set(NV097_SET_VERTEX_DATA_ARRAY_FORMAT + i * 4, T_FLOAT);
    for (unsigned int& f : s_format) f = T_FLOAT;
    set(NV097_SET_SHADER_OTHER_STAGE_INPUT, 0);
    for (int i = 1; i < 4; i++) set(NV097_SET_TEXTURE_CONTROL0 + i * 64, 0);
    for (int i = 0; i < 2; i++) {
        set(NV097_SET_COMBINER_COLOR_OCW + i * 4, 0xC00);
        set(NV097_SET_COMBINER_ALPHA_OCW + i * 4, 0xC00);
    }
    set(NV097_SET_FOG_MODE, NV097_SET_FOG_MODE_V_LINEAR);
    set(NV097_SET_FOG_GEN_MODE, 6);
    set(NV097_SET_LIGHTING_ENABLE, 0);
    set(NV097_SET_SPECULAR_ENABLE, 0);
    set(NV097_SET_SKIN_MODE, 0);
    set(NV097_SET_SHADE_MODEL, NV097_SET_SHADE_MODEL_SMOOTH);
    set(NV097_SET_LINE_WIDTH, 12);
    set(NV097_SET_CULL_FACE, NV097_SET_CULL_FACE_V_BACK);
    set(NV097_SET_BLEND_EQUATION, NV097_SET_BLEND_EQUATION_V_FUNC_ADD);
    set(NV097_SET_COLOR_MASK, 0x01010101);
    set(NV097_SET_ZMIN_MAX_CONTROL, NV097_SET_ZMIN_MAX_CONTROL_CULL_NEAR_FAR);
}
}

extern "C" size_t dlmalloc_footprint(void);
extern "C" size_t dlmalloc_set_footprint_limit(size_t bytes);
void* renderNvPoolAlloc(unsigned int bytes) {
    void* const p = gpuAlloc(bytes);

    dlmalloc_set_footprint_limit(dlmalloc_footprint() + sysFreeMem() - (1u << 20));
    return p;
}

void renderNvPixelsWritten(const void* p, size_t bytes) {
    if (!p || !bytes || gpuReads(p) || s_touchLock == -1) return;
    sysSemaWait(s_touchLock);
    s_touched.push_back({ p, bytes });
    s_touchPending = true;
    sysSemaSignal(s_touchLock);
}

void renderGxFacing(const ChunkFacing* f) { s_facing = f; }

void renderGxTexelsWritten(const void* px, int x, int y, int w, int h) {
    if (!px) return;
    for (NvTex& t : s_texCache) {
        unsigned char* d = t.data;
        for (int l = 0; l <= t.src.levels; l++) {
            if (t.src.px[l] == px && !(t.dirty && t.y0[l] < t.y1[l])) {
                if (t.src.swizzled) { t.y0[l] = 0; t.y1[l] = t.src.h[l]; t.dirty = true; s_lastValid = false; }
                else convertLevel(t.src, l, d, y, y + h, x, x + w);
            }
            d += levelBytes(t.src, l);
        }
    }
}

static int s_flicker = 5;
static bool s_videoUp = false;
void renderGxSetDeflicker(bool on) { s_flicker = on ? 5 : 1; if (s_videoUp) XVideoSetFlickerFilter(s_flicker); }

static int s_margin = 0;
void renderGxSetMargins(bool on) { s_margin = on ? 24 : 0; }
int renderGxMargins() { return s_margin; }

void renderGxSetWidescreen(bool wide) {
    s_tvK = (480.0f / 272.0f) / (wide ? 16.0f / 9.0f : 4.0f / 3.0f);
    if (FBW == FRAME_W && FBH == FRAME_H) s_aspectK = s_tvK;
}
bool renderGxTvIsWide() { return (XVideoGetEncoderSettings() & VIDEO_WIDESCREEN) != 0; }

static float s_gammaExp = 1;
static bool s_rampUp = false;
static void gammaRamp() {
    static float s_rampExp = 1;
    const float e = s_gammaExp;
    if (!s_rampUp || e == s_rampExp) return;
    s_rampExp = e;
    PB_GAMMA_RAMP r;
    for (int i = 0; i < 256; i++) r.red[i] = r.green[i] = r.blue[i] = (uint8_t)(powf(i / 255.0f, e) * 255 + 0.5f);
    pb_set_gamma_ramp(&r);
}
void renderGxSetGamma(float slider) { s_gammaExp = 1.0f / (slider * 1.5f + 0.5f); gammaRamp(); }

void Renderer::Initialise() {

    if (!XVideoSetMode(FRAME_W, FRAME_H, 32, REFRESH_DEFAULT) && !XVideoSetMode(FRAME_W, FRAME_H, 32, 60) && !XVideoSetMode(FRAME_W, FRAME_H, 32, 50))
        printf("render: no 640x480 mode for this cable (%lx)\n", (unsigned long)XVideoGetEncoderSettings());
    s_videoUp = true;
    XVideoSetFlickerFilter(s_flicker);
    pb_size(PUSH_BYTES);
    const int err = pb_init();
    if (err) { printf("render: pbkit says %d\n", err); return; }
    s_rampUp = true;
    gammaRamp();
    pb_show_front_screen();
    s_ring = (unsigned char*)gpuAlloc(RING_BYTES);
    s_touchLock = sysSemaCreate("tex", 1, 1);
    for (int m = 0; m < 3; m++) { s_stack[m].top = 0; identity(s_stack[m].m[0].m); }
    identity(s_texMatrix);
    s_head = s_p = s_kicked = pb_begin();
    setupOnce();
    kick();
    pb_target_back_buffer();
    s_head = s_p = s_kicked = pb_begin();
    printf("render: NV2A up, %dx%d, ring %s\n", FRAME_W, FRAME_H, s_ring ? "ok" : "MISSING");
}
void Renderer::Terminate() { waitIdle(); }
bool Renderer::StartFrame(unsigned int clearAbgr) {
    rewind();
    s_lastValid = false;
    s_arenaUsed = s_ringUsed = 0;
    set(NV097_BREAK_VERTEX_BUFFER_CACHE, 0);
    s_uiShift[0] = s_uiShift[1] = 0;
    s_uiFill = false;
    if (s_frameId % 256 == 0) dropIdle(TEX_IDLE_FRAMES);
    baseline();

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

static bool backBufferShown() {
    return ((*(volatile unsigned int*)(VIDEO_BASE + 0x00600800) ^ (unsigned int)pb_back_buffer()) & 0x03FFFFFF) == 0;
}
void Renderer::EndFrame() {
#if defined(XBOX_LOG_FRAMES)
    const unsigned long long tDone0 = sysTimeUs64();
    static unsigned int torn = 0;
    if (backBufferShown()) torn++;
#endif
    waitIdle();
#if defined(XBOX_LOG_FRAMES)
    const unsigned long long tDone1 = sysTimeUs64();
#endif
    for (void* p : s_freeLater) chunkMeshFree(p);
    s_freeLater.clear();
    for (void* p : s_texFreeLater) MmFreeContiguousMemory(p);
    s_texFreeLater.clear();
    profBegin(PROF_VBLANK);
    static unsigned int lastVbl = 0;
    while (g_fpsCap30 && pb_get_vbl_counter() - lastVbl < 2) pb_wait_for_vbl();
    while (pb_finished()) pb_wait_for_vbl();

    while (backBufferShown()) pb_wait_for_vbl();
    lastVbl = pb_get_vbl_counter();
    s_p = s_kicked = pb_begin();
    profEnd(PROF_VBLANK);
    profFrameEnd();
#if defined(XBOX_LOG_FRAMES)

    s_logCpu += tDone0 - s_logStart; s_logGpu += tDone1 - tDone0;
    static unsigned int worst = 0, slow = 0;
    { const unsigned int us = (unsigned int)(tDone1 - s_logStart); if (us > worst) worst = us; if (us > 16700) slow++; }
    if (s_frameId % 60 == 0) {
        printf("render: shown unfinished %u, worst %u us, over 16.7 ms %u, frame %u, vbl %u, cpu %u us, gpu wait %u us, draws %u, verts %u, texels %u K, textures %u, full states %u, chunk faces %u, "
               "arena %u K, ring %u K, push %u K, free %u K\n", torn, worst, slow, s_frameId, (unsigned)pb_get_vbl_counter(), (unsigned)(s_logCpu / 60), (unsigned)(s_logGpu / 60),
               s_logDraws / 60, s_logVerts / 60, s_logTexels / 1024, (unsigned)s_texCache.size(), s_logSets / 60, s_logFaces / 60,
               s_arenaUsed / 1024, s_ringUsed / 1024, (unsigned)((char*)s_p - (char*)s_head) / 1024, sysFreeMem() / 1024);
        worst = slow = 0; s_logCpu = s_logGpu = 0; s_logDraws = s_logVerts = s_logTexels = s_logSets = s_logFaces = 0;
    }
    s_logStart = sysTimeUs64();
#endif
    s_frameId++;
}
void Renderer::FinishFrame() { waitIdle(); }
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

bool Renderer::ScreenshotPng(const char* path, int shrink, int outW, int outH) {
    if (shrink < 1) shrink = 1;
    if (outW <= 0) outW = shrink == 1 ? FRAME_W : SW / shrink;
    if (outH <= 0) outH = shrink == 1 ? FRAME_H : SH / shrink;
    shrink = FRAME_H / outH < FRAME_W / outW ? FRAME_H / outH : FRAME_W / outW;
    if (shrink < 1) return false;
    const int x0 = (FRAME_W - outW * shrink) / 2, y0 = (FRAME_H - outH * shrink) / 2;
    waitIdle();
    const unsigned int* fb = (const unsigned int*)pb_back_buffer();
    const int pitch = (int)pb_back_buffer_pitch() / 4;
    FILE* f = fopen(path, "wb");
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
                    const unsigned int c = fb[(y0 + y * shrink + sy) * pitch + x0 + x * shrink + sx];
                    s[0] += (c >> 16) & 255; s[1] += (c >> 8) & 255; s[2] += c & 255;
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
    int c[4] = { 0, 0, FBW, FBH };
    if (x > 0 || y > 0 || x + w < SW || y + h < SH) {
        c[0] = (int)(UI_OX + x * s_uiK); c[1] = (int)(UI_OY + y * s_uiK);
        c[2] = (int)(c[0] + w * s_uiK); c[3] = (int)(c[1] + h * s_uiK);
        if (c[0] < 0) c[0] = 0;
        if (c[1] < 0) c[1] = 0;
        if (c[2] > FBW) c[2] = FBW;
        if (c[3] > FBH) c[3] = FBH;
        if (c[2] <= c[0] || c[3] <= c[1]) { c[0] = c[1] = 0; c[2] = c[3] = 1; }
    }
    for (int i = 0; i < 4; i++) s_clip[i] = c[i] + (i & 1 ? VIEW_Y : VIEW_X);
    room();
    applyClip();
}
void Renderer::StateSetClearDepth(unsigned int depth) { s_clearDepth = depth; }
void Renderer::StateSetClearColour(unsigned int abgr) { s_clearColour = abgr; }
void Renderer::Clear(int flags) {
    unsigned int what = 0;
    if (flags & CLEAR_COLOUR) what |= NV097_CLEAR_SURFACE_COLOR;
    if (flags & CLEAR_DEPTH) what |= NV097_CLEAR_SURFACE_Z | NV097_CLEAR_SURFACE_STENCIL;
    if (!what) return;
    room();
    set(NV097_SET_CLEAR_RECT_HORIZONTAL, (s_clip[2] - 1) << 16 | s_clip[0]);
    set(NV097_SET_CLEAR_RECT_VERTICAL, (s_clip[3] - 1) << 16 | s_clip[1]);
    set(NV097_SET_ZSTENCIL_CLEAR_VALUE, (unsigned int)((1 - (s_clearDepth > 65535 ? 65535 : s_clearDepth) / 65535.0f) * Z_MAX) << 8);
    set(NV097_SET_COLOR_CLEAR_VALUE, argb(s_clearColour));
    set(NV097_CLEAR_SURFACE, what);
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
        if (uses) dropTexture(i); else i++;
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
