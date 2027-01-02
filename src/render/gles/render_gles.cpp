
#include "render/render_manager.h"
#include "gpu/texture.h"
#include "platform/android/android.h"
#include <GLES/gl.h>
#include <dlfcn.h>
#include <string>
#include <GLES/glext.h>
#include <png.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
#include <map>
#include <mutex>
#include <atomic>
#include <iterator>
#include <cstdint>

int g_fpsCap30 = 0;
unsigned int g_vcSameRefresh, g_vcDrops, g_postLate, g_listBadFinish, g_listBadFinishSite;
unsigned int g_guStompPhase, g_guStompWhat, g_guStompCount, g_guRepairCount;
unsigned int g_frameAllocFails, g_frameAllocListFails, g_frameAllocNull, g_drawLiveHits, g_drawLiveDrv;
unsigned int g_deferStalls, g_callCanaryBroken, g_listPeakBytes, g_listOverruns;
int g_vcLast, g_vcMin, g_vcMax, g_listBadFinishRet;

namespace {
const int SW = Renderer::SCREEN_WIDTH, SH = Renderer::SCREEN_HEIGHT;

const int ARENA_BYTES = 2 * 1024 * 1024;
alignas(64) unsigned char s_arena[ARENA_BYTES];
int s_arenaUsed = 0;
unsigned int s_frameId = 1;

void* arenaAlloc(int bytes) {
    const int n = (bytes + 63) & ~63;
    if (bytes <= 0 || s_arenaUsed + n > ARENA_BYTES) return 0;
    void* p = s_arena + s_arenaUsed;
    s_arenaUsed += n;
    return p;
}
bool inArena(const void* p) { return p >= (const void*)s_arena && p < (const void*)(s_arena + ARENA_BYTES); }

float channel(unsigned int abgr, int shift) { return (float)((abgr >> shift) & 0xFF) / 255.0f; }
void colour4(unsigned int abgr, float* out) {
    for (int i = 0; i < 4; i++) out[i] = channel(abgr, 8 * i);
}

int s_winW = 960, s_winH = 544;
float s_k = 2;
int s_ox = 0, s_oy = 0;
float s_uiShift[2] = { 0, 0 };
int s_pan = 0;
bool s_uiFill = false, s_lodBias = false, s_depthMask = true;
int s_texFuncNow = 0; bool s_texAlphaNow = true, s_projUv = false;
#include "render/gles/fixed_es2.h"

int s_panelSize = 0;
float s_focusUsed[3] = { 0, 0, 0 };
float s_focusW = 0, s_focusY = 0, s_focusH = 0, s_plainK = 2;
void layout() {
    androidScreen(&s_winW, &s_winH);
    const float fit = s_winW * SH < s_winH * SW ? (float)s_winW / SW : (float)s_winH / SH;

    s_k = fit >= 1.0f ? floorf(fminf((float)s_winW / (SW - 8), (float)s_winH / (SH - 8))) : fit;
    s_plainK = s_k;
    s_ox = (int)((s_winW - SW * s_k) / 2);
    s_oy = (int)((s_winH - SH * s_k) / 2);

    s_focusUsed[0] = s_focusW; s_focusUsed[1] = s_focusY; s_focusUsed[2] = s_focusH;
    if (s_focusH > 0 && s_k >= 1) {
        float k = floorf(fminf((float)s_winW / s_focusW, (float)s_winH / s_focusH));

        if (s_panelSize) {
            const float GAP = 5;
            k = fminf(s_winW / (s_focusW + 2 * GAP), s_winH / (s_focusH + 2 * GAP));
            k = s_plainK + (k - s_plainK) * (s_panelSize - 1) / 9.0f;
        }
        if (s_panelSize || k > s_k) {
            s_k = k;
            s_ox = (int)((s_winW - SW * k) / 2);
            s_oy = (int)(s_winH / 2 - s_focusY * k);
        }
    }
    s_focusH = 0;
}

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

unsigned int s_colour = 0xFFFFFFFFu, s_clearColour = 0;
bool s_cull = false;
float s_gammaExp = 1.0f;
bool s_blend = false, s_texEnable = true, s_lighting = false, s_fog = false;
bool s_light[4];
float s_lightDir[4][4];
int s_depthBias = 0;
float s_texScale[2] = { 1, 1 }, s_texOffset[2] = { 0, 0 };
float s_texMatrix[16];
int s_texProj = Renderer::TEXPROJ_NONE;
int s_minFilter = GL_NEAREST, s_magFilter = GL_NEAREST;
bool s_clamp = false;
int s_lodMode = 0;
float s_lodValue = 0;

void depthRange(bool through) {
    if (through) { glDepthRangef(0.0, 1.0); return; }
    glDepthRangef((50000.0 + s_depthBias) / 65535.0, (10000.0 + s_depthBias) / 65535.0);
}

GLenum glCompare(int c) {
    static const GLenum k[] = { GL_NEVER, GL_ALWAYS, GL_EQUAL, GL_NOTEQUAL, GL_LESS, GL_LEQUAL, GL_GREATER, GL_GEQUAL };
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

struct GlTex {
    const void* px[TEXTURE_MAX_MIPS + 1];
    size_t bytes[TEXTURE_MAX_MIPS + 1];
    int fmt, levels, w, h;
    unsigned int palHash;
    GLuint id;
    bool dirty, made;
    size_t lo[TEXTURE_MAX_MIPS + 1], hi[TEXTURE_MAX_MIPS + 1];
};

std::vector<GlTex> s_texCache;
GLuint s_scratchTex = 0;

int bitsPerTexel(int fmt) {
    switch (fmt) {
        case TEX_FMT_8888: case TEX_FMT_T32: return 32;
        case TEX_FMT_T8: return 8;
        case TEX_FMT_T4: return 4;
        default: return 16;
    }
}
unsigned int palHash() {
    if (s_tex.fmt != TEX_FMT_T8 && s_tex.fmt != TEX_FMT_T4) return 0;
    if (!s_tex.pal) return 0;
    unsigned int h = 2166136261u;
    for (int i = 0; i < s_tex.palEntries; i++) h = (h ^ s_tex.pal[i]) * 16777619u;
    return h;
}

void unswizzle(unsigned char* dst, const unsigned char* src, int rowBytes, int height) {
    const int wBlocks = rowBytes / 16;
    for (int by = 0; by < height / 8; by++)
        for (int bx = 0; bx < wBlocks; bx++)
            for (int j = 0; j < 8; j++) {
                memcpy(dst + (by * 8 + j) * rowBytes + bx * 16, src, 16);
                src += 16;
            }
}

unsigned int expand16(unsigned short p, int ct);

void levelPixels(int l, std::vector<unsigned int>& rgba, int row0 = 0, int rows = 0) {
    const int w = s_tex.w[l], h = rows ? rows : s_tex.h[l], rowBytes = s_tex.stride[l] * bitsPerTexel(s_tex.fmt) / 8;
    std::vector<unsigned char> lin;
    const unsigned char* src = (const unsigned char*)s_tex.px[l] + (size_t)row0 * rowBytes;
    if (s_tex.swizzled && rowBytes % 16 == 0 && h % 8 == 0) {
        lin.resize((size_t)rowBytes * h);
        unswizzle(lin.data(), src, rowBytes, h);
        src = lin.data();
    }
    const int ct = s_tex.fmt == TEX_FMT_5650 ? 4 : s_tex.fmt == TEX_FMT_5551 ? 5 : 6;
    rgba.resize((size_t)w * h);
    for (int y = 0; y < h; y++) {
        const unsigned char* row = src + (size_t)y * rowBytes;
        unsigned int* out = &rgba[(size_t)y * w];
        switch (bitsPerTexel(s_tex.fmt)) {
            case 32: memcpy(out, row, (size_t)w * 4); break;
            case 16: for (int x = 0; x < w; x++) { unsigned short p; memcpy(&p, row + x * 2, 2); out[x] = expand16(p, ct); } break;
            default:
                for (int x = 0; x < w; x++) {
                    const int i = s_tex.fmt == TEX_FMT_T8 ? row[x] : (row[x / 2] >> ((x & 1) * 4)) & 15;
                    out[x] = s_tex.pal && i < s_tex.palEntries ? s_tex.pal[i] : 0;
                }
        }
    }
}

void halve(std::vector<unsigned int>& px, int& w, int& h) {
    const int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;
    for (int y = 0; y < nh; y++)
        for (int x = 0; x < nw; x++) {
            const int x0 = w > 1 ? x * 2 : 0, y0 = h > 1 ? y * 2 : 0, x1 = w > 1 ? x0 + 1 : 0, y1 = h > 1 ? y0 + 1 : 0;
            const unsigned int p[4] = { px[(size_t)y0 * w + x0], px[(size_t)y0 * w + x1], px[(size_t)y1 * w + x0], px[(size_t)y1 * w + x1] };
            unsigned int o = 0;
            for (int s = 0; s < 32; s += 8) {
                unsigned int sum = 2;
                for (unsigned int q : p) sum += (q >> s) & 255;
                o |= (sum / 4) << s;
            }
            px[(size_t)y * nw + x] = o;
        }
    w = nw; h = nh;
}

void uploadAll() {
    std::vector<unsigned int> px;
    int w = 0, h = 0;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    for (int l = 0; l <= s_tex.levels; l++) {
        if (!s_tex.px[l]) continue;
        levelPixels(l, px);
        w = s_tex.w[l]; h = s_tex.h[l];
        glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    }
    if (s_tex.levels)
        for (int l = s_tex.levels + 1; w > 1 || h > 1; l++) {
            halve(px, w, h);
            glTexImage2D(GL_TEXTURE_2D, l, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        }
}

void uploadChanged(GlTex& t) {
    std::vector<unsigned int> px;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    for (int l = 0; l <= s_tex.levels; l++) {
        if (!s_tex.px[l] || t.lo[l] >= t.hi[l]) continue;
        const size_t band = (size_t)s_tex.stride[l] * bitsPerTexel(s_tex.fmt) / 8 * 8;
        const int y0 = (int)(t.lo[l] / band) * 8;
        int y1 = (int)((t.hi[l] + band - 1) / band) * 8;
        if (y1 > s_tex.h[l]) y1 = s_tex.h[l];
        levelPixels(l, px, y0, y1 - y0);
        glTexSubImage2D(GL_TEXTURE_2D, l, 0, y0, s_tex.w[l], y1 - y0, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        if (l && l == s_tex.levels) {
            int w = s_tex.w[l], h = s_tex.h[l];
            levelPixels(l, px);
            for (int k = l + 1; w > 1 || h > 1; k++) {
                halve(px, w, h);
                glTexSubImage2D(GL_TEXTURE_2D, k, 0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            }
        }
    }
}

void bindTexture() {
    if (inArena(s_tex.px[0])) {
        if (!s_scratchTex) glGenTextures(1, &s_scratchTex);
        glBindTexture(GL_TEXTURE_2D, s_scratchTex);
        uploadAll();
        return;
    }
    const unsigned int ph = palHash();
    GlTex* t = 0;
    for (GlTex& e : s_texCache)
        if (e.px[0] == s_tex.px[0] && e.fmt == s_tex.fmt && e.w == s_tex.w[0] && e.h == s_tex.h[0] &&
            e.levels == s_tex.levels && e.palHash == ph) { t = &e; break; }
    if (!t) {
        s_texCache.push_back(GlTex());
        t = &s_texCache.back();
        memset(t, 0, sizeof *t);
        glGenTextures(1, &t->id);
        t->fmt = s_tex.fmt; t->levels = s_tex.levels; t->w = s_tex.w[0]; t->h = s_tex.h[0]; t->palHash = ph;
        for (int l = 0; l <= s_tex.levels; l++) {
            t->px[l] = s_tex.px[l];
            t->bytes[l] = (size_t)s_tex.stride[l] * s_tex.h[l] * bitsPerTexel(s_tex.fmt) / 8;
        }
        t->dirty = true;
    }
    glBindTexture(GL_TEXTURE_2D, t->id);
    if (t->dirty) {
        if (t->made) uploadChanged(*t); else uploadAll();
        t->dirty = false; t->made = true;
        for (int l = 0; l <= s_tex.levels; l++) { t->lo[l] = t->bytes[l]; t->hi[l] = 0; }
    }
}

void applySampler() {
    int min = s_minFilter;
    const bool smooth = min == GL_LINEAR || min == GL_LINEAR_MIPMAP_NEAREST || min == GL_LINEAR_MIPMAP_LINEAR;

    if (!s_tex.levels || (s_lodMode == 1 && s_lodValue < 0.5f)) min = smooth ? GL_LINEAR : GL_NEAREST;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, min);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, s_magFilter);
    const GLint wrap = s_clamp ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    if (s_lodBias) glTexEnvf(0x8500 , 0x8501 ,
                             s_lodMode == 1 ? 0.0f : s_lodValue);
}

struct Vtx { float u, v; unsigned int c; float nx, ny, nz; float x, y, z; };
std::vector<Vtx> s_verts;

unsigned int expand16(unsigned short p, int ct) {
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

int decode(const void* data, int count, int vt) {
    const int tt = vt & 3, ct = (vt >> 2) & 7, nt = (vt >> 5) & 3, pt = (vt >> 7) & 3;
    const bool through = (vt >> 23) & 1;
    static const int kSize[4] = { 0, 1, 2, 4 };
    const int ts = kSize[tt], ns = kSize[nt], ps = kSize[pt], cs = ct == 7 ? 4 : ct >= 4 ? 2 : 0;
    int off = 0, maxs = 1;
    auto place = [&](int size, int n) { if (!size) return -1; off = (off + size - 1) & ~(size - 1); int at = off; off += size * n; if (size > maxs) maxs = size; return at; };
    const int to = place(ts, 2), co = place(cs, 1), no = place(ns, 3), po = place(ps, 3);
    const int stride = (off + maxs - 1) & ~(maxs - 1);
    s_verts.resize(count);
    const unsigned char* base = (const unsigned char*)data;
    for (int i = 0; i < count; i++) {
        const unsigned char* p = base + (size_t)i * stride;
        Vtx& o = s_verts[i];

        o.u = to >= 0 ? comp(p + to, ts, !through, true) : 0;
        o.v = to >= 0 ? comp(p + to + ts, ts, !through, true) : 0;
        if (co < 0) o.c = s_colour;
        else if (cs == 4) memcpy(&o.c, p + co, 4);
        else { unsigned short s; memcpy(&s, p + co, 2); o.c = expand16(s, ct); }
        o.nx = no >= 0 ? comp(p + no, ns, true, false) : 0;
        o.ny = no >= 0 ? comp(p + no + ns, ns, true, false) : 0;
        o.nz = no >= 0 ? comp(p + no + 2 * ns, ns, true, false) : 1;
        o.x = comp(p + po, ps, !through, false);
        o.y = comp(p + po + ps, ps, !through, false);
        o.z = comp(p + po + 2 * ps, ps, !through, through);
    }
    return count;
}

void spritesToTriangles() {
    std::vector<Vtx> out;
    out.reserve(s_verts.size() * 3);
    for (size_t i = 0; i + 1 < s_verts.size(); i += 2) {
        const Vtx& a = s_verts[i];
        const Vtx& b = s_verts[i + 1];
        Vtx q[4] = { b, b, b, b };
        q[0].x = a.x; q[0].y = a.y; q[0].u = a.u; q[0].v = a.v;
        q[1].y = a.y; q[1].v = a.v;
        q[3].x = a.x; q[3].u = a.u;
        const int idx[6] = { 0, 1, 2, 0, 2, 3 };
        for (int k : idx) out.push_back(q[k]);
    }
    s_verts.swap(out);
}

struct SmallVtx { short x, y, z, pad; short u, v; unsigned int c; signed char n[4]; };
std::vector<SmallVtx> s_small;

void decodeSmall(const void* data, int count) {
    const int stride = 16;
    s_small.resize(count);
    const unsigned char* p = (const unsigned char*)data;
    for (int i = 0; i < count; i++, p += stride) {
        unsigned short t[2], c; short q[3];
        memcpy(t, p, 4); memcpy(&c, p + 4, 2); memcpy(q, p + 10, 6);
        SmallVtx& o = s_small[i];
        o.u = (short)((int)t[0] - 16384); o.v = (short)((int)t[1] - 16384);
        o.c = expand16(c, 4);
        o.n[0] = (signed char)p[6]; o.n[1] = (signed char)p[7]; o.n[2] = (signed char)p[8]; o.n[3] = 0;
        o.x = q[0]; o.y = q[1]; o.z = q[2]; o.pad = 0;
    }
}

struct Vbo { size_t bytes; int count, vType; GLuint id; bool stale; unsigned int usedFrame; };
std::map<uintptr_t, Vbo> s_vbos;
size_t s_vboMaxBytes = 0;
const int VBO_MIN_VERTS = 192;
const unsigned int VBO_IDLE_FRAMES = 300;

int vertexBytes(int vt) {
    const int tt = vt & 3, ct = (vt >> 2) & 7, nt = (vt >> 5) & 3, pt = (vt >> 7) & 3;
    static const int kSize[4] = { 0, 1, 2, 4 };
    const int sizes[4] = { kSize[tt], ct == 7 ? 4 : ct >= 4 ? 2 : 0, kSize[nt], kSize[pt] };
    const int n[4] = { 2, 1, 3, 3 };
    int off = 0, maxs = 1;
    for (int i = 0; i < 4; i++) {
        if (!sizes[i]) continue;
        off = (off + sizes[i] - 1) & ~(sizes[i] - 1);
        off += sizes[i] * n[i];
        if (sizes[i] > maxs) maxs = sizes[i];
    }
    return (off + maxs - 1) & ~(maxs - 1);
}

std::vector<GLuint> s_spareVbos;
void vboDrop(std::map<uintptr_t, Vbo>::iterator it) {
    if (fx::es2) glDeleteBuffers(1, &it->second.id);
    else {
        glBindBuffer(GL_ARRAY_BUFFER, it->second.id);
        glBufferData(GL_ARRAY_BUFFER, 4, 0, GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        s_spareVbos.push_back(it->second.id);
    }
    s_vbos.erase(it);
}

void vboTouched(const void* p, size_t bytes) {
    const uintptr_t a = (uintptr_t)p, e = a + bytes;
    auto it = s_vbos.lower_bound(e);
    while (it != s_vbos.begin()) {
        --it;
        if (it->first + s_vboMaxBytes <= a) break;
        if (it->first + it->second.bytes > a) it->second.stale = true;
    }
}

void vboSweep() {
    for (auto it = s_vbos.begin(); it != s_vbos.end();) {
        auto next = std::next(it);
        if (s_frameId - it->second.usedFrame > VBO_IDLE_FRAMES) vboDrop(it);
        it = next;
    }
}

std::mutex s_touchLock;
std::vector<std::pair<const void*, size_t>> s_touched;
std::atomic<bool> s_touchPending(false);

void texTouched(const void* p, size_t bytes) {
    const unsigned char* a = (const unsigned char*)p;
    for (GlTex& t : s_texCache)
        for (int l = 0; l <= t.levels; l++) {
            const unsigned char* b = (const unsigned char*)t.px[l];
            if (!b || a >= b + t.bytes[l] || b >= a + bytes) continue;
            t.dirty = true;
            const size_t lo = a > b ? a - b : 0, hi = a + bytes < b + t.bytes[l] ? a + bytes - b : t.bytes[l];
            if (lo < t.lo[l]) t.lo[l] = lo;
            if (hi > t.hi[l]) t.hi[l] = hi;
        }
}

void applyTouched() {
    if (!s_touchPending) return;
    std::lock_guard<std::mutex> lock(s_touchLock);
    for (const auto& t : s_touched) { vboTouched(t.first, t.second); texTouched(t.first, t.second); }
    s_touched.clear();
    s_touchPending = false;
}

bool s_posUv = false;
void setPointers(const Vtx* v) {
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, sizeof(Vtx), &v->x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(Vtx), &v->c);
    glNormalPointer(GL_FLOAT, sizeof(Vtx), &v->nx);
    if (s_posUv) glTexCoordPointer(3, GL_FLOAT, sizeof(Vtx), &v->x);
    else glTexCoordPointer(2, GL_FLOAT, sizeof(Vtx), &v->u);
}
void setSmallPointers() {
    const SmallVtx* v = 0;
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_SHORT, sizeof(SmallVtx), &v->x);
    glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SmallVtx), &v->c);
    glNormalPointer(GL_BYTE, sizeof(SmallVtx), &v->n);
    glTexCoordPointer(2, GL_SHORT, sizeof(SmallVtx), &v->u);
}

void draw(Renderer::ePrimitiveType prim, int count, const void* data, Renderer::eVertexType vType) {
    if (count <= 0 || !data) return;
    applyTouched();
    const bool through = ((int)vType >> 23) & 1;
    const bool cacheable = !through && prim != Renderer::PRIMITIVE_TYPE_SPRITES && count >= VBO_MIN_VERTS &&
                           !inArena(data) && (((int)vType >> 2) & 7) != 0;
    Vbo* vbo = 0;
    if (cacheable) {
        auto it = s_vbos.find((uintptr_t)data);
        if (it != s_vbos.end() && (it->second.count != count || it->second.vType != (int)vType)) {
            vboDrop(it);
            it = s_vbos.end();
        }
        if (it == s_vbos.end()) {
            Vbo n = { (size_t)count * vertexBytes(vType), count, (int)vType, 0, true, 0 };
            if (s_spareVbos.empty()) glGenBuffers(1, &n.id);
            else { n.id = s_spareVbos.back(); s_spareVbos.pop_back(); }
            it = s_vbos.emplace((uintptr_t)data, n).first;
            if (n.bytes > s_vboMaxBytes) s_vboMaxBytes = n.bytes;
        }
        vbo = &it->second;
        vbo->usedFrame = s_frameId;
    }
    const bool small = vbo && (int)vType == Renderer::VERTEX_TYPE_CHUNK && s_texProj == Renderer::TEXPROJ_NONE;
    if (small) { if (vbo->stale) decodeSmall(data, count); }
    else if (!vbo || vbo->stale) decode(data, count, vType);
    GLenum mode = GL_TRIANGLES;
    switch (prim) {
        case Renderer::PRIMITIVE_TYPE_LINE_LIST: mode = GL_LINES; break;
        case Renderer::PRIMITIVE_TYPE_LINE_STRIP: mode = GL_LINE_STRIP; break;
        case Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP: mode = GL_TRIANGLE_STRIP; break;
        case Renderer::PRIMITIVE_TYPE_TRIANGLE_FAN: mode = GL_TRIANGLE_FAN; break;
        case Renderer::PRIMITIVE_TYPE_SPRITES: spritesToTriangles(); break;
        default: break;
    }
    if (!vbo && s_verts.empty()) return;

    const bool tex = s_texEnable && s_tex.px[0];

    glMatrixMode(GL_PROJECTION);
    const float ox = s_ox + s_uiShift[0] * s_k, oy = s_oy + s_uiShift[1] * s_k - s_pan;
    const float* proj = top(Renderer::MATRIX_MODE_PROJECTION);
    const float* view = top(Renderer::MATRIX_MODE_VIEW);
    if (through) {
        glLoadIdentity();
        glOrthof(0, (float)s_winW, (float)s_winH, 0, 0, -65535.0f);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glViewport(0, 0, s_winW, s_winH);

        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
        if (!tex && !s_uiFill)
            for (const Vtx& v : s_verts) { x0 = fminf(x0, v.x); y0 = fminf(y0, v.y); x1 = fmaxf(x1, v.x); y1 = fmaxf(y1, v.y); }
        if (s_uiFill || (x0 <= 0 && y0 <= 0 && x1 >= SW && y1 >= SH)) {
            const float k = fmaxf((float)s_winW / SW, (float)s_winH / SH);
            glTranslatef((s_winW - SW * k) / 2, (s_winH - SH * k) / 2, 0);
            glScalef(k, k, 1);
        } else { glTranslatef(ox, oy, 0); glScalef(s_k, s_k, 1); }
    } else {
        const bool persp = proj[11] != 0 || proj[3] != 0 || proj[7] != 0;
        glViewport(0, 0, s_winW, s_winH);
        if (persp) glLoadMatrixf(proj);
        else {
            const float kx = SW * s_k / s_winW, ky = SH * s_k / s_winH;
            const float tx = (2 * ox + SW * s_k) / s_winW - 1, ty = 1 - (2 * oy + SH * s_k) / s_winH;
            float m[16];
            memcpy(m, proj, sizeof m);
            for (int c = 0; c < 16; c += 4) { m[c] = m[c] * kx + m[c + 3] * tx; m[c + 1] = m[c + 1] * ky + m[c + 3] * ty; }
            glLoadMatrixf(m);
        }
        glMatrixMode(GL_MODELVIEW);
        if (s_lighting) {
            glLoadMatrixf(view);
            for (int i = 0; i < 4; i++) if (s_light[i]) glLightfv(GL_LIGHT0 + i, GL_POSITION, s_lightDir[i]);
        }
        float mv[16];
        mul(mv, view, top(Renderer::MATRIX_MODE_MODEL));
        glLoadMatrixf(mv);
        if (small) glScalef(1 / 32768.0f, 1 / 32768.0f, 1 / 32768.0f);
    }
    depthRange(through);

    if (through && s_lighting) glDisable(GL_LIGHTING);
    if (through && s_fog) glDisable(GL_FOG);

    s_posUv = false;
    s_projUv = tex && !through && s_texProj != Renderer::TEXPROJ_NONE;
    if (tex) {
        glEnable(GL_TEXTURE_2D);
        bindTexture();
        applySampler();
        glMatrixMode(GL_TEXTURE);
        glLoadIdentity();
        if (through) glScalef(1.0f / s_tex.w[0], 1.0f / s_tex.h[0], 1.0f);
        else if (s_texProj == Renderer::TEXPROJ_NONE) {
            glTranslatef(s_texOffset[0], s_texOffset[1], 0);
            glScalef(s_texScale[0], s_texScale[1], 1);
            if (small) { glTranslatef(0.5f, 0.5f, 0); glScalef(1 / 32768.0f, 1 / 32768.0f, 1); }
        } else {

            float m[16];
            memcpy(m, s_texMatrix, sizeof m);
            for (int c = 0; c < 4; c++) { m[c * 4 + 3] = s_texMatrix[c * 4 + 2]; m[c * 4 + 2] = 0; }
            glLoadMatrixf(m);
            s_posUv = s_texProj == Renderer::TEXPROJ_POSITION;
        }
        glMatrixMode(GL_MODELVIEW);
    } else glDisable(GL_TEXTURE_2D);

    const bool cullWas = s_cull;
    if (prim == Renderer::PRIMITIVE_TYPE_SPRITES) glDisable(GL_CULL_FACE);

    if (vbo) {
        glBindBuffer(GL_ARRAY_BUFFER, vbo->id);
        if (vbo->stale) {
            if (small) glBufferData(GL_ARRAY_BUFFER, s_small.size() * sizeof(SmallVtx), s_small.data(), GL_STATIC_DRAW);
            else glBufferData(GL_ARRAY_BUFFER, s_verts.size() * sizeof(Vtx), s_verts.data(), GL_STATIC_DRAW);
            vbo->stale = false;
        }
        if (small) setSmallPointers(); else setPointers((const Vtx*)0);
        glDrawArrays(mode, 0, count);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    } else {
        setPointers(s_verts.data());
        glDrawArrays(mode, 0, (GLsizei)s_verts.size());
    }

    if (cullWas && prim == Renderer::PRIMITIVE_TYPE_SPRITES) glEnable(GL_CULL_FACE);
    if (s_lighting && through) glEnable(GL_LIGHTING);
    if (s_fog && through) glEnable(GL_FOG);
}

void applyTexFunc(int func, bool texAlpha) {
    s_texFuncNow = func; s_texAlphaNow = texAlpha;
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_COMBINE);
    GLenum rgb = GL_MODULATE;
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_TEXTURE);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_RGB, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_RGB, GL_SRC_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB, GL_SRC_ALPHA);
    switch (func) {
        case Renderer::TEXFUNC_DECAL:
            rgb = GL_INTERPOLATE;
            glTexEnvi(GL_TEXTURE_ENV, GL_SRC2_RGB, GL_TEXTURE);
            break;
        case Renderer::TEXFUNC_BLEND:
            rgb = GL_INTERPOLATE;
            glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_RGB, GL_CONSTANT);
            glTexEnvi(GL_TEXTURE_ENV, GL_SRC2_RGB, GL_TEXTURE);
            glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND2_RGB, GL_SRC_COLOR);
            break;
        case Renderer::TEXFUNC_REPLACE: rgb = GL_REPLACE; break;
        case Renderer::TEXFUNC_ADD:     rgb = GL_ADD; break;
        default: break;
    }
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_RGB, rgb);

    const bool fromTex = texAlpha && func != Renderer::TEXFUNC_DECAL;
    const GLenum a = fromTex && func != Renderer::TEXFUNC_REPLACE ? GL_MODULATE : GL_REPLACE;
    glTexEnvi(GL_TEXTURE_ENV, GL_COMBINE_ALPHA, a);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC0_ALPHA, fromTex ? GL_TEXTURE : GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_SRC1_ALPHA, GL_PRIMARY_COLOR);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND0_ALPHA, GL_SRC_ALPHA);
    glTexEnvi(GL_TEXTURE_ENV, GL_OPERAND1_ALPHA, GL_SRC_ALPHA);
}

GLenum blendFactor(int f, bool srcSlot, unsigned int fix) {
    switch (f) {
        case Renderer::BLEND_OTHER_COLOUR: return srcSlot ? GL_DST_COLOR : GL_SRC_COLOR;
        case Renderer::BLEND_ONE_MINUS_OTHER_COLOUR: return srcSlot ? GL_ONE_MINUS_DST_COLOR : GL_ONE_MINUS_SRC_COLOR;
        case Renderer::BLEND_SRC_ALPHA: return GL_SRC_ALPHA;
        case Renderer::BLEND_ONE_MINUS_SRC_ALPHA: return GL_ONE_MINUS_SRC_ALPHA;
        case Renderer::BLEND_DST_ALPHA: return GL_DST_ALPHA;
        case Renderer::BLEND_ONE_MINUS_DST_ALPHA: return GL_ONE_MINUS_DST_ALPHA;
        default: break;
    }
    fix &= 0xFFFFFF;
    if (fix == 0xFFFFFF) return GL_ONE;
    if (fix == 0) return GL_ZERO;
    if (fx::es2) { fx::BlendColor(channel(fix, 0), channel(fix, 8), channel(fix, 16), 1); return 0x8001; }

    return srcSlot ? GL_SRC_ALPHA : GL_ONE;
}

void applyPersistentState() {

    glDisable(GL_DITHER);
    glShadeModel(GL_SMOOTH);
    glEnable(GL_SCISSOR_TEST);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    const float zero[4] = { 0, 0, 0, 0 };
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, zero);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, zero);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 1);
    for (int i = 0; i < 4; i++) {
        glLightfv(GL_LIGHT0 + i, GL_AMBIENT, zero);
        glLightfv(GL_LIGHT0 + i, GL_SPECULAR, zero);
    }
    glFogf(GL_FOG_MODE, GL_LINEAR);
    const char* ext = (const char*)glGetString(GL_EXTENSIONS);
    s_lodBias = fx::es2 || (ext && strstr(ext, "GL_EXT_texture_lod_bias"));
}
}

void renderGlPixelsWritten(const void* p, size_t bytes) {
    std::lock_guard<std::mutex> lock(s_touchLock);
    s_touched.push_back({ p, bytes });
    s_touchPending = true;
}

static void contextLost() {
    s_texCache.clear();
    s_vbos.clear();
    s_spareVbos.clear();
    s_scratchTex = 0;
    fx::start();
    applyPersistentState();
    applyTexFunc(s_texFuncNow, s_texAlphaNow);
    glesOverlayLost();
}

void Renderer::Initialise() {
    for (int m = 0; m < 3; m++) { s_stack[m].top = 0; identity(s_stack[m].m[0].m); }
    identity(s_texMatrix);
    fx::start();
    applyPersistentState();
    StateSetColour(0xFFFFFFFFu);
    StateSetDepthBias(0);
    StateSetTextureFunc(TEXFUNC_MODULATE, true);
    StateSetTextureScale(1, 1);
    StateSetTextureOffset(0, 0);
}
void Renderer::Terminate() {}
bool Renderer::StartFrame(unsigned int clearAbgr) {
    s_arenaUsed = 0;
    vboSweep();
    if (androidContextLost()) contextLost();
    layout();
    s_pan = androidKeyboardPan(s_oy, s_k);
    s_uiShift[0] = s_uiShift[1] = 0;
    fx::gammaExp = fabsf(s_gammaExp - 1.0f) < 1e-3f ? 1 : s_gammaExp;
    glViewport(0, 0, s_winW, s_winH);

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

void renderGlSetGamma(float slider) { s_gammaExp = 1.0f / (slider * 1.5f + 0.5f); }

static void rawState() {
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glViewport(0, 0, s_winW, s_winH);
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glOrthof(0, (float)s_winW, (float)s_winH, 0, -1, 1);
    glMatrixMode(GL_TEXTURE); glLoadIdentity();
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
    glDepthRangef(0, 1);
    glDisable(GL_DEPTH_TEST); glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE);
    glDisable(GL_SCISSOR_TEST); glDisable(GL_FOG); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_NORMAL_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
}
static void rawDone() {
    glEnable(GL_SCISSOR_TEST);
    if (s_fog) glEnable(GL_FOG);
    if (s_lighting) glEnable(GL_LIGHTING);
    applyTexFunc(s_texFuncNow, s_texAlphaNow);
}

static void gammaPass() {
    if (fx::es2 || fabsf(s_gammaExp - 1.0f) < 1e-3f) return;
    const float m = powf(0.5f, s_gammaExp - 1.0f), W = (float)s_winW, H = (float)s_winH;
    const float xy[8] = { 0, 0, W, 0, 0, H, W, H };
    rawState();
    const float c = m > 1 ? m - 1 : m;
    if (m > 1) glBlendFunc(GL_DST_COLOR, GL_ONE); else glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    glColor4f(c, c, c, 1);
    glVertexPointer(2, GL_FLOAT, 0, xy);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    rawDone();
}

static GLuint s_ovTex = 0;
void glesOverlayLost() { s_ovTex = 0; }
void glesOverlayDraw(const unsigned int* rgba, int tw, int th, const GlesQuad* q, int n) {
    if (n <= 0 || !rgba) return;
    fx::gammaExp = 1;
    fx::added = false;
    rawState();
    glEnable(GL_TEXTURE_2D);
    if (!s_ovTex) glGenTextures(1, &s_ovTex);
    glBindTexture(GL_TEXTURE_2D, s_ovTex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    static const unsigned int* up = 0; static GLuint upTex = 0;
    if (up != rgba || upTex != s_ovTex) {
        up = rgba; upTex = s_ovTex;
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, tw, th, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    }
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int i = 0; i < n; i++) {
        const GlesQuad& r = q[i];
        const GLint filter = r.kind ? GL_LINEAR : GL_NEAREST;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, filter);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, filter);
        if (r.kind == 2) glBlendFunc(GL_ONE_MINUS_DST_COLOR, GL_ONE_MINUS_SRC_COLOR);
        else glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        const float xy[8] = { r.x, r.y, r.x + r.w, r.y, r.x, r.y + r.h, r.x + r.w, r.y + r.h };
        const float u0 = r.sx / (float)tw, v0 = r.sy / (float)th, u1 = (r.sx + r.sw) / (float)tw, v1 = (r.sy + r.sh) / (float)th;
        const float uv[8] = { u0, v0, u1, v0, u0, v1, u1, v1 };
        glColor4f(channel(r.abgr, 0), channel(r.abgr, 8), channel(r.abgr, 16), channel(r.abgr, 24));
        glVertexPointer(2, GL_FLOAT, 0, xy);
        glTexCoordPointer(2, GL_FLOAT, 0, uv);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    }
    rawDone();
}

void glesToCanvas(float px, float py, float* x, float* y) { *x = (px - s_ox) / s_k; *y = (py - s_oy + s_pan) / s_k; }
void glesUiShift(float* x, float* y) { *x = s_uiShift[0]; *y = s_uiShift[1]; }
void glesSlide(float dy) { s_uiShift[1] = dy; }
float glesUiScale() { return s_k; }
float glesUiPlainScale() { return s_plainK; }
void glesPanelSize(int step) { s_panelSize = step; }
void glesUiFocus(float w, float y, float h) { s_focusW = w; s_focusY = y; s_focusH = h; }
static float s_worldTan = 0.7f;
float glesUiTall() { return floorf(s_winH / s_k); }
float glesWorldTan() { return s_worldTan; }
float glesAspect() { return (float)s_winW / s_winH; }

void Renderer::EndFrame() {
    const bool other = s_focusH > 0 && (s_focusW != s_focusUsed[0] || s_focusY != s_focusUsed[1]);
    if (androidMenuJump() || s_focusH != s_focusUsed[2] || other) { s_frameId++; return; }
    gammaPass();
    androidDrawOverlay(s_winW, s_winH);
    androidSwap(g_fpsCap30 != 0);
    s_frameId++;
}
void Renderer::FinishFrame() { glFinish(); }
void Renderer::ListSync() {}
void Renderer::DeferFree(void* p) {
    auto it = s_vbos.find((uintptr_t)p);
    if (it != s_vbos.end()) vboDrop(it);
    free(p);
}
int  Renderer::FrameSteps() { return 1; }
void Renderer::SetupPerspective(float fovDeg, float zNear, float zFar) {
    if (zFar > 8) s_worldTan = tanf(fovDeg * (float)M_PI / 360.0f);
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

bool glesPhoto(const char* path) {
    gammaPass();
    std::vector<unsigned char> win((size_t)s_winW * s_winH * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, s_winW, s_winH, GL_RGBA, GL_UNSIGNED_BYTE, win.data());
    for (size_t i = 3; i < win.size(); i += 4) win[i] = 255;
    png_image img;
    memset(&img, 0, sizeof img);
    img.version = PNG_IMAGE_VERSION;
    img.width = s_winW; img.height = s_winH;
    img.format = PNG_FORMAT_RGBA;
    img.flags = PNG_IMAGE_FLAG_FAST;
    return png_image_write_to_file(&img, path, 0, win.data(), -s_winW * 4, 0) != 0;
}

bool Renderer::ScreenshotPng(const char* path, int shrink, int outW, int outH) {
    if (shrink < 1) shrink = 1;
    if (outW <= 0 || outW * shrink > SW) outW = SW / shrink;
    if (outH <= 0 || outH * shrink > SH) outH = SH / shrink;
    const int x0 = (SW - outW * shrink) / 2, y0 = (SH - outH * shrink) / 2;

    const float cover = fminf((float)s_winW / SW, (float)s_winH / SH);
    const float bx = (s_winW - SW * cover) / 2, by = (s_winH - SH * cover) / 2;
    std::vector<unsigned char> win((size_t)s_winW * s_winH * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, s_winW, s_winH, GL_RGBA, GL_UNSIGNED_BYTE, win.data());
    auto at = [&](int x, int y) {
        const int wx = (int)(bx + (x + 0.5f) * cover), wy = s_winH - 1 - (int)(by + (y + 0.5f) * cover);
        return &win[((size_t)wy * s_winW + wx) * 4];
    };
    FILE* f = fopen(path, "wb");
    if (!f) return false;
    png_structp png = png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0);
    png_infop info = png ? png_create_info_struct(png) : 0;
    if (!png || !info || setjmp(png_jmpbuf(png))) {
        if (png) png_destroy_write_struct(&png, info ? &info : 0);
        fclose(f);
        return false;
    }
    png_init_io(png, f);
    png_set_IHDR(png, info, outW, outH, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT,
                 PNG_FILTER_TYPE_DEFAULT);
    png_write_info(png, info);
    std::vector<unsigned char> row((size_t)outW * 3);
    const unsigned int n = (unsigned int)(shrink * shrink);
    for (int y = 0; y < outH; y++) {
        for (int x = 0; x < outW; x++) {
            unsigned int s[3] = { 0, 0, 0 };
            for (int sy = 0; sy < shrink; sy++)
                for (int sx = 0; sx < shrink; sx++) {
                    const unsigned char* p = at(x0 + x * shrink + sx, y0 + y * shrink + sy);
                    for (int c = 0; c < 3; c++) s[c] += p[c];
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

    aspect *= glesAspect() / ((float)SW / SH);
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

static void enable(GLenum cap, bool on) { if (on) glEnable(cap); else glDisable(cap); }
void Renderer::StateSetColour(unsigned int abgr) { s_colour = abgr; }
void Renderer::StateSetFaceCull(bool on) { s_cull = on; enable(GL_CULL_FACE, on); }
void Renderer::StateSetTextureEnable(bool on) { s_texEnable = on; }
void Renderer::StateSetFrontFaceCCW(bool ccw) { glFrontFace(ccw ? GL_CCW : GL_CW); }
static bool s_addFunc = false;
void Renderer::StateSetBlendEnable(bool on) { s_blend = on; fx::added = on && s_addFunc; enable(GL_BLEND, on); }
void Renderer::StateSetBlendFunc(eBlendFactor src, eBlendFactor dst, unsigned int fixSrc, unsigned int fixDst) {
    const GLenum s = blendFactor(src, true, fixSrc), d = blendFactor(dst, false, fixDst);
    glBlendFunc(s, d);
    s_addFunc = d == GL_ONE && s != GL_ZERO;
    fx::added = s_blend && s_addFunc;
}
void Renderer::StateSetAlphaTestEnable(bool on) { enable(GL_ALPHA_TEST, on); }
void Renderer::StateSetAlphaFunc(eCompare func, int ref, int) { glAlphaFunc(glCompare(func), (float)ref / 255.0f); }
void Renderer::StateSetDepthTestEnable(bool on) { enable(GL_DEPTH_TEST, on); }
void Renderer::StateSetDepthWrite(bool on) { s_depthMask = on; glDepthMask(on ? GL_TRUE : GL_FALSE); }

void Renderer::StateSetDepthFunc(eCompare func) { glDepthFunc(glCompare(func)); }
void Renderer::StateSetDepthBias(int offset) { s_depthBias = offset; }
void Renderer::StateSetTextureWrap(bool clamp) { s_clamp = clamp; }
void Renderer::StateSetTextureFunc(eTexFunc func, bool useTextureAlpha) { applyTexFunc(func, useTextureAlpha); }
void Renderer::StateSetTextureLodSlope(float, float bias) { s_lodMode = 0; s_lodValue = bias; }
void Renderer::StateSetFogEnable(bool on) { s_fog = on; enable(GL_FOG, on); }
void Renderer::StateSetFog(float n, float f, unsigned int abgr) {
    float c[4];
    colour4(abgr, c);
    glFogf(GL_FOG_START, n);
    glFogf(GL_FOG_END, f);
    glFogfv(GL_FOG_COLOR, c);
}
void Renderer::StateSetLightingEnable(bool on) { s_lighting = on; enable(GL_LIGHTING, on); }
void Renderer::StateSetLightEnable(int light, bool on) { s_light[light & 3] = on; enable(GL_LIGHT0 + (light & 3), on); }
void Renderer::StateSetLightDirection(int light, const RenderVec3* d) {
    float* p = s_lightDir[light & 3];
    p[0] = d->x; p[1] = d->y; p[2] = d->z; p[3] = 0;
}
void Renderer::StateSetLightColour(int light, unsigned int abgr) {
    float c[4];
    colour4(abgr, c);
    glLightfv(GL_LIGHT0 + (light & 3), GL_DIFFUSE, c);
}
void Renderer::StateSetLightAmbientColour(unsigned int abgr) {
    float c[4];
    colour4(abgr, c);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, c);
}
void Renderer::StateSetLightMaterialFromVertex() {}
void Renderer::StateSetTextureOffset(float u, float v) { s_texOffset[0] = u; s_texOffset[1] = v; }
void Renderer::StateSetTextureMatrix(const float* m16) { memcpy(s_texMatrix, m16, sizeof s_texMatrix); }
void Renderer::StateSetTextureEnvColour(unsigned int abgr) {
    float c[4];
    colour4(abgr, c);
    glTexEnvfv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_COLOR, c);
}

void Renderer::StateSetScissor(int x0, int y0, int w, int h) {
    if (x0 <= 0 && y0 <= 0 && x0 + w >= SW && y0 + h >= SH) { glScissor(0, 0, s_winW, s_winH); return; }
    const float ox = s_ox + s_uiShift[0] * s_k, oy = s_oy + s_uiShift[1] * s_k - s_pan;
    const int l = (int)(ox + x0 * s_k), t = (int)(oy + y0 * s_k), r = (int)(ox + (x0 + w) * s_k), b = (int)(oy + (y0 + h) * s_k);
    glScissor(l, s_winH - b, r > l ? r - l : 0, b > t ? b - t : 0);
}
void Renderer::StateSetClearDepth(unsigned int depth) { glClearDepthf(depth / 65535.0f); }
void Renderer::Clear(int flags) {
    float c[4];
    colour4(s_clearColour, c);
    if (fx::es2) for (int i = 0; i < 3; i++) c[i] = powf(c[i], fx::gammaExp);
    glClearColor(c[0], c[1], c[2], c[3]);
    GLbitfield b = 0;
    if (flags & CLEAR_COLOUR) b |= GL_COLOR_BUFFER_BIT;
    if (flags & CLEAR_DEPTH) b |= GL_DEPTH_BUFFER_BIT;
    if (flags & CLEAR_STENCIL) b |= GL_STENCIL_BUFFER_BIT;
    glDepthMask(GL_TRUE);
    glClear(b);
    glDepthMask(s_depthMask ? GL_TRUE : GL_FALSE);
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
void Renderer::StateSetTextureFilter(eTexFilter min, eTexFilter mag) {
    static const GLint k[8] = { GL_NEAREST, GL_LINEAR, GL_NEAREST, GL_LINEAR,
                                GL_NEAREST_MIPMAP_NEAREST, GL_LINEAR_MIPMAP_NEAREST,
                                GL_NEAREST_MIPMAP_LINEAR, GL_LINEAR_MIPMAP_LINEAR };
    s_minFilter = k[min & 7];
    s_magFilter = (mag & 1) ? GL_LINEAR : GL_NEAREST;
}
void Renderer::StateSetTextureLodAuto(float bias) { s_lodMode = 0; s_lodValue = bias; }
void Renderer::StateSetTextureLodConst(float lod) { s_lodMode = 1; s_lodValue = lod; }
void Renderer::StateSetTextureScale(float u, float v) { s_texScale[0] = u; s_texScale[1] = v; }
void Renderer::StateSetTextureProjection(eTexProjection src) { s_texProj = src; }
void* Renderer::TextureMemAlloc(unsigned int) { return 0; }
void Renderer::TextureMemFree(void*) {}
void Renderer::TextureForget(const void*) {}

void* Renderer::FrameCopy(const void* src, int bytes) {
    void* p = arenaAlloc(bytes);
    if (p) memcpy(p, src, bytes);
    return p;
}
void* Renderer::FrameAlloc(int bytes) { return arenaAlloc(bytes); }
void* Renderer::FrameAllocPriority(int bytes) { return arenaAlloc(bytes); }
void* Renderer::ListAlloc(int bytes) { return arenaAlloc(bytes); }
unsigned int Renderer::FrameId() { return s_frameId; }
void Renderer::UiSpare(int* x, int* y) { *x = s_k >= 1 && s_ox > 0 ? (int)(s_ox / s_k) : 0; *y = s_k >= 1 && s_oy > 0 ? (int)(s_oy / s_k) : 0; }
void Renderer::UiShift(int dx, int dy) { s_uiShift[0] = dx; s_uiShift[1] = dy; }
void Renderer::StateSetClearColour(unsigned int) {}
void Renderer::ViewSet(int, int, bool) {}
float Renderer::ViewAspect() { return (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT; }
void Renderer::UiFill(bool on) { s_uiFill = on; }
