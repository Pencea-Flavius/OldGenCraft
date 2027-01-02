
#include "render/render_manager.h"
void chunkMeshFree(void* p);
void* chunkMeshBorrowOrAsk(__SIZE_TYPE__ n);
#include "gpu/texture.h"
#include "platform/sys.h"
#include "util/prof.h"
#include <kernel.h>
#include <dma.h>
#include <dma_tags.h>
#include <gif_tags.h>
#include <vif_codes.h>
#include <gs_gp.h>
#include <gs_psm.h>
#include <graph.h>
#include <gs_privileged.h>
#include <draw.h>
#include <malloc.h>
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <unordered_map>
#include <cstdint>
#include <cstdio>
#include <png.h>

extern volatile int g_meshOOM;

extern "C" {
extern u32 ps2ChunkVu1_CodeStart __attribute__((section(".vudata")));
extern u32 ps2ChunkVu1_CodeEnd __attribute__((section(".vudata")));
extern u32 ps2ChunkVu1_Kick __attribute__((section(".vudata")));
extern u32 ps2GenVu1_Start __attribute__((section(".vudata")));
extern u32 ps2NearVu1_Start __attribute__((section(".vudata")));
extern u32 ps2PcVu1_Start __attribute__((section(".vudata")));
extern u32 ps2PtVu1_Start __attribute__((section(".vudata")));
extern u32 ps2PVu1_Start __attribute__((section(".vudata")));
}

int g_fpsCap30 = 1;
unsigned int g_vcSameRefresh, g_vcDrops, g_postLate, g_listBadFinish, g_listBadFinishSite;
unsigned int g_guStompPhase, g_guStompWhat, g_guStompCount, g_guRepairCount;
unsigned int g_frameAllocFails, g_frameAllocListFails, g_frameAllocNull, g_drawLiveHits, g_drawLiveDrv;
unsigned int g_deferStalls, g_callCanaryBroken, g_listPeakBytes, g_listOverruns;
int g_vcLast, g_vcMin, g_vcMax, g_listBadFinishRet;

namespace {
typedef unsigned long long u64;
const int SW = Renderer::SCREEN_WIDTH, SH = Renderer::SCREEN_HEIGHT;

int FRAME_W = 640;
int FRAME_H = 448;

int FBW = FRAME_W, FBH = FRAME_H, VIEW_X = 0, VIEW_Y = 0;
int OFS_X = 2048 - FRAME_W / 2, OFS_Y = 2048 - FRAME_H / 2;
bool s_wide = false, s_wideWanted = false;
bool s_prog = false, s_progWanted = false;
float s_aspectK = (480.0f / 272.0f) / (4.0f / 3.0f);
float s_tvK = s_aspectK;
float s_viewAspect = 480.0f / 272.0f;
int s_uiShift[2] = { 0, 0 };
bool s_uiFill = false;

float s_uiK = 1;
inline float uiX(float x) { return (FBW - SW * s_uiK) * 0.5f + (s_uiShift[0] + x) * s_uiK; }
inline float uiY(float y) { return (FBH - SH * s_uiK) * 0.5f + (s_uiShift[1] + y) * s_uiK; }
bool s_uiSpace = true;

int FB_PAGES = 70;
int PAGE_FB0 = 0, PAGE_FB1 = 70, PAGE_Z = 140;
int PAGE_TEX0 = 210;
const int PAGE_END = 512;
int s_drawBuf = 0;

struct Diag { int draws, texDraws, bindFail, uploads, uploadBytes, tris, pktSends;
             int upScratch, upConv, upEvict, upBand; int bigW, bigH, bigFmt, bigWhy; } s_diag;

struct VtDiag { int vt, draws, in, off, out, cull, emit; unsigned long long us; } s_vtd[16];
int s_curVt = 0;
VtDiag* vtd() {
    for (VtDiag& d : s_vtd) if (d.vt == s_curVt && d.draws) return &d;
    for (VtDiag& d : s_vtd) if (!d.draws) { d.vt = s_curVt; return &d; }
    return &s_vtd[15];
}

const int ARENA_BYTES = 1024 * 1024;
unsigned char* s_arena = 0;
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

const int PKT_QW = 32768;
const int PKT_MARGIN_QW = 256;
u64* s_pkt[2];
int s_pktIdx = 0;
u64* s_cur = 0;
u64* s_cntTag = 0;

u64* s_regTag = 0;
int s_regNloop = 0, s_regNreg = 0, s_regMax = 0;
u64 s_regPrim = 0;

u64* pktBase() { return s_pkt[s_pktIdx]; }
int pktUsedQw() { return (int)(s_cur - pktBase()) / 2; }

void openCnt() { s_cntTag = s_cur; s_cur += 2; }
void closeCnt() {
    if (!s_cntTag) return;
    const int qwc = (int)(s_cur - s_cntTag) / 2 - 1;
    if (qwc == 0) s_cur = s_cntTag;
    else { s_cntTag[0] = DMATAG(qwc, 0, DMA_TAG_CNT, 0, 0, 0); s_cntTag[1] = 0; }
    s_cntTag = 0;
}

void closeRegs() {
    if (!s_regTag) return;
    if ((s_cur - s_regTag) & 1) *s_cur++ = 0;
    s_regTag[0] |= (u64)(s_regNloop & 0x7FFF);
    s_regTag = 0;
}

void pktSend(bool last) {
    closeRegs();
    closeCnt();
    s_cur[0] = DMATAG(0, 0, DMA_TAG_END, 0, 0, 0); s_cur[1] = 0; s_cur += 2;
    s_diag.pktSends++;
    FlushCache(0);
    dma_channel_wait(DMA_CHANNEL_GIF, 0);
    dma_channel_send_chain(DMA_CHANNEL_GIF, pktBase(), 0, 0, 0);
    if (last) dma_channel_wait(DMA_CHANNEL_GIF, 0);
    s_pktIdx ^= 1;
    s_cur = pktBase();
    openCnt();
}

void beginRegs(u64 prim, int nreg, u64 regs, int maxLoop);
void ensureRoom(int qw) {
    if (pktUsedQw() + qw + PKT_MARGIN_QW > PKT_QW) {
        const bool reopen = s_regTag != 0;
        const u64 prim = s_regPrim;
        const int nreg = s_regNreg;
        const u64 regs = reopen ? s_regTag[1] : 0;
        pktSend(false);
        if (reopen) beginRegs(prim, nreg, regs, s_regMax);
    }
}

u64* s_adTag = 0;
int s_adCount = 0;
void vuPhaseClose();
void adBegin() { vuPhaseClose(); closeRegs(); ensureRoom(64); s_adTag = s_cur; s_cur += 2; s_adCount = 0; }
void ad(int reg, u64 v) { s_cur[0] = v; s_cur[1] = (u64)reg; s_cur += 2; s_adCount++; }
void adEnd() {
    if (!s_adCount) { s_cur = s_adTag; return; }
    s_adTag[0] = GIF_SET_TAG(s_adCount, 1, 0, 0, 0, 1);
    s_adTag[1] = GIF_REG_AD;
}

void beginRegs(u64 prim, int nreg, u64 regs, int maxLoop) {
    vuPhaseClose();
    closeRegs();
    ensureRoom(6);
    s_cur[0] = GIF_SET_TAG(1, 1, 0, 0, 0, 1); s_cur[1] = GIF_REG_AD;
    s_cur[2] = prim; s_cur[3] = GS_REG_PRIM;
    s_cur += 4;
    s_regTag = s_cur;
    s_cur[0] = GIF_SET_TAG(0, 1, 0, 0, 1, nreg); s_cur[1] = regs; s_cur += 2;
    s_regNloop = 0; s_regNreg = nreg; s_regPrim = prim; s_regMax = maxLoop;
}

void regsRoom(int n) {
    const int qw = (n * s_regNreg + 1) / 2 + 2;
    if (s_regNloop + n > s_regMax || pktUsedQw() + qw + PKT_MARGIN_QW > PKT_QW) {
        const u64 prim = s_regPrim, regs = s_regTag[1];
        const int nreg = s_regNreg, maxLoop = s_regMax;
        closeRegs();
        ensureRoom(qw);
        beginRegs(prim, nreg, regs, maxLoop);
    }
}

float channel(unsigned int abgr, int shift) { return (float)((abgr >> shift) & 0xFF) / 255.0f; }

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
unsigned int s_clearDepth = 0;
bool s_blend = false, s_texEnable = true, s_lighting = false, s_fog = false;
bool s_cull = false, s_ccw = false;
bool s_alphaTest = false, s_depthTest = true, s_depthWrite = true;
int s_alphaFunc = Renderer::CMP_GREATER, s_alphaRef = 0;
int s_depthFunc = Renderer::CMP_GEQUAL;
int s_alphaMask = 0;
int s_blendSrc = Renderer::BLEND_SRC_ALPHA, s_blendDst = Renderer::BLEND_ONE_MINUS_SRC_ALPHA;
unsigned int s_fixSrc = 0, s_fixDst = 0;
int s_texFunc = Renderer::TEXFUNC_MODULATE;
bool s_texAlpha = true;
bool s_light[4];
float s_lightDir[4][3];
float s_lightCol[4][3];
float s_ambient[3] = { 0, 0, 0 };
float s_fogNear = 0, s_fogFar = 1;
unsigned int s_fogColour = 0;
int s_depthBias = 0;
float s_texScale[2] = { 1, 1 }, s_texOffset[2] = { 0, 0 };
float s_texMatrix[16];
int s_texProj = Renderer::TEXPROJ_NONE;
bool s_linear = false;
int s_minFilter = Renderer::TEXFILTER_NEAREST;

bool s_lodConst = true;
int s_lodK = 0;
int lodSlopeK(float slope, float bias) { return (int)lroundf((log2f(slope) + bias) * 16.0f); }
bool s_clamp = false;
int s_scissor[4] = { 0, 0, SW, SH };

unsigned char s_to128[256], s_to64[256];

struct GsRegs { u64 test, alpha, tex0, tex1, clamp, zbuf, frame, scissor, fogcol, dthe, miptbp1; } s_sent;
bool s_sentValid = false;

struct Pending {
    int fmt, levels;
    const void* mipPx[3];
    bool swizzled;
    int w, h, stride;
    const void* px;
    const unsigned int* pal;
    int palEntries;
} s_tex;

struct GsTex {
    const void* px;
    int fmt, w, h;
    unsigned int palHash;
    int  lumAlpha;
    size_t bytes;
    void* conv;
    unsigned int* clut;
    int psm, tbw, tw, th;
    int pages, tbp, cbp;
    int mipN;
    int mtbp[3], mtbw[3];
    unsigned int gen;
    bool dirty, convDirty;

    enum { BANDS = 4 };
    size_t bandLo[BANDS], bandHi[BANDS];
    int bands;
};
std::vector<GsTex*> s_texCache;
GsTex s_scratch;
int s_vramNext = PAGE_TEX0;
unsigned int s_vramGen = 1;

int bitsPerTexel(int fmt) {
    switch (fmt) {
        case TEX_FMT_8888: case TEX_FMT_T32: return 32;
        case TEX_FMT_T8: return 8;
        case TEX_FMT_T4: return 4;
        default: return 16;
    }
}
int log2ceil(int v) { int l = 0; while ((1 << l) < v) l++; return l; }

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

int texPages(int psm, int tbw, int h) {
    int pw = 64, ph = 32;
    if (psm == GS_PSM_16) ph = 64;
    if (psm == GS_PSM_8) { pw = 128; ph = 64; }
    if (psm == GS_PSM_4) { pw = 128; ph = 128; }
    const int wPages = (tbw * 64 + pw - 1) / pw;
    return wPages * ((h + ph - 1) / ph);
}

int s_lumAlpha = 0;
bool s_glintTint = false;
int lumMode() {
    if (s_blend && s_blendSrc == Renderer::BLEND_FIX && (s_fixSrc & 0xFFFFFF) == 0 &&
        s_blendDst == Renderer::BLEND_ONE_MINUS_OTHER_COLOUR) return 3;
    if (!s_blend || s_blendSrc != Renderer::BLEND_OTHER_COLOUR || s_blendDst != Renderer::BLEND_FIX) return 0;
    if ((s_fixDst & 0xFFFFFF) == 0xFFFFFF) return 1;
    if ((s_fixDst & 0xFFFFFF) == 0) return 2;
    return 0;
}
bool lumAlphaBlend() { return lumMode() != 0; }

bool convert(GsTex* t, const Pending& p, unsigned char* (*alloc)(size_t)) {
    const int bpt = bitsPerTexel(p.fmt);
    const int rowBytes = p.stride * bpt / 8;
    const unsigned char* src = (const unsigned char*)p.px;
    const size_t srcBytes = (size_t)rowBytes * p.h;
    t->psm = p.fmt == TEX_FMT_T8 ? GS_PSM_8 : p.fmt == TEX_FMT_T4 ? GS_PSM_4
           : (p.fmt == TEX_FMT_5551 || p.fmt == TEX_FMT_5650) ? GS_PSM_16 : GS_PSM_32;
    const bool swz = p.swizzled && rowBytes % 16 == 0 && p.h % 8 == 0;
    const bool lum = t->lumAlpha && p.fmt == TEX_FMT_8888;
    const bool needConvert = lum || swz || p.fmt == TEX_FMT_4444 || p.fmt == TEX_FMT_5650 || p.stride != p.w ||
                             ((uintptr_t)src & 15) || (srcBytes & 15);
    if (!needConvert) { t->conv = 0; return true; }
    const int outBpt = t->psm == GS_PSM_32 ? 32 : t->psm == GS_PSM_16 ? 16 : bpt;
    const size_t outRow = (size_t)p.w * outBpt / 8;
    const size_t outBytes = (outRow * p.h + 15) & ~(size_t)15;
    unsigned char* out = alloc(outBytes);
    if (!out) { t->conv = 0; return false; }
    memset(out, 0, outBytes);

    const unsigned char* lin = src;
    unsigned char* tmp = 0;
    if (swz) {
        tmp = (unsigned char*)malloc(srcBytes);
        if (tmp) { unswizzle(tmp, src, rowBytes, p.h); lin = tmp; }
    }
    for (int y = 0; y < p.h; y++) {
        const unsigned char* r = lin + (size_t)y * rowBytes;
        unsigned char* o = out + y * outRow;
        if (p.fmt == TEX_FMT_4444) {
            unsigned int* d = (unsigned int*)o;
            for (int x = 0; x < p.w; x++) {
                const unsigned short s = r[2 * x] | r[2 * x + 1] << 8;
                d[x] = (s & 15) * 17 | ((s >> 4) & 15) * 17 << 8 | ((s >> 8) & 15) * 17 << 16 | (unsigned)((s >> 12) * 17) << 24;
            }
        } else if (p.fmt == TEX_FMT_5650) {
            unsigned short* d = (unsigned short*)o;
            for (int x = 0; x < p.w; x++) {
                const unsigned short s = r[2 * x] | r[2 * x + 1] << 8;
                d[x] = (s & 31) | ((s >> 6) & 31) << 5 | (s >> 11) << 10 | 0x8000;
            }
        } else if (lum) {
            const unsigned int* in = (const unsigned int*)r;
            unsigned int* d = (unsigned int*)o;
            for (int x = 0; x < p.w; x++) {
                const unsigned int c = in[x];
                const unsigned int l = ((c & 255) + ((c >> 8) & 255) + ((c >> 16) & 255)) / 3;
                if (t->lumAlpha == 3) d[x] = (c & 0xFFFFFFu) | (l * 128 / 255) << 24;
                else if (t->lumAlpha == 2)
                    d[x] = (c & 0xFFFFFFu) | ((c >> 24) < 128 ? 128u : l * 128 / 255) << 24;
                else
                    d[x] = (c & 0xFFFFFFu) | (l * 80 / 255) << 24;
            }
        } else memcpy(o, r, outRow);
    }
    free(tmp);
    t->conv = out;
    return true;
}

unsigned char* heapAlloc(size_t n) {
    void* p = memalign(64, n);
#if !defined(ALLOC_TRACE)
    if (!p) p = chunkMeshBorrowOrAsk(n);
#endif
    return (unsigned char*)p;
}
unsigned char* frameAlloc(size_t n) { return (unsigned char*)arenaAlloc((int)n); }

void buildClut(GsTex* t, const Pending& p, unsigned int* dst) {
    const int n = p.fmt == TEX_FMT_T8 ? 256 : 16;
    for (int i = 0; i < n; i++) {
        const unsigned int c = p.pal && i < p.palEntries ? p.pal[i] : 0;

        const int pos = n == 256 ? ((i & ~0x18) | ((i & 8) << 1) | ((i & 16) >> 1)) : i;
        dst[pos] = c;
    }
    (void)t;
}

void upload(const void* data, int bytes, int dbp, int dbw, int psm, int w, int h, int dy = 0) {
    s_diag.uploads++; s_diag.uploadBytes += bytes;
    adBegin();
    ad(GS_REG_BITBLTBUF, GS_SET_BITBLTBUF(0, 0, 0, dbp, dbw, psm));
    ad(GS_REG_TRXPOS, GS_SET_TRXPOS(0, 0, 0, dy, 0));
    ad(GS_REG_TRXREG, GS_SET_TRXREG(w, h));
    ad(GS_REG_TRXDIR, GS_SET_TRXDIR(0));
    adEnd();
    const unsigned char* p = (const unsigned char*)data;
    int qwLeft = (bytes + 15) / 16;
    while (qwLeft > 0) {
        const int n = qwLeft > 32767 ? 32767 : qwLeft;
        ensureRoom(4);
        s_cur[0] = GIF_SET_TAG(n, 1, 0, 0, 2, 0); s_cur[1] = 0; s_cur += 2;
        closeCnt();
        s_cur[0] = DMATAG(n, 0, DMA_TAG_REF, 0, (unsigned int)(uintptr_t)p & 0x0FFFFFFF, 0); s_cur[1] = 0;
        s_cur += 2;
        openCnt();
        p += n * 16;
        qwLeft -= n;
    }
}

int vramAlloc(int pages) {
    if (pages > PAGE_END - PAGE_TEX0) return -1;
    if (s_vramNext + pages > PAGE_END) { s_vramNext = PAGE_TEX0; s_vramGen++; }
    const int at = s_vramNext;
    s_vramNext += pages;
    return at;
}

int usableMips(const GsTex* t, const Pending& p) {
    if (t->conv || p.fmt != TEX_FMT_8888 || p.swizzled || p.levels <= 0) return 0;
    int n = 0, w = p.w, h = p.h;
    for (; n < p.levels && n < 3; n++) {
        w >>= 1; h >>= 1;
        if (w < 8 || h < 8 || !p.mipPx[n] || ((uintptr_t)p.mipPx[n] & 15)) break;
    }
    return n;
}

bool makeResident(GsTex* t, const Pending& p, bool scratch) {
    if (t->convDirty) {
        if (!scratch) chunkMeshFree(t->conv);
        if (!convert(t, p, scratch ? frameAlloc : heapAlloc)) return false;
        if (t->psm == GS_PSM_8 || t->psm == GS_PSM_4) {
            if (!t->clut) t->clut = scratch ? (unsigned int*)arenaAlloc(1024) : (unsigned int*)memalign(64, 1024);
            if (t->clut) buildClut(t, p, t->clut);
        }
        t->convDirty = false;
        t->dirty = true;
    }
    if (t->gen == s_vramGen && !t->dirty && !scratch && usableMips(t, p) > t->mipN) t->dirty = true;
    if (t->gen == s_vramGen && !t->dirty) {
        if (t->bands == 0) return true;
        if (t->bands <= GsTex::BANDS) {
            const int rowBytes = p.w * (t->psm == GS_PSM_32 ? 4 : 2);
            for (int k = 0; k < t->bands; k++) {
                const int y0 = (int)(t->bandLo[k] / rowBytes);
                int y1 = (int)((t->bandHi[k] + rowBytes - 1) / rowBytes);
                if (y1 > p.h) y1 = p.h;
                s_diag.upBand++;
                if (y1 > y0)
                    upload((const unsigned char*)p.px + (size_t)y0 * rowBytes, (y1 - y0) * rowBytes,
                           t->tbp, t->tbw, t->psm, p.w, y1 - y0, y0);
            }
            adBegin();
            ad(GS_REG_TEXFLUSH, 0);
            adEnd();
            t->bands = 0;
            return true;
        }
        t->dirty = true;
    }
    {
        const int why = scratch ? 1 : t->dirty ? 2 : 3;
        if (why == 1) s_diag.upScratch++; else if (why == 2) s_diag.upConv++; else s_diag.upEvict++;
        if (p.w * p.h >= s_diag.bigW * s_diag.bigH) { s_diag.bigW = p.w; s_diag.bigH = p.h; s_diag.bigFmt = p.fmt * 10 + (p.swizzled ? 1 : 0); s_diag.bigWhy = why; }
    }
    t->bands = 0;
    t->tw = log2ceil(p.w); t->th = log2ceil(p.h);
    t->tbw = (t->psm == GS_PSM_8 || t->psm == GS_PSM_4) ? ((p.w + 127) / 128) * 2 : (p.w + 63) / 64;
    if (t->tbw < 1) t->tbw = 1;
    const bool hasClut = t->psm == GS_PSM_8 || t->psm == GS_PSM_4;

    t->mipN = scratch ? 0 : usableMips(t, p);
    const int basePages = texPages(t->psm, t->tbw, p.h);
    int mipPages[3] = { 0, 0, 0 };
    for (int k = 0; k < t->mipN; k++) {
        t->mtbw[k] = ((p.w >> (k + 1)) + 63) / 64;
        mipPages[k] = texPages(GS_PSM_32, t->mtbw[k], p.h >> (k + 1));
    }
    t->pages = basePages + mipPages[0] + mipPages[1] + mipPages[2] + (hasClut ? 1 : 0);
    const int at = vramAlloc(t->pages);
    if (at < 0) return false;
    t->tbp = at * 32;
    for (int k = 0, pg = at + basePages; k < t->mipN; pg += mipPages[k], k++) {
        t->mtbp[k] = pg * 32;
        upload(p.mipPx[k], (p.w >> (k + 1)) * (p.h >> (k + 1)) * 4, t->mtbp[k], t->mtbw[k], GS_PSM_32,
               p.w >> (k + 1), p.h >> (k + 1));
    }
    t->cbp = hasClut ? (at + t->pages - 1) * 32 : 0;
    const void* data = t->conv ? t->conv : p.px;
    const int outBpt = t->psm == GS_PSM_32 ? 32 : t->psm == GS_PSM_16 ? 16 : t->psm == GS_PSM_8 ? 8 : 4;
    upload(data, p.w * p.h * outBpt / 8, t->tbp, t->tbw, t->psm, p.w, p.h);
    if (hasClut && t->clut) {
        if (t->psm == GS_PSM_8) upload(t->clut, 1024, t->cbp, 1, GS_PSM_32, 16, 16);
        else upload(t->clut, 64, t->cbp, 1, GS_PSM_32, 8, 2);
    }
    adBegin();
    ad(GS_REG_TEXFLUSH, 0);
    adEnd();
    s_sent.tex0 = ~0ull;
    t->gen = s_vramGen;
    t->dirty = false;
    return true;
}

GsTex* bindTexture() {
    if (!s_tex.px || s_tex.w <= 0 || s_tex.h <= 0 || s_tex.w > 1024 || s_tex.h > 1024) { s_diag.bindFail++; return 0; }
    if (s_tex.fmt == TEX_FMT_T16 || s_tex.fmt == TEX_FMT_T32) return 0;
    GsTex* t = 0;
    if (inArena(s_tex.px)) {
        t = &s_scratch;
        t->clut = 0; t->conv = 0; t->convDirty = true; t->gen = 0; t->lumAlpha = s_lumAlpha;
        return makeResident(t, s_tex, true) ? t : 0;
    }
    const unsigned int ph = palHash();
    for (GsTex* e : s_texCache)
        if (e->px == s_tex.px && e->fmt == s_tex.fmt && e->w == s_tex.w && e->h == s_tex.h && e->palHash == ph &&
            e->lumAlpha == s_lumAlpha) {
            t = e;
            break;
        }
    if (!t) {
        t = new GsTex();
        memset(t, 0, sizeof *t);
        t->px = s_tex.px; t->fmt = s_tex.fmt; t->w = s_tex.w; t->h = s_tex.h; t->palHash = ph; t->lumAlpha = s_lumAlpha;
        t->bytes = (size_t)s_tex.stride * s_tex.h * bitsPerTexel(s_tex.fmt) / 8;
        t->convDirty = true;
        s_texCache.push_back(t);
    }
    return makeResident(t, s_tex, false) ? t : 0;
}

std::vector<void*> s_deferred;
void dropTexture(size_t i) {
    GsTex* t = s_texCache[i];

    if (t->conv) s_deferred.push_back(t->conv);
    if (t->clut) s_deferred.push_back(t->clut);
    delete t;
    s_texCache[i] = s_texCache.back();
    s_texCache.pop_back();
}

void boxTouched(const unsigned char* p, size_t n);
struct TouchRange { const unsigned char* lo; const unsigned char* hi; };
void boxTouchedRanges(const TouchRange* r, int n);

const int TOUCH_MAX = 256;
const void* s_touchP[TOUCH_MAX];
size_t s_touchN[TOUCH_MAX];
int s_touchCount = 0;
bool s_touchOverflow = false;
SysSema s_touchLock = -1;

void applyTouched() {
    if (s_touchLock < 0) return;
    if (!s_touchCount && !s_touchOverflow) return;
    sysSemaWait(s_touchLock);
    if (s_touchOverflow) {
        for (GsTex* t : s_texCache) t->convDirty = true;
        boxTouched(0, (size_t)-1);
    } else {

        static TouchRange rs[TOUCH_MAX];
        int nr = 0;
        for (int k = 0; k < s_touchCount; k++) {
            const unsigned char* a = (const unsigned char*)s_touchP[k];
            rs[nr].lo = a; rs[nr].hi = a + s_touchN[k]; nr++;
        }
        std::sort(rs, rs + nr, [](const TouchRange& x, const TouchRange& y) { return x.lo < y.lo; });
        int m = 0;
        for (int k = 0; k < nr; k++) {
            if (m && rs[k].lo <= rs[m - 1].hi) { if (rs[k].hi > rs[m - 1].hi) rs[m - 1].hi = rs[k].hi; }
            else rs[m++] = rs[k];
        }
        boxTouchedRanges(rs, m);
        for (int k = 0; k < s_touchCount; k++) {
            const unsigned char* a = (const unsigned char*)s_touchP[k];
            for (GsTex* t : s_texCache) {
                const unsigned char* b = (const unsigned char*)t->px;
                if (!(a < b + t->bytes && b < a + s_touchN[k])) continue;

                if (!t->conv && !t->convDirty && (t->psm == GS_PSM_32 || t->psm == GS_PSM_16)) {
                    const size_t lo = a > b ? (size_t)(a - b) : 0;
                    size_t hi = (size_t)(a + s_touchN[k] - b);
                    if (hi > t->bytes) hi = t->bytes;
                    if (t->bands > GsTex::BANDS) continue;
                    int j = 0;
                    for (; j < t->bands; j++)
                        if (lo <= t->bandHi[j] && t->bandLo[j] <= hi) {
                            if (lo < t->bandLo[j]) t->bandLo[j] = lo;
                            if (hi > t->bandHi[j]) t->bandHi[j] = hi;
                            break;
                        }
                    if (j == t->bands) {
                        if (t->bands < GsTex::BANDS) { t->bandLo[j] = lo; t->bandHi[j] = hi; }
                        t->bands++;
                    }
                } else t->convDirty = true;
            }
        }
    }
    s_touchCount = 0;
    s_touchOverflow = false;
    sysSemaSignal(s_touchLock);
}

int s_vsyncSema = -1;
volatile unsigned int s_vblanks = 0;
unsigned int s_presentedAt = 0;
int vsyncHandler(int) {
    s_vblanks++;
    iSignalSema(s_vsyncSema);
    ExitHandler();
    return 0;
}
void waitVsync() {
    if (s_vsyncSema < 0) { graph_wait_vsync(); return; }
    while (PollSema(s_vsyncSema) >= 0) {}
    WaitSema(s_vsyncSema);

    while (g_fpsCap30 && s_vblanks - s_presentedAt < 2) WaitSema(s_vsyncSema);
    s_presentedAt = s_vblanks;
}

const int LATE_MARGIN_US = 6000;
unsigned int s_workFrom = 0;
int s_workWorst = 40000, s_lateHold = 60;
unsigned int s_lateUs = 0, s_lateMiss = 0;
void lateStart(unsigned int drawn, unsigned int refreshes) {

    static const bool pal = graph_get_region() == GRAPH_MODE_PAL;
    const int refreshUs = !s_prog && pal ? 20000 : 16683;
    const int slot = refreshUs * (g_fpsCap30 ? 2 : 1);
    int work = s_workFrom ? (int)(drawn - s_workFrom) : slot;
    if (work > slot || work < 0) work = slot;

    s_workWorst = work > s_workWorst ? work : s_workWorst - (s_workWorst - work) / 64;
    if (s_lateUs && refreshes > (g_fpsCap30 ? 2u : 1u)) { s_lateHold = 60; s_lateMiss++; }
    s_lateUs = 0;
    if (s_lateHold > 0) s_lateHold--;
    else {
        const int spare = slot - s_workWorst - LATE_MARGIN_US;
        if (spare > 1000) { s_lateUs = (unsigned int)spare; sysSleepUs(s_lateUs); }
    }
    s_workFrom = sysTimeUs();
}

u64 zbufReg(bool write) { return GS_SET_ZBUF(PAGE_Z, GS_ZBUF_16S, write ? 0 : 1); }
u64 frameReg(u64 mask) { return GS_SET_FRAME(s_drawBuf ? PAGE_FB1 : PAGE_FB0, FRAME_W / 64, GS_PSM_16S, mask); }
u64 scissorReg() {

    if (s_scissor[0] <= 0 && s_scissor[1] <= 0 && s_scissor[2] >= SW && s_scissor[3] >= SH)
        return GS_SET_SCISSOR(VIEW_X, VIEW_X + FBW - 1, VIEW_Y, VIEW_Y + FBH - 1);
    int x0 = (int)uiX((float)s_scissor[0]), x1 = (int)uiX((float)s_scissor[2]) - 1;
    int y0 = (int)uiY((float)s_scissor[1]), y1 = (int)uiY((float)s_scissor[3]) - 1;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > FBW - 1) x1 = FBW - 1;
    if (y1 > FBH - 1) y1 = FBH - 1;
    if (x1 < x0) x1 = x0;
    if (y1 < y0) y1 = y0;
    return GS_SET_SCISSOR(VIEW_X + x0, VIEW_X + x1, VIEW_Y + y0, VIEW_Y + y1);
}

int s_pendReg[16];
u64 s_pendVal[16];
int s_pendN = 0;
void sendIfChanged(int reg, u64* sent, u64 v) {
    if (s_sentValid && *sent == v) return;
    s_pendReg[s_pendN] = reg; s_pendVal[s_pendN] = v; s_pendN++;
    *sent = v;
}

u64 alphaReg() {
    const bool srcFix = s_blendSrc == Renderer::BLEND_FIX, dstFix = s_blendDst == Renderer::BLEND_FIX;
    const unsigned int fs = s_fixSrc & 0xFFFFFF, fd = s_fixDst & 0xFFFFFF;
    if (dstFix && fd == 0xFFFFFF) {
        if (srcFix) {
            if (fs == 0) return GS_SET_ALPHA(2, 2, 2, 1, 0);
            return GS_SET_ALPHA(0, 2, 2, 1, s_to128[fs & 0xFF]);
        }
        if (s_blendSrc == Renderer::BLEND_SRC_ALPHA) return GS_SET_ALPHA(0, 2, 0, 1, 0);
    }
    if (srcFix && dstFix && fs == 0xFFFFFF && fd == 0) return GS_SET_ALPHA(0, 2, 2, 2, 0x80);
    if (s_lumAlpha == 3) return GS_SET_ALPHA(2, 1, 0, 1, 0);
    if (s_lumAlpha == 2) return GS_SET_ALPHA(1, 2, 0, 2, 0);
    if (s_lumAlpha) return GS_SET_ALPHA(1, 2, 0, 1, 0);
    return GS_SET_ALPHA(0, 1, 0, 1, 0);
}

bool vuState();
void applyState(GsTex* tex, bool through) {
    s_pendN = 0;
    static const int kAtst[8] = { 0, 1, 4, 7, 2, 3, 6, 5 };
    const int ref = s_alphaRef < 0 ? 0 : s_alphaRef > 255 ? 255 : s_alphaRef;
    const int zt = !s_depthTest ? 1 : (s_depthFunc == Renderer::CMP_ALWAYS ? 1 : s_depthFunc == Renderer::CMP_NEVER ? 0
                                       : s_depthFunc == Renderer::CMP_GREATER ? 3 : 2);
    sendIfChanged(GS_REG_TEST, &s_sent.test,
                  GS_SET_TEST(s_alphaTest && s_alphaMask != 1 ? 1 : 0, kAtst[s_alphaFunc & 7], s_to128[ref], 0,
                              s_alphaMask == 2 ? 1 : 0, 1, 1, zt));
    sendIfChanged(GS_REG_ZBUF, &s_sent.zbuf, zbufReg(s_depthTest && s_depthWrite && s_alphaMask != 1 && s_alphaMask != 4));
    sendIfChanged(GS_REG_FRAME, &s_sent.frame, frameReg((s_alphaMask == 1 || s_alphaMask == 4) ? 0x7FFFFFFFu : s_alphaMask == 3 ? 0xFFFFFF00u : 0));
    sendIfChanged(GS_REG_SCISSOR, &s_sent.scissor, scissorReg());
    if (s_blend) sendIfChanged(GS_REG_ALPHA, &s_sent.alpha, alphaReg());
    if (s_fog && !through)
        sendIfChanged(GS_REG_FOGCOL, &s_sent.fogcol, GS_SET_FOGCOL(s_fogColour & 0xFF, (s_fogColour >> 8) & 0xFF, (s_fogColour >> 16) & 0xFF));
    sendIfChanged(GS_REG_DTHE, &s_sent.dthe, GS_SET_DTHE(0));
    if (tex) {

        const bool decal = s_lumAlpha || s_alphaMask == 1 || s_alphaMask == 4 || s_texFunc == Renderer::TEXFUNC_REPLACE;
        const int tcc = (s_lumAlpha || s_texAlpha) ? 1 : 0;
        const bool clut = tex->psm == GS_PSM_8 || tex->psm == GS_PSM_4;
        sendIfChanged(GS_REG_TEX0, &s_sent.tex0,
                      GS_SET_TEX0(tex->tbp, tex->tbw, tex->psm, tex->tw, tex->th, tcc, s_alphaMask == 3 ? 3 : decal ? 1 : 0,
                                  clut ? tex->cbp : 0, 0, 0, 0, clut ? 1 : 0));
        const int f = s_linear ? 1 : 0;
        if (tex->mipN && s_tex.levels > 0) {
            static const int kMmin[8] = { 0, 1, 0, 0, 2, 4, 3, 5 };
            sendIfChanged(GS_REG_MIPTBP1, &s_sent.miptbp1,
                          GS_SET_MIPTBP1(tex->mtbp[0], tex->mtbw[0], tex->mtbp[1], tex->mtbw[1], tex->mtbp[2], tex->mtbw[2]));
            sendIfChanged(GS_REG_TEX1, &s_sent.tex1,
                          GS_SET_TEX1(s_lodConst ? 1 : 0, tex->mipN, f, kMmin[s_minFilter & 7], 0, 0, s_lodK & 0xFFF));
        } else sendIfChanged(GS_REG_TEX1, &s_sent.tex1, GS_SET_TEX1(1, 0, f, f, 0, 0, 0));
        sendIfChanged(GS_REG_CLAMP, &s_sent.clamp, GS_SET_CLAMP(s_clamp ? 1 : 0, s_clamp ? 1 : 0, 0, 0, 0, 0));
    }
    s_sentValid = true;
    if (!s_pendN || vuState()) return;
    adBegin();
    for (int i = 0; i < s_pendN; i++) ad(s_pendReg[i], s_pendVal[i]);
    adEnd();
}

struct DrawVertex16 { short u, v; unsigned short color; signed char nx, ny, nz, npad; short x, y, z; };
static_assert(sizeof(DrawVertex16) == 16, "the chunk vertex is 16 bytes");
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

struct VPCT  { float u, v; unsigned int c; float x, y, z; };
struct VPC   { unsigned int c; float x, y, z; };
struct VPT   { float u, v; float x, y, z; };
struct VNEAR { short u, v; unsigned int c; signed char nx, ny, nz, pad; float x, y, z; };
struct VPCTN { float u, v; unsigned int c; signed char nx, ny, nz, pad; float x, y, z; };
static_assert(sizeof(VPCT) == 24 && sizeof(VPC) == 16 && sizeof(VPT) == 20 && sizeof(VNEAR) == 24 && sizeof(VPCTN) == 28,
              "the GE layouts of those vertex types");
bool decodeFast(const void* data, int count, int vt) {
    const int base = vt & ~(1 << 23);
    s_verts.resize(count);
    Vtx* o = s_verts.data();
    switch (base) {
        case Renderer::VERTEX_TYPE_PCT: {
            const VPCT* v = (const VPCT*)data;
            for (int i = 0; i < count; i++, o++, v++) {
                o->u = v->u; o->v = v->v; o->c = v->c; o->nx = 0; o->ny = 0; o->nz = 1; o->x = v->x; o->y = v->y; o->z = v->z;
            }
            return true;
        }
        case Renderer::VERTEX_TYPE_PC: {
            const VPC* v = (const VPC*)data;
            for (int i = 0; i < count; i++, o++, v++) {
                o->u = 0; o->v = 0; o->c = v->c; o->nx = 0; o->ny = 0; o->nz = 1; o->x = v->x; o->y = v->y; o->z = v->z;
            }
            return true;
        }
        case Renderer::VERTEX_TYPE_PT: {
            const VPT* v = (const VPT*)data;
            const unsigned int c = s_colour;
            for (int i = 0; i < count; i++, o++, v++) {
                o->u = v->u; o->v = v->v; o->c = c; o->nx = 0; o->ny = 0; o->nz = 1; o->x = v->x; o->y = v->y; o->z = v->z;
            }
            return true;
        }
        case Renderer::VERTEX_TYPE_NEAR_PATCH: {
            if (vt & (1 << 23)) return false;
            const VNEAR* v = (const VNEAR*)data;
            for (int i = 0; i < count; i++, o++, v++) {
                o->u = (float)(unsigned short)v->u * (1.0f / 32768.0f); o->v = (float)(unsigned short)v->v * (1.0f / 32768.0f);
                o->c = v->c;
                o->nx = v->nx * (1.0f / 128.0f); o->ny = v->ny * (1.0f / 128.0f); o->nz = v->nz * (1.0f / 128.0f);
                o->x = v->x; o->y = v->y; o->z = v->z;
            }
            return true;
        }
        case Renderer::VERTEX_TYPE_PCTN: {
            const VPCTN* v = (const VPCTN*)data;
            for (int i = 0; i < count; i++, o++, v++) {
                o->u = v->u; o->v = v->v; o->c = v->c;
                o->nx = v->nx * (1.0f / 128.0f); o->ny = v->ny * (1.0f / 128.0f); o->nz = v->nz * (1.0f / 128.0f);
                o->x = v->x; o->y = v->y; o->z = v->z;
            }
            return true;
        }
        default: return false;
    }
}

void decode(const void* data, int count, int vt) {
    if (decodeFast(data, count, vt)) return;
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
}

struct CV { float x, y, z, w, s, t, q, r, g, b, a, f; };
std::vector<CV> s_cv;

struct DrawMode { bool tex, through, fog, decal, texAlpha; float sScale, tScale; } s_dm;

inline unsigned char clampByte(float v) { return v <= 0 ? 0 : v >= 255 ? 255 : (unsigned char)(v + 0.5f); }

u64 rgbaq(const CV& v, float q) {
    unsigned char r = clampByte(v.r), g = clampByte(v.g), b = clampByte(v.b), a = clampByte(v.a);
    if (s_dm.tex && !s_dm.decal) { r = s_to128[r]; g = s_to128[g]; b = s_to128[b]; }
    a = (s_dm.tex && !s_dm.decal && s_dm.texAlpha) ? s_to64[a] : s_to128[a];
    union { float f; unsigned int u; } qq;
    qq.f = q;
    return GS_SET_RGBAQ(r, g, b, a, qq.u);
}
inline u64 xyzf(float fx, float fy, float z, unsigned char fog) {

    int x = (int)((fx + OFS_X) * 16.0f) - 8, y = (int)((fy + OFS_Y) * 16.0f) - 8;
    if (x < 0) x = 0; else if (x > 0xFFFF) x = 0xFFFF;
    if (y < 0) y = 0; else if (y > 0xFFFF) y = 0xFFFF;
    int iz = (int)z;
    if (iz < 0) iz = 0; else if (iz > 0xFFFF) iz = 0xFFFF;
    return GS_SET_XYZF(x, y, iz, fog);
}
inline u64 stReg(float s, float t) {
    union { float f; unsigned int u; } a, b;
    a.f = s; b.f = t;
    return GS_SET_ST(a.u, b.u);
}

struct SV { float x, y, z; float inv; const CV* v; };

void project(const CV& v, SV& o) {
    o.inv = 1.0f / v.w;
    if (s_uiSpace) {
        o.x = uiX((0.5f + 0.5f * v.x * o.inv) * SW);
        o.y = uiY((0.5f - 0.5f * v.y * o.inv) * SH);
    } else {
        o.x = (0.5f + 0.5f * v.x * o.inv * s_aspectK) * FBW;
        o.y = (0.5f - 0.5f * v.y * o.inv) * FBH;
    }
    o.z = 30000.0f - 20000.0f * v.z * o.inv + s_depthBias;
    o.v = &v;
}

void emitVertex(const SV& p) {
    const CV& v = *p.v;
    const unsigned char fog = s_dm.fog ? clampByte(v.f * 255.0f) : 0xFF;
    if (s_dm.tex) {
        s_cur[0] = rgbaq(v, v.q * p.inv);
        s_cur[1] = stReg(v.s * s_dm.sScale * p.inv, v.t * s_dm.tScale * p.inv);
        s_cur[2] = xyzf(p.x, p.y, p.z, fog);
        s_cur += 3;
    } else {
        s_cur[0] = rgbaq(v, 1.0f);
        s_cur[1] = xyzf(p.x, p.y, p.z, fog);
        s_cur += 2;
    }
    s_regNloop++;
}

const float GUARD = 3.0f;
inline float planeDist(const CV& v, int p) {
    switch (p) {
        case 0: return v.z + v.w;
        case 1: return GUARD * v.w - v.x;
        case 2: return GUARD * v.w + v.x;
        case 3: return GUARD * v.w - v.y;
        default: return GUARD * v.w + v.y;
    }
}
CV lerpCV(const CV& a, const CV& b, float t) {
    CV o;
    const float* pa = &a.x; const float* pb = &b.x; float* po = &o.x;
    for (int i = 0; i < 12; i++) po[i] = pa[i] + (pb[i] - pa[i]) * t;
    return o;
}
int outcode(const CV& v) {
    int c = 0;
    for (int p = 0; p < 5; p++) if (planeDist(v, p) < 0) c |= 1 << p;
    return c;
}

bool offscreen(const CV& a, const CV& b, const CV& c) {
    if (a.x > a.w && b.x > b.w && c.x > c.w) return true;
    if (a.x < -a.w && b.x < -b.w && c.x < -c.w) return true;
    if (a.y > a.w && b.y > b.w && c.y > c.w) return true;
    if (a.y < -a.w && b.y < -b.w && c.y < -c.w) return true;
    if (a.z > a.w && b.z > b.w && c.z > c.w) return true;
    return false;
}

CV s_poly[2][16];

bool culled(const SV& a, const SV& b, const SV& c) {
    if (!s_cull) return false;
    const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
    return s_ccw ? area > 0 : area < 0;
}

void emitTriangle(const CV& a, const CV& b, const CV& c) {
    VtDiag* dd = vtd();
    dd->in++;
    if (offscreen(a, b, c)) { dd->off++; return; }
    const int oc = outcode(a) | outcode(b) | outcode(c);
    if (!oc) {
        SV p[3];
        project(a, p[0]); project(b, p[1]); project(c, p[2]);
        if (culled(p[0], p[1], p[2])) { dd->cull++; return; }
        dd->emit++;
        regsRoom(3);
        emitVertex(p[0]); emitVertex(p[1]); emitVertex(p[2]);
        s_diag.tris++;
        return;
    }
    if (outcode(a) & outcode(b) & outcode(c)) { dd->out++; return; }
    int n = 3, in = 0;
    s_poly[0][0] = a; s_poly[0][1] = b; s_poly[0][2] = c;
    for (int pl = 0; pl < 5 && n >= 3; pl++) {
        if (!(oc & (1 << pl))) continue;
        CV* src = s_poly[in]; CV* dst = s_poly[in ^ 1];
        int m = 0;
        for (int i = 0; i < n && m < 14; i++) {
            const CV& p = src[i];
            const CV& q = src[(i + 1) % n];
            const float dp = planeDist(p, pl), dq = planeDist(q, pl);
            if (dp >= 0) dst[m++] = p;
            if ((dp >= 0) != (dq >= 0)) dst[m++] = lerpCV(p, q, dp / (dp - dq));
        }
        n = m;
        in ^= 1;
    }
    if (n < 3) return;
    SV p[16];
    for (int i = 0; i < n; i++) project(s_poly[in][i], p[i]);
    if (culled(p[0], p[1], p[2])) { dd->cull++; return; }
    dd->emit++;
    regsRoom((n - 2) * 3);
    for (int i = 1; i + 1 < n; i++) { emitVertex(p[0]); emitVertex(p[i]); emitVertex(p[i + 1]); }
}

void emitLine(const CV& a, const CV& b) {
    CV pa = a, pb = b;
    const float da = planeDist(a, 0), db = planeDist(b, 0);
    if (da < 0 && db < 0) return;
    if (da < 0) pa = lerpCV(a, b, da / (da - db));
    if (db < 0) pb = lerpCV(a, b, da / (da - db));
    SV p[2];
    project(pa, p[0]); project(pb, p[1]);
    regsRoom(2);
    emitVertex(p[0]); emitVertex(p[1]);
}

struct AttrCtx { float mv[16]; const float* model; float L[4][3]; const float* LC[4]; int nl; float fogSpan; } s_ac;
std::vector<unsigned char> s_attrDone;

void transform3D() {
    float mvp[16];
    s_ac.model = top(Renderer::MATRIX_MODE_MODEL);
    mul(s_ac.mv, top(Renderer::MATRIX_MODE_VIEW), s_ac.model);
    mul(mvp, top(Renderer::MATRIX_MODE_PROJECTION), s_ac.mv);
    const size_t n = s_verts.size();
    s_cv.resize(n);
    s_attrDone.assign(n, 0);
    s_ac.nl = 0;
    if (s_lighting)
        for (int i = 0; i < 4; i++)
            if (s_light[i]) {
                const float* d = s_lightDir[i];
                const float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
                const float k = l > 0 ? 1.0f / l : 0;
                s_ac.L[s_ac.nl][0] = d[0] * k; s_ac.L[s_ac.nl][1] = d[1] * k; s_ac.L[s_ac.nl][2] = d[2] * k;
                s_ac.LC[s_ac.nl] = s_lightCol[i];
                s_ac.nl++;
            }
    s_ac.fogSpan = s_fogFar - s_fogNear;
    for (size_t i = 0; i < n; i++) {
        const Vtx& v = s_verts[i];
        CV& o = s_cv[i];
        o.x = mvp[0] * v.x + mvp[4] * v.y + mvp[8] * v.z + mvp[12];
        o.y = mvp[1] * v.x + mvp[5] * v.y + mvp[9] * v.z + mvp[13];
        o.z = mvp[2] * v.x + mvp[6] * v.y + mvp[10] * v.z + mvp[14];
        o.w = mvp[3] * v.x + mvp[7] * v.y + mvp[11] * v.z + mvp[15];
    }
}

void vertexAttrs(size_t i) {
    if (s_attrDone[i]) return;
    s_attrDone[i] = 1;
    const Vtx& v = s_verts[i];
    CV& o = s_cv[i];
    const float* model = s_ac.model;
    float r = (float)(v.c & 0xFF), g = (float)((v.c >> 8) & 0xFF), b = (float)((v.c >> 16) & 0xFF);
    o.a = (float)(v.c >> 24);
    if (s_ac.nl) {

        float nx = model[0] * v.nx + model[4] * v.ny + model[8] * v.nz;
        float ny = model[1] * v.nx + model[5] * v.ny + model[9] * v.nz;
        float nz = model[2] * v.nx + model[6] * v.ny + model[10] * v.nz;
        const float ln = sqrtf(nx * nx + ny * ny + nz * nz);
        if (ln > 0) { const float k = 1.0f / ln; nx *= k; ny *= k; nz *= k; }
        float lr = s_ambient[0], lg = s_ambient[1], lb = s_ambient[2];
        for (int k = 0; k < s_ac.nl; k++) {
            float d = nx * s_ac.L[k][0] + ny * s_ac.L[k][1] + nz * s_ac.L[k][2];
            if (d > 0) {
                const float* c = s_ac.LC[k];
                lr += c[0] * d; lg += c[1] * d; lb += c[2] * d;
            }
        }
        r *= lr > 1 ? 1 : lr; g *= lg > 1 ? 1 : lg; b *= lb > 1 ? 1 : lb;
    }
    o.r = r; o.g = g; o.b = b;
    if (s_dm.fog) {
        const float* mv = s_ac.mv;
        const float ez = mv[2] * v.x + mv[6] * v.y + mv[10] * v.z + mv[14];
        float f = s_ac.fogSpan != 0 ? (s_fogFar - (-ez)) / s_ac.fogSpan : 1.0f;
        o.f = f < 0 ? 0 : f > 1 ? 1 : f;
    } else o.f = 1;
    if (s_texProj == Renderer::TEXPROJ_NONE) {
        o.s = v.u * s_texScale[0] + s_texOffset[0];
        o.t = v.v * s_texScale[1] + s_texOffset[1];
        o.q = 1;
    } else {

        const float in[4] = { s_texProj == Renderer::TEXPROJ_POSITION ? v.x : v.u,
                              s_texProj == Renderer::TEXPROJ_POSITION ? v.y : v.v,
                              s_texProj == Renderer::TEXPROJ_POSITION ? v.z : 0.0f, 1.0f };
        const float* m = s_texMatrix;
        o.s = m[0] * in[0] + m[4] * in[1] + m[8] * in[2] + m[12];
        o.t = m[1] * in[0] + m[5] * in[1] + m[9] * in[2] + m[13];
        o.q = m[2] * in[0] + m[6] * in[1] + m[10] * in[2] + m[14];
    }
}

void emitTri(size_t a, size_t b, size_t c) {
    const CV &A = s_cv[a], &B = s_cv[b], &C = s_cv[c];
    if (offscreen(A, B, C)) { VtDiag* dd = vtd(); dd->in++; dd->off++; return; }
    vertexAttrs(a); vertexAttrs(b); vertexAttrs(c);
    emitTriangle(A, B, C);
}

void transformThrough() {
    const size_t n = s_verts.size();
    s_cv.resize(n);
    for (size_t i = 0; i < n; i++) {
        const Vtx& v = s_verts[i];
        CV& o = s_cv[i];
        if (s_uiFill) {
            const float kx = (float)FBW / SW, ky = (float)FBH / SH, k = kx > ky ? kx : ky;
            o.x = FBW * 0.5f + (v.x - SW * 0.5f) * k; o.y = FBH * 0.5f + (v.y - SH * 0.5f) * k;
        } else { o.x = uiX(v.x); o.y = uiY(v.y); }
        o.z = v.z; o.w = 1;
        o.s = v.u; o.t = v.v; o.q = 1;
        o.r = (float)(v.c & 0xFF); o.g = (float)((v.c >> 8) & 0xFF); o.b = (float)((v.c >> 16) & 0xFF);
        o.a = (float)(v.c >> 24);
        o.f = 1;
    }
}

void emitThroughVertex(const CV& v, bool uvMode) {
    s_cur[0] = rgbaq(v, 1.0f);
    int k = 1;
    if (s_dm.tex) {
        if (uvMode) {
            int u = (int)(v.s * 16.0f), w = (int)(v.t * 16.0f);
            if (u < 0) u = 0;
            if (w < 0) w = 0;
            s_cur[k++] = GS_SET_UV(u, w);
        } else s_cur[k++] = stReg(v.s * s_dm.sScale, v.t * s_dm.tScale);
    }
    s_cur[k++] = xyzf(v.x, v.y, v.z, 0xFF);
    s_cur += k;
    s_regNloop++;
}

#ifndef PS2_DIAG
#define PS2_DIAG 0
#endif
static inline unsigned long long diagUs() {
#if PS2_DIAG
    return sysTimeUs64();
#else
    return 0;
#endif
}
const int VU_BATCH = 60;
const int VU_CONST_QW = 15;
const int VIFQ = 32768;
u64* s_vbuf = 0;
u64* s_vcur = 0;
u64* s_vcnt = 0;
bool s_vuOpen = false;

struct TimeDiag { unsigned long long vu, eeChunk, other, sync, frame, endWait, vuClass, vuSplit, vuState, vuEmit, gsDrain; } s_td;
unsigned long long s_tFrameStart = 0;
struct VuDiag { int splitEeTris, draws, verts, batches, eeChunks, culled, phases, gifSpinMax, vifSpinMax, gifTimeouts, vifTimeouts;
                unsigned int gifStat, vifStat; } s_vud;

void vOpenCnt() { s_vcnt = s_vcur; s_vcur += 2; }
void vCloseCnt() {
    const int qwc = (int)(s_vcur - s_vcnt) / 2 - 1;
    if (qwc == 0) s_vcur = s_vcnt;
    else { s_vcnt[0] = DMATAG(qwc, 0, DMA_TAG_CNT, 0, 0, 0); s_vcnt[1] = 0; }
}
void vCodes(unsigned int a, unsigned int b, unsigned int c, unsigned int d) {
    unsigned int* w = (unsigned int*)s_vcur;
    w[0] = a; w[1] = b; w[2] = c; w[3] = d;
    s_vcur += 2;
}
inline unsigned int vUnpack(int addr, int num, int vn, int vl, bool tops, bool usn) {
    return VIF_CODE(UNPACK_IMDT(addr, usn ? 1 : 0, tops ? 1 : 0), num & 0xFF, VIF_CMD_UNPACK(0, vn, vl), 0);
}
int vUsedQw() { return (int)(s_vcur - s_vbuf) / 2; }

void waitGifIdle() {
    volatile unsigned int* st = (volatile unsigned int*)0x10003020;
    int i = 0;
    for (; i < 2000000 && (*st & 0x1F000E00u); i++) {}
    if (i > s_vud.gifSpinMax) s_vud.gifSpinMax = i;
    if (i >= 2000000) { s_vud.gifTimeouts++; s_vud.gifStat = *st; }
}
void waitVif1Idle() {
    volatile unsigned int* st = (volatile unsigned int*)0x10003C00;
    int i = 0;
    for (; i < 2000000 && (*st & 0x1F000003u); i++) {}
    if (i > s_vud.vifSpinMax) s_vud.vifSpinMax = i;
    if (i >= 2000000) { s_vud.vifTimeouts++; s_vud.vifStat = *st; }
}

void vuPhaseOpen() {
    if (s_vuOpen) return;
    pktSend(true);
    waitGifIdle();
    s_vcur = s_vbuf;
    vOpenCnt();

    vCodes(VIF_CODE(STCYCL_IMDT(1, 1), 0, VIF_CMD_STCYCL, 0), VIF_CODE(BASE_IMDT(16), 0, VIF_CMD_BASE, 0),
           VIF_CODE(OFFSET_IMDT(430), 0, VIF_CMD_OFFSET, 0), 0);
    s_vuOpen = true;
    s_vud.phases++;
}

void vuPhaseClose() {
    if (!s_vuOpen) return;
    const unsigned long long t0 = diagUs();
    s_vuOpen = false;

    vCodes(0, 0, 0, vUnpack(0, 2, 3, 0, true, false));
    s_vcur[0] = GIF_SET_TAG(1, 1, 0, 0, 0, 1); s_vcur[1] = GIF_REG_AD;
    s_vcur[2] = 1; s_vcur[3] = GS_REG_FINISH;
    s_vcur += 4;
    const int kickAt = (int)((const unsigned char*)&ps2ChunkVu1_Kick - (const unsigned char*)&ps2ChunkVu1_CodeStart) / 8;
    vCodes(0, 0, 0, VIF_CODE(MSCAL_IMDT(kickAt), 0, VIF_CMD_MSCAL, 0));
    vCodes(0, 0, 0, VIF_CODE(0, 0, VIF_CMD_FLUSH, 0));
    vCloseCnt();
    s_vcur[0] = DMATAG(0, 0, DMA_TAG_END, 0, 0, 0); s_vcur[1] = 0; s_vcur += 2;
    FlushCache(0);
    volatile u64* csr = (volatile u64*)0x12001000;
    *csr = 2;
    dma_channel_send_chain(DMA_CHANNEL_VIF1, s_vbuf, 0, 0, 0);
    dma_channel_wait(DMA_CHANNEL_VIF1, 0);
    int spins = 0;
    while (!(*csr & 2) && spins < 20000000) spins++;
    if (spins > s_vud.gifSpinMax) s_vud.gifSpinMax = spins;
    if (spins >= 20000000) s_vud.gifTimeouts++;
    *csr = 2;
    s_td.sync += diagUs() - t0;
}

bool vuState() {
    if (!s_vuOpen || vUsedQw() + s_pendN + 16 > VIFQ) return false;
    vCodes(0, 0, 0, vUnpack(0, 1 + s_pendN, 3, 0, true, false));
    s_vcur[0] = GIF_SET_TAG(s_pendN, 1, 0, 0, 0, 1); s_vcur[1] = GIF_REG_AD;
    s_vcur += 2;
    for (int i = 0; i < s_pendN; i++) { s_vcur[0] = s_pendVal[i]; s_vcur[1] = (u64)s_pendReg[i]; s_vcur += 2; }
    const int kickAt = (int)((const unsigned char*)&ps2ChunkVu1_Kick - (const unsigned char*)&ps2ChunkVu1_CodeStart) / 8;
    vCodes(VIF_CODE(MSCAL_IMDT(kickAt), 0, VIF_CMD_MSCAL, 0), VIF_CODE(0, 0, VIF_CMD_FLUSH, 0), 0, 0);
    return true;
}

struct SidePlanes { float p[4][4]; };
SidePlanes sidePlanes(const float* mvp, float scale) {
    SidePlanes s;
    for (int c = 0; c < 4; c++) {
        const float x = mvp[c * 4], y = mvp[c * 4 + 1], w = mvp[c * 4 + 3], k = c < 3 ? scale : 1.0f;
        s.p[0][c] = (x - w) * k;  s.p[1][c] = (-x - w) * k;
        s.p[2][c] = (y - w) * k;  s.p[3][c] = (-y - w) * k;
    }
    return s;
}
inline bool sideOutside(const SidePlanes& s, float x0, float y0, float z0, float x1, float y1, float z1,
                        float x2, float y2, float z2) {
    for (int k = 0; k < 4; k++) {
        const float* p = s.p[k];
        if (p[0] * x0 + p[1] * y0 + p[2] * z0 + p[3] > 0 && p[0] * x1 + p[1] * y1 + p[2] * z1 + p[3] > 0 &&
            p[0] * x2 + p[1] * y2 + p[2] * z2 + p[3] > 0)
            return true;
    }
    return false;
}

std::vector<DrawVertex16> s_eeSplit;
std::vector<int> s_runFirst, s_runCount;

const int GROUP_RUN = 8;
struct GroupBoxes { int count; unsigned int used; std::vector<short> b; };
std::unordered_map<const void*, GroupBoxes> s_groupBoxes;
const GroupBoxes& groupBoxes(const DrawVertex16* v, int count) {
    GroupBoxes& g = s_groupBoxes[v];
    g.used = s_frameId;
    if (g.count == count && !g.b.empty()) return g;
    g.count = count;
    const int groups = (count + VU_BATCH - 1) / VU_BATCH;
    g.b.resize((groups + (groups + GROUP_RUN - 1) / GROUP_RUN) * 6);
    for (int k = 0; k < groups; k++) {
        short* b = &g.b[k * 6];
        b[0] = b[3] = v[k * VU_BATCH].x; b[1] = b[4] = v[k * VU_BATCH].y; b[2] = b[5] = v[k * VU_BATCH].z;
        const int end = (k + 1) * VU_BATCH < count ? (k + 1) * VU_BATCH : count;
        for (int i = k * VU_BATCH + 1; i < end; i++) {
            const DrawVertex16& q = v[i];
            if (q.x < b[0]) b[0] = q.x;
            if (q.x > b[3]) b[3] = q.x;
            if (q.y < b[1]) b[1] = q.y;
            if (q.y > b[4]) b[4] = q.y;
            if (q.z < b[2]) b[2] = q.z;
            if (q.z > b[5]) b[5] = q.z;
        }
        short* run = &g.b[(groups + k / GROUP_RUN) * 6];
        for (int a = 0; a < 3; a++) {
            if (k % GROUP_RUN == 0 || b[a] < run[a]) run[a] = b[a];
            if (k % GROUP_RUN == 0 || b[a + 3] > run[a + 3]) run[a + 3] = b[a + 3];
        }
    }
    return g;
}
bool s_vuBypass = false;
void draw(Renderer::ePrimitiveType prim, int count, const void* data, Renderer::eVertexType vType);

struct DirRuns { int count; unsigned int used; int first[7], n[7]; int pmin[6], pmax[6]; };
std::unordered_map<const void*, DirRuns> s_dirRuns;
bool s_dirCull = true;
const bool kDirCheck = false;
int s_dirSortBytes = 0;
int triClass(const DrawVertex16* v) {
    const int ux = v[1].x - v[0].x, uy = v[1].y - v[0].y, uz = v[1].z - v[0].z;
    const int wx = v[2].x - v[0].x, wy = v[2].y - v[0].y, wz = v[2].z - v[0].z;
    const int nx = uy * wz - uz * wy, ny = uz * wx - ux * wz, nz = ux * wy - uy * wx;
    if (nx && !ny && !nz) return nx > 0 ? 0 : 1;
    if (ny && !nx && !nz) return ny > 0 ? 2 : 3;
    if (nz && !nx && !ny) return nz > 0 ? 4 : 5;
    return 6;
}
const DirRuns* dirRuns(DrawVertex16* v, int count) {
    auto it = s_dirRuns.find(v);
    if (it != s_dirRuns.end() && it->second.count == count) { it->second.used = s_frameId; return &it->second; }
    const int tris = count / 3, bytes = count * 16 + tris;
    if (s_dirSortBytes + bytes > 192 * 1024 || s_arenaUsed + bytes + 64 > ARENA_BYTES / 2) return 0;
    DrawVertex16* tmp = (DrawVertex16*)arenaAlloc(count * 16);
    unsigned char* cls = (unsigned char*)arenaAlloc(tris);
    if (!tmp || !cls) return 0;
    s_dirSortBytes += bytes;
    DirRuns r;
    memset(&r, 0, sizeof r);
    r.count = count; r.used = s_frameId;
    for (int c = 0; c < 6; c++) { r.pmin[c] = 32767; r.pmax[c] = -32768; }
    int cnt[7] = { 0, 0, 0, 0, 0, 0, 0 };
    for (int t = 0; t < tris; t++) {
        const int c = triClass(v + 3 * t);
        cls[t] = (unsigned char)c;
        cnt[c]++;
        if (c < 6) {
            const DrawVertex16& q = v[3 * t];
            const int p = (c >> 1) == 0 ? q.x : (c >> 1) == 1 ? q.y : q.z;
            if (p < r.pmin[c]) r.pmin[c] = p;
            if (p > r.pmax[c]) r.pmax[c] = p;
        }
    }
    int at[7];
    for (int c = 0, off = 0; c < 7; c++) { at[c] = off; r.first[c] = off * 3; r.n[c] = cnt[c] * 3; off += cnt[c]; }
    for (int t = 0; t < tris; t++) memcpy(tmp + 3 * at[cls[t]]++, v + 3 * t, 3 * sizeof(DrawVertex16));
    memcpy(v, tmp, (size_t)tris * 3 * sizeof(DrawVertex16));
    s_groupBoxes.erase(v);
    return &(s_dirRuns[v] = r);
}

int dirClassAt(const DirRuns& r, int i) {
    for (int c = 0; c < 6; c++) if (i < r.first[c] + r.n[c]) return c;
    return 6;
}
std::vector<int> s_dirFirst, s_dirCount;

bool meshEye(const float* mv, float eye[3]) {
    const float* a = mv; const float* b = mv + 4; const float* c = mv + 8; const float* t = mv + 12;
    const float bc[3] = { b[1] * c[2] - b[2] * c[1], b[2] * c[0] - b[0] * c[2], b[0] * c[1] - b[1] * c[0] };
    const float ca[3] = { c[1] * a[2] - c[2] * a[1], c[2] * a[0] - c[0] * a[2], c[0] * a[1] - c[1] * a[0] };
    const float ab[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] };
    const float det = a[0] * bc[0] + a[1] * bc[1] + a[2] * bc[2];
    if (fabsf(det) < 1e-12f) return false;
    const float k = -32768.0f / det;
    eye[0] = k * (bc[0] * t[0] + bc[1] * t[1] + bc[2] * t[2]);
    eye[1] = k * (ca[0] * t[0] + ca[1] * t[1] + ca[2] * t[2]);
    eye[2] = k * (ab[0] * t[0] + ab[1] * t[1] + ab[2] * t[2]);
    return true;
}

bool classBack(const DirRuns& r, int c, const float eye[3]) {
    const float sg = (c & 1) ? -1.0f : 1.0f, e = eye[c >> 1], m = 4.0f;
    const float d0 = sg * (e - (float)r.pmin[c]), d1 = sg * (e - (float)r.pmax[c]);
    return s_ccw ? (d0 < -m && d1 < -m) : (d0 > m && d1 > m);
}

int s_dirBad = 0, s_dirSkipped = 0;
void dirCheck(const DrawVertex16* v, int n, const float* mvp) {
    const float k = 1.0f / 32768.0f, sx = 0.5f * s_aspectK * FBW, sy = -0.5f * FBH;
    for (int i = 0; i + 2 < n; i += 3) {
        float X[3], Y[3];
        bool ok = true;
        for (int j = 0; j < 3; j++) {
            const DrawVertex16& q = v[i + j];
            const float x = q.x * k, y = q.y * k, z = q.z * k;
            const float cx = mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12];
            const float cy = mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13];
            const float cw = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
            if (cw <= 0.0f) { ok = false; break; }
            X[j] = cx / cw * sx; Y[j] = cy / cw * sy;
        }
        if (!ok) continue;
        const float area = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
        if (s_ccw ? area < -0.01f : area > 0.01f) s_dirBad++;
    }
}

const float GUARD_NEAR = 2.0f;
unsigned long long s_tVuStart = 0;
bool vuDraw(Renderer::ePrimitiveType prim, int count, const void* data, Renderer::eVertexType vType) {
    s_tVuStart = diagUs();
    if (!s_vbuf || s_vuBypass || prim != Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST || vType != Renderer::VERTEX_TYPE_CHUNK || count % 3) return false;
    const float* pm = top(Renderer::MATRIX_MODE_PROJECTION);
    if (pm[11] == 0.0f) return false;
    float mv[16], mvp[16];
    const float* model = top(Renderer::MATRIX_MODE_MODEL);
    mul(mv, top(Renderer::MATRIX_MODE_VIEW), model);
    mul(mvp, pm, mv);

    const float lo = -1.0f / 128.0f, hi = 17.0f / 128.0f;
    int outAll = 0x3F;
    bool safe = true;
    for (int i = 0; i < 8; i++) {
        const float x = (i & 1) ? hi : lo, y = (i & 2) ? hi : lo, z = (i & 4) ? hi : lo;
        const float cx = mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12];
        const float cy = mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13];
        const float cz = mvp[2] * x + mvp[6] * y + mvp[10] * z + mvp[14];
        const float cw = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
        int out = 0;
        if (cx > cw) out |= 1;
        if (cx < -cw) out |= 2;
        if (cy > cw) out |= 4;
        if (cy < -cw) out |= 8;
        if (cz > cw) out |= 16;
        if (cz < -cw) out |= 32;
        outAll &= out;

        if (cw < 0.05f || cz + cw < GUARD_NEAR) safe = false;
    }
    unsigned long long tv = diagUs();
    s_td.vuClass += tv - s_tVuStart;
    if (outAll) { s_vud.culled++; return true; }
    const DrawVertex16* src = (const DrawVertex16*)data;
    const DirRuns* dr = (s_cull && !s_blend && !s_alphaTest) ? dirRuns((DrawVertex16*)data, count) : 0;

    s_runFirst.clear(); s_runCount.clear();

    bool back[7] = { false, false, false, false, false, false, false };
    bool anyBack = false;
    float eye[3];
    if (dr && s_dirCull && meshEye(mv, eye))
        for (int c = 0; c < 6; c++)
            if (dr->n[c] && classBack(*dr, c, eye)) {
                back[c] = anyBack = true;
                s_dirSkipped += dr->n[c] / 3;
                if (kDirCheck) dirCheck(src + dr->first[c], dr->n[c], mvp);
            }
    if (safe) { s_runFirst.push_back(0); s_runCount.push_back(count); }
    else {
        const float k = 1.0f / 32768.0f;
        const float A = (mvp[2] + mvp[3]) * k, B = (mvp[6] + mvp[7]) * k, C = (mvp[10] + mvp[11]) * k, D = mvp[14] + mvp[15];
        if ((int)s_eeSplit.size() < count) s_eeSplit.resize(count);
        int ne = 0, runAt = -1;
        const GroupBoxes& gb = groupBoxes(src, count);
        const SidePlanes side = sidePlanes(mvp, k);

        const float gx = 1980.0f / (0.5f * s_aspectK * FBW), gy = 1980.0f / (0.5f * FBH);
        auto inRange = [&](const DrawVertex16& q) {
            const float x = q.x * k, y = q.y * k, z = q.z * k;
            const float w = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
            return fabsf(mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12]) <= gx * w &&
                   fabsf(mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13]) <= gy * w;
        };

        int nearAt[4][3], lastOut = 0;
        for (int k = 0; k < 4; k++)
            for (int a = 0; a < 3; a++) nearAt[k][a] = side.p[k][a] >= 0 ? a : a + 3;
        const int ia = A >= 0 ? 0 : 3, ib = B >= 0 ? 1 : 4, ic = C >= 0 ? 2 : 5;
        const auto outSide = [&](const float* b) {
            for (int n = 0; n < 4; n++) {
                const int k = (lastOut + n) & 3;
                const float* q = side.p[k];
                const int* c = nearAt[k];
                if (q[0] * b[c[0]] + q[1] * b[c[1]] + q[2] * b[c[2]] + q[3] > 0) { lastOut = k; return true; }
            }
            return false;
        };
        const auto endRun = [&](int at) { if (runAt >= 0) { s_runFirst.push_back(runAt); s_runCount.push_back(at - runAt); runAt = -1; } };
        const short* runBox = &gb.b[(count + VU_BATCH - 1) / VU_BATCH * 6];
        for (int g = 0, first = 0; first < count; g++, first += VU_BATCH) {
            if (g % GROUP_RUN == 0) {
                const short* bs = runBox + g / GROUP_RUN * 6;
                const float b[6] = { (float)bs[0], (float)bs[1], (float)bs[2], (float)bs[3], (float)bs[4], (float)bs[5] };
                if (outSide(b) || A * b[3 - ia] + B * b[5 - ib] + C * b[7 - ic] + D < 0.0f) {
                    endRun(first);
                    g += GROUP_RUN - 1; first += (GROUP_RUN - 1) * VU_BATCH;
                    continue;
                }
            }
            const int end = first + VU_BATCH < count ? first + VU_BATCH : count;

            const short* bs = &gb.b[g * 6];
            const float b[6] = { (float)bs[0], (float)bs[1], (float)bs[2], (float)bs[3], (float)bs[4], (float)bs[5] };
            if (outSide(b)) { endRun(first); continue; }
            const float pmin = A * b[ia] + B * b[ib] + C * b[ic] + D;
            const float pmax = A * b[3 - ia] + B * b[5 - ib] + C * b[7 - ic] + D;
            if (pmin >= GUARD_NEAR) { if (runAt < 0) runAt = first; continue; }
            if (pmax < 0.0f) { endRun(first); continue; }
            for (int i = first; i + 2 < end; i += 3) {
                const DrawVertex16* v = src + i;
                const float d0 = A * v[0].x + B * v[0].y + C * v[0].z + D;
                const float d1 = A * v[1].x + B * v[1].y + C * v[1].z + D;
                const float d2 = A * v[2].x + B * v[2].y + C * v[2].z + D;
                const bool f0 = d0 >= 0.0f, f1 = d1 >= 0.0f, f2 = d2 >= 0.0f;
                if (f0 && f1 && f2 && ((d0 >= GUARD_NEAR && d1 >= GUARD_NEAR && d2 >= GUARD_NEAR) ||
                                       (inRange(v[0]) && inRange(v[1]) && inRange(v[2])))) { if (runAt < 0) runAt = i; continue; }
                endRun(i);
                if ((f0 || f1 || f2) && !(anyBack && back[dirClassAt(*dr, i)]) && !sideOutside(side, v[0].x, v[0].y, v[0].z, v[1].x, v[1].y, v[1].z, v[2].x, v[2].y, v[2].z)) {
                    memcpy(&s_eeSplit[ne], v, 3 * sizeof(DrawVertex16)); ne += 3;
                }
            }
        }
        endRun(count);
        s_vud.eeChunks++;
        s_vud.splitEeTris += ne / 3;
        if (ne) {
            s_vuBypass = true;
            draw(prim, ne, s_eeSplit.data(), vType);
            s_vuBypass = false;
        }
        if (s_runFirst.empty()) return true;
    }
    if (anyBack) {
        s_dirFirst.clear(); s_dirCount.clear();
        for (size_t r = 0; r < s_runFirst.size(); r++) {
            const int a = s_runFirst[r], b = a + s_runCount[r];
            for (int c = 0; c < 7; c++) {
                if (back[c] || !dr->n[c]) continue;
                const int lo = a > dr->first[c] ? a : dr->first[c];
                const int hi = b < dr->first[c] + dr->n[c] ? b : dr->first[c] + dr->n[c];
                if (lo >= hi) continue;
                if (!s_dirFirst.empty() && s_dirFirst.back() + s_dirCount.back() == lo) s_dirCount.back() += hi - lo;
                else { s_dirFirst.push_back(lo); s_dirCount.push_back(hi - lo); }
            }
        }
        s_runFirst.swap(s_dirFirst); s_runCount.swap(s_dirCount);
        if (s_runFirst.empty()) return true;
    }

    { const unsigned long long t = diagUs(); s_td.vuSplit += t - tv; tv = t; }

    s_lumAlpha = 0;
    GsTex* tex = s_texEnable ? bindTexture() : 0;
    s_dm.tex = tex != 0;
    s_dm.through = false;
    s_dm.fog = s_fog;
    s_dm.decal = s_texFunc == Renderer::TEXFUNC_REPLACE || s_alphaMask == 3;
    s_dm.texAlpha = s_texAlpha;
    s_dm.sScale = tex ? (float)s_tex.w / (float)(1 << tex->tw) : 1;
    s_dm.tScale = tex ? (float)s_tex.h / (float)(1 << tex->th) : 1;
    s_uiSpace = false;
    applyState(tex, false);

    { const unsigned long long t = diagUs(); s_td.vuState += t - tv; tv = t; }
    int batches = 0, drawn = 0;
    for (size_t r = 0; r < s_runCount.size(); r++) { batches += (s_runCount[r] + VU_BATCH - 1) / VU_BATCH; drawn += s_runCount[r]; }
    const int need = VU_CONST_QW + 4 + batches * 10 + 8;
    if (s_vuOpen && vUsedQw() + need > VIFQ) vuPhaseClose();
    if (need > VIFQ) return false;
    vuPhaseOpen();

    float lx3[3] = { 0, 0, 0 }, ly3[3] = { 0, 0, 0 }, amb3[3] = { 1, 1, 1 };
    if (s_lighting) {
        float sc = sqrtf(model[0] * model[0] + model[1] * model[1] + model[2] * model[2]);
        sc = sc > 0 ? 1.0f / sc : 1.0f;
        for (int ch = 0; ch < 3; ch++) amb3[ch] = s_ambient[ch];
        for (int i = 0; i < 4; i++) {
            if (!s_light[i]) continue;
            const float* d = s_lightDir[i];
            const float lx = (model[0] * d[0] + model[1] * d[1] + model[2] * d[2]) * sc;
            const float ly = (model[4] * d[0] + model[5] * d[1] + model[6] * d[2]) * sc;
            const float lz = (model[8] * d[0] + model[9] * d[1] + model[10] * d[2]) * sc;
            const float l = sqrtf(lx * lx + ly * ly + lz * lz);
            if (l <= 0) continue;
            float* acc = fabsf(lx) > fabsf(ly) ? lx3 : ly3;
            const float along = (fabsf(lx) > fabsf(ly) ? lx : ly) / l;
            if (along < 0.99f) continue;
            for (int ch = 0; ch < 3; ch++) acc[ch] += s_lightCol[i][ch] / 127.0f;
        }
    }
    const bool mod = tex && !s_dm.decal;
    const float gsScale = mod ? 128.0f / 255.0f : 1.0f;
    const float alpha = (mod && s_texAlpha) ? (float)s_to64[255] : (float)s_to128[255];

    vCodes(0, 0, VIF_CODE(0, 0, VIF_CMD_FLUSHE, 0), vUnpack(0, VU_CONST_QW, 3, 0, false, false));
    float* c = (float*)s_vcur;
    memcpy(c, mvp, 16 * sizeof(float));
    const float sx = 0.5f * s_aspectK * FBW, sy = -0.5f * FBH;
    c[16] = sx; c[17] = sy; c[18] = -20000.0f; c[19] = 0.0f;
    c[20] = 0.5f * FBW + OFS_X - 0.5f; c[21] = 0.5f * FBH + OFS_Y - 0.5f; c[22] = 30000.0f + s_depthBias; c[23] = 0.0f;
    c[24] = s_texScale[0] * s_dm.sScale; c[25] = s_texScale[1] * s_dm.tScale;
    c[26] = s_texOffset[0] * s_dm.sScale; c[27] = s_texOffset[1] * s_dm.tScale;
    if (s_fog && s_fogFar != s_fogNear) {
        c[28] = -255.0f / (s_fogFar - s_fogNear); c[29] = s_fogFar * 255.0f / (s_fogFar - s_fogNear);
    } else { c[28] = 0.0f; c[29] = 255.0f; }
    c[30] = 0.0f; c[31] = 255.0f;

    c[32] = 64.0f; c[33] = 64.0f; c[34] = 4031.0f; c[35] = 4031.0f;
    c[36] = 1.0f / 32.0f; c[37] = 1.0f / 2048.0f; c[38] = 1.0f / 256.0f; c[39] = 0.0f;
    c[40] = 2048.0f; c[41] = 32.0f; c[42] = 2048.0f; c[43] = 256.0f;
    c[30] = s_cull ? (s_ccw ? 1e12f : -1e12f) : 0.0f;
    for (int ch = 0; ch < 3; ch++) { c[44 + ch] = amb3[ch]; c[48 + ch] = lx3[ch]; c[52 + ch] = ly3[ch]; }
    c[47] = c[51] = c[55] = 0.0f;

    c[56] = 255.0f / 31.0f * gsScale; c[57] = 255.0f / 63.0f * gsScale; c[58] = 255.0f / 31.0f * gsScale;
    c[59] = alpha;
    s_vcur += 2 * VU_CONST_QW;

    const int tme = tex ? 1 : 0, fge = s_fog ? 1 : 0, abe = s_blend ? 1 : 0;
    const u64 primReg = GS_SET_PRIM(GS_PRIM_TRIANGLE, 1, tme, fge, abe, 0, 0, 0, 0);
    const DrawVertex16* vb = src;
    for (size_t r = 0; r < s_runCount.size(); r++)
    for (int first = s_runFirst[r], end = s_runFirst[r] + s_runCount[r]; first < end; first += VU_BATCH) {
        const int n = end - first < VU_BATCH ? end - first : VU_BATCH;
        const unsigned int at = (unsigned int)(uintptr_t)(vb + first) & 0x0FFFFFFF;

        vCodes(0, 0, 0, vUnpack(0, 2, 3, 0, true, false));
        s_vcur[0] = GIF_SET_TAG(n, 1, 1, primReg, 0, 3);
        s_vcur[1] = (u64)(GIF_REG_ST | GIF_REG_RGBAQ << 4 | GIF_REG_XYZF2 << 8);
        s_vcur[2] = (u64)n; s_vcur[3] = 0;
        s_vcur += 4;

        vCodes(0, 0, 0, vUnpack(2, 2 * n, 3, 1, true, false));
        vCloseCnt();
        s_vcur[0] = DMATAG(n, 0, DMA_TAG_REF, 0, at, 0); s_vcur[1] = 0;
        s_vcur += 2;
        vOpenCnt();
        vCodes(0, 0, 0, vUnpack(122, 2 * n, 3, 1, true, true));
        vCloseCnt();
        s_vcur[0] = DMATAG(n, 0, DMA_TAG_REF, 0, at, 0); s_vcur[1] = 0;
        s_vcur += 2;
        vOpenCnt();
        vCodes(0, 0, 0, VIF_CODE(MSCAL_IMDT(0), 0, VIF_CMD_MSCAL, 0));
        s_vud.batches++;
    }
    s_vud.draws++;
    s_vud.verts += drawn;
    s_td.vuEmit += diagUs() - tv;
    return true;
}

const int GEN_GROUP = 24;
struct GenGroups { int count, stride; unsigned int used; std::vector<float> b; };
std::unordered_map<const void*, GenGroups> s_genGroups;
const GenGroups* genGroups(const void* data, int count, int stride, int posOff) {
    GenGroups& g = s_genGroups[data];
    g.used = s_frameId;
    if (g.count == count && g.stride == stride && !g.b.empty()) return &g;
    g.count = count; g.stride = stride;
    const int groups = (count + GEN_GROUP - 1) / GEN_GROUP;
    g.b.resize(groups * 6);
    const unsigned char* at = (const unsigned char*)data + posOff;
    for (int k = 0; k < groups; k++) {
        float* b = &g.b[k * 6];
        const float* f = (const float*)(at + (size_t)k * GEN_GROUP * stride);
        for (int c = 0; c < 3; c++) b[c] = b[c + 3] = f[c];
        const int end = (k + 1) * GEN_GROUP < count ? (k + 1) * GEN_GROUP : count;
        for (int i = k * GEN_GROUP + 1; i < end; i++) {
            f = (const float*)(at + (size_t)i * stride);
            for (int c = 0; c < 3; c++) { if (f[c] < b[c]) b[c] = f[c]; if (f[c] > b[c + 3]) b[c + 3] = f[c]; }
        }
    }
    return &g;
}

struct MeshBox { const void* p; int count, stride; float lo[3], hi[3]; float maxEdge2, rMin; unsigned int used;
                 const void* src; int posOff; bool extra; };

std::unordered_map<const void*, MeshBox> s_box;

bool touchesAny(const TouchRange* r, int n, const unsigned char* a, size_t len) {
    const unsigned char* end = a + len;
    int lo = 0, hi = n;
    while (lo < hi) { const int mid = (lo + hi) >> 1; if (r[mid].lo < end) lo = mid + 1; else hi = mid; }
    return lo > 0 && r[lo - 1].hi > a;
}
void boxTouchedRanges(const TouchRange* r, int n) {
    if (!n) return;
    for (auto it = s_genGroups.begin(); it != s_genGroups.end();)
        it = touchesAny(r, n, (const unsigned char*)it->first, (size_t)it->second.count * it->second.stride)
           ? s_genGroups.erase(it) : std::next(it);
    for (auto it = s_groupBoxes.begin(); it != s_groupBoxes.end();)
        it = touchesAny(r, n, (const unsigned char*)it->first, (size_t)it->second.count * 16)
           ? s_groupBoxes.erase(it) : std::next(it);
    for (auto it = s_dirRuns.begin(); it != s_dirRuns.end();)
        it = touchesAny(r, n, (const unsigned char*)it->first, (size_t)it->second.count * 16)
           ? s_dirRuns.erase(it) : std::next(it);
    for (auto it = s_box.begin(); it != s_box.end();)
        it = touchesAny(r, n, (const unsigned char*)it->first, (size_t)it->second.count * it->second.stride)
           ? s_box.erase(it) : std::next(it);
}
void boxTouched(const unsigned char* p, size_t n) {
    for (auto it = s_genGroups.begin(); it != s_genGroups.end();) {
        const unsigned char* a = (const unsigned char*)it->first;
        if (!p || (p < a + (size_t)it->second.count * it->second.stride && a < p + n)) it = s_genGroups.erase(it);
        else ++it;
    }
    for (auto it = s_groupBoxes.begin(); it != s_groupBoxes.end();) {
        const unsigned char* a = (const unsigned char*)it->first;
        if (!p || (p < a + (size_t)it->second.count * 16 && a < p + n)) it = s_groupBoxes.erase(it);
        else ++it;
    }
    for (auto it = s_dirRuns.begin(); it != s_dirRuns.end();) {
        const unsigned char* a = (const unsigned char*)it->first;
        if (!p || (p < a + (size_t)it->second.count * 16 && a < p + n)) it = s_dirRuns.erase(it);
        else ++it;
    }
    for (auto it = s_box.begin(); it != s_box.end();) {
        const unsigned char* a = (const unsigned char*)it->first;
        if (!p || (p < a + (size_t)it->second.count * it->second.stride && a < p + n)) it = s_box.erase(it);
        else ++it;
    }
}

struct GenDiag { int draws, verts, ee, boxCulled, farMeshes, boxMiss; unsigned long long tPrep, tSplit, tEeDraw, tState, tEmit; } s_gend;
MeshBox s_boxScratch;
MeshBox* meshBox(const void* data, int count, int stride, int posOff) {
    MeshBox* slot = &s_boxScratch;
    if (inArena(data)) {
        if (slot->src == data && slot->count == count && slot->stride == stride && slot->used == s_frameId) return slot;
    } else {
        slot = &s_box[data];
        if (slot->p == data && slot->count == count && slot->stride == stride) { slot->used = s_frameId; return slot; }
    }
    s_gend.boxMiss++;
    slot->p = slot == &s_boxScratch ? 0 : data;
    slot->src = data; slot->posOff = posOff; slot->extra = false;
    slot->count = count; slot->stride = stride; slot->used = s_frameId;
    const unsigned char* at = (const unsigned char*)data + posOff;
    const float* f = (const float*)at;
    for (int k = 0; k < 3; k++) slot->lo[k] = slot->hi[k] = f[k];
    for (int i = 1; i < count; i++) {
        f = (const float*)(at + (size_t)i * stride);
        for (int k = 0; k < 3; k++) { if (f[k] < slot->lo[k]) slot->lo[k] = f[k]; if (f[k] > slot->hi[k]) slot->hi[k] = f[k]; }
    }
    return slot;
}

void boxExtra(MeshBox* slot) {
    if (slot->extra) return;
    slot->extra = true;
    const int count = slot->count, stride = slot->stride;
    const unsigned char* at = (const unsigned char*)slot->src + slot->posOff;

    slot->maxEdge2 = 0;
    {
        float r2 = 1e30f;
        for (int i = 0; i < count; i++) {
            const float* q = (const float*)(at + (size_t)i * stride);
            float d = 0;
            for (int k = 0; k < 3; k++) { const float c = q[k] - (slot->lo[k] + slot->hi[k]) * 0.5f; d += c * c; }
            if (d < r2) r2 = d;
        }
        slot->rMin = sqrtf(r2);
    }
    for (int i = 0; i + 2 < count; i += 3) {
        const float* v[3] = { (const float*)(at + (size_t)i * stride), (const float*)(at + (size_t)(i + 1) * stride),
                              (const float*)(at + (size_t)(i + 2) * stride) };
        for (int e = 0; e < 3; e++) {
            const float* a = v[e]; const float* b = v[(e + 1) % 3];
            const float d = (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]);
            if (d > slot->maxEdge2) slot->maxEdge2 = d;
        }
    }
}

int boxClass(const MeshBox* box, const float* mvp) {
    int outAll = 0x3F;
    bool nearHit = false;
    for (int i = 0; i < 8; i++) {
        const float x = (i & 1) ? box->hi[0] : box->lo[0], y = (i & 2) ? box->hi[1] : box->lo[1], z = (i & 4) ? box->hi[2] : box->lo[2];
        const float cx = mvp[0] * x + mvp[4] * y + mvp[8] * z + mvp[12];
        const float cy = mvp[1] * x + mvp[5] * y + mvp[9] * z + mvp[13];
        const float cz = mvp[2] * x + mvp[6] * y + mvp[10] * z + mvp[14];
        const float cw = mvp[3] * x + mvp[7] * y + mvp[11] * z + mvp[15];
        int out = 0;
        if (cx > cw) out |= 1;
        if (cx < -cw) out |= 2;
        if (cy > cw) out |= 4;
        if (cy < -cw) out |= 8;
        if (cz > cw) out |= 16;
        if (cz < -cw) out |= 32;
        outAll &= out;
        if (cz < -cw || cw < 0.05f) nearHit = true;
    }
    return outAll ? 1 : nearHit ? -1 : 0;
}

std::vector<unsigned char> s_genEe;

struct GenFmt { int stride, posOff; bool pc, near, pt, p; const u32* entry; int batch, align; };
bool genFmt(Renderer::eVertexType vt, GenFmt* f) {
    if (vt == Renderer::VERTEX_TYPE_PCT) { *f = { 24, 12, false, false, false, false, &ps2GenVu1_Start, 30, 6 }; return true; }
    if (vt == Renderer::VERTEX_TYPE_NEAR_PATCH) { *f = { 24, 12, false, true, false, false, &ps2NearVu1_Start, 30, 6 }; return true; }
    if (vt == Renderer::VERTEX_TYPE_PC) { *f = { 16, 4, true, false, false, false, &ps2PcVu1_Start, 30, 3 }; return true; }
    if (vt == Renderer::VERTEX_TYPE_PT) { *f = { 20, 8, false, false, true, false, &ps2PtVu1_Start, 24, 12 }; return true; }
    if (vt == Renderer::VERTEX_TYPE_P) { *f = { 12, 0, false, false, false, true, &ps2PVu1_Start, 24, 12 }; return true; }
    return false;
}

bool keyLights(const float* model, float amb[3], float lx[3], float ly[3]) {
    for (int ch = 0; ch < 3; ch++) { amb[ch] = 1; lx[ch] = ly[ch] = 0; }
    if (!s_lighting) return true;
    float sc = sqrtf(model[0] * model[0] + model[1] * model[1] + model[2] * model[2]);
    sc = sc > 0 ? 1.0f / sc : 1.0f;
    for (int ch = 0; ch < 3; ch++) amb[ch] = s_ambient[ch];
    for (int i = 0; i < 4; i++) {
        if (!s_light[i]) continue;
        const float* d = s_lightDir[i];
        const float x = (model[0] * d[0] + model[1] * d[1] + model[2] * d[2]) * sc;
        const float y = (model[4] * d[0] + model[5] * d[1] + model[6] * d[2]) * sc;
        const float z = (model[8] * d[0] + model[9] * d[1] + model[10] * d[2]) * sc;
        const float l = sqrtf(x * x + y * y + z * z);
        if (l <= 0) continue;
        float* acc;
        if (x / l > 0.99f) acc = lx;
        else if (y / l > 0.99f) acc = ly;
        else return false;
        for (int ch = 0; ch < 3; ch++) acc[ch] += s_lightCol[i][ch] / 127.0f;
    }
    return true;
}

bool vuDrawGen(Renderer::ePrimitiveType prim, int count, const void* data, Renderer::eVertexType vType) {
    GenFmt fmt;
    unsigned long long tg = diagUs();
    auto lap = [&](unsigned long long& acc) { const unsigned long long t = diagUs(); acc += t - tg; tg = t; };
    if (!s_vbuf || s_vuBypass || prim != Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST || !genFmt(vType, &fmt) ||
        count % 3 || count < 3 || s_texProj != Renderer::TEXPROJ_NONE || s_glintTint || lumAlphaBlend())
        return false;
    if (s_lighting && !fmt.near) return false;
    const float* pm = top(Renderer::MATRIX_MODE_PROJECTION);

    const bool ortho = pm[3] == 0.0f && pm[7] == 0.0f && pm[11] == 0.0f;
    const float* model = top(Renderer::MATRIX_MODE_MODEL);
    float amb[3], lx[3], ly[3];
    if (fmt.near && !keyLights(model, amb, lx, ly)) return false;
    float mv[16], mvp[16];
    mul(mv, top(Renderer::MATRIX_MODE_VIEW), model);
    mul(mvp, pm, mv);
    MeshBox* box = meshBox(data, count, fmt.stride, fmt.posOff);
    int cls = boxClass(box, mvp);
    if (cls == -1) {

        const float s2 = mv[0] * mv[0] + mv[1] * mv[1] + mv[2] * mv[2];
        if (s2 > 0) {
            boxExtra(box);
            float eye[3];
            for (int k = 0; k < 3; k++)
                eye[k] = -(mv[k * 4] * mv[12] + mv[k * 4 + 1] * mv[13] + mv[k * 4 + 2] * mv[14]) / s2;
            float d2 = 0, e2 = 0;
            for (int k = 0; k < 3; k++) {
                const float c = eye[k] < box->lo[k] ? box->lo[k] - eye[k] : eye[k] > box->hi[k] ? eye[k] - box->hi[k] : 0;
                d2 += c * c;
                const float m = eye[k] - (box->lo[k] + box->hi[k]) * 0.5f;
                e2 += m * m;
            }

            const float shell = box->rMin - sqrtf(e2);
            const float nearest = shell * shell > d2 && shell > 0 ? shell * shell : d2;
            if (nearest > 64.0f * box->maxEdge2) { cls = 0; s_gend.farMeshes++; }
        }
    }
    lap(s_gend.tPrep);
    if (cls == 1) { s_gend.boxCulled++; return true; }

    if (((uintptr_t)data & 15) || count < fmt.align) {
        const int padded = (count + fmt.align - 1) / fmt.align * fmt.align;
        if (padded > 600) return false;
        unsigned char* copy = (unsigned char*)arenaAlloc(padded * fmt.stride);
        if (!copy) return false;
        memcpy(copy, data, (size_t)count * fmt.stride);
        for (int i = count; i < padded; i++) memcpy(copy + (size_t)i * fmt.stride, data, fmt.stride);
        data = copy;
        count = padded;
    }

    const unsigned char* src = (const unsigned char*)data;
    const int align = fmt.align;
    s_runFirst.clear(); s_runCount.clear();
    s_genEe.clear();
    auto toEe = [&](int first, int n) { s_genEe.insert(s_genEe.end(), src + (size_t)first * fmt.stride, src + (size_t)(first + n) * fmt.stride); };
    if (cls == 0) {
        const int left = count % align;
        if (count - left) { s_runFirst.push_back(0); s_runCount.push_back(count - left); }
        if (left) toEe(count - left, left);
    } else {
        const float A = mvp[2] + mvp[3], B = mvp[6] + mvp[7], C = mvp[10] + mvp[11], D = mvp[14] + mvp[15];
        const SidePlanes side = sidePlanes(mvp, 1.0f);
        int runAt = -1;
        auto close = [&](int end) {
            int a = runAt, e = end;
            while (a % align && a < e) { toEe(a, 3); a += 3; }
            while ((e - a) % align) { toEe(e - 3, 3); e -= 3; }
            if (e > a) { s_runFirst.push_back(a); s_runCount.push_back(e - a); }
            runAt = -1;
        };
        auto tri = [&](int i) {
            bool f[3];
            for (int j = 0; j < 3; j++) {
                const float* q = (const float*)(src + (size_t)(i + j) * fmt.stride + fmt.posOff);
                f[j] = A * q[0] + B * q[1] + C * q[2] + D >= 0.0f;
            }
            if (f[0] && f[1] && f[2]) { if (runAt < 0) runAt = i; return; }
            if (runAt >= 0) close(i);
            if (f[0] || f[1] || f[2]) {
                const float* q0 = (const float*)(src + (size_t)i * fmt.stride + fmt.posOff);
                const float* q1 = (const float*)((const unsigned char*)q0 + fmt.stride);
                const float* q2 = (const float*)((const unsigned char*)q1 + fmt.stride);
                if (!sideOutside(side, q0[0], q0[1], q0[2], q1[0], q1[1], q1[2], q2[0], q2[1], q2[2])) toEe(i, 3);
            }
        };

        const GenGroups* gg = inArena(data) ? 0 : genGroups(data, count, fmt.stride, fmt.posOff);
        if (!gg) {
            for (int i = 0; i + 2 < count; i += 3) tri(i);
        } else {
            for (int g = 0, first = 0; first < count; g++, first += GEN_GROUP) {
                const int end = first + GEN_GROUP < count ? first + GEN_GROUP : count;
                const float* b = &gg->b[g * 6];
                const float pmin = (A >= 0 ? A * b[0] : A * b[3]) + (B >= 0 ? B * b[1] : B * b[4]) + (C >= 0 ? C * b[2] : C * b[5]) + D;
                const float pmax = (A >= 0 ? A * b[3] : A * b[0]) + (B >= 0 ? B * b[4] : B * b[1]) + (C >= 0 ? C * b[5] : C * b[2]) + D;
                bool outSide = false;
                for (int k = 0; k < 4 && !outSide; k++) {
                    const float* q = side.p[k];
                    const float m = (q[0] >= 0 ? q[0] * b[0] : q[0] * b[3]) + (q[1] >= 0 ? q[1] * b[1] : q[1] * b[4]) +
                                    (q[2] >= 0 ? q[2] * b[2] : q[2] * b[5]) + q[3];
                    outSide = m > 0;
                }
                if (pmax < 0.0f || outSide) { if (runAt >= 0) close(first); continue; }
                if (pmin >= 0.0f && end - first == GEN_GROUP) { if (runAt < 0) runAt = first; continue; }
                for (int i = first; i + 2 < end; i += 3) tri(i);
            }
        }
        if (runAt >= 0) close(count);
    }
    lap(s_gend.tSplit);
    if (!s_genEe.empty()) {
        s_gend.ee += (int)s_genEe.size() / fmt.stride / 3;
        s_vuBypass = true;
        draw(prim, (int)s_genEe.size() / fmt.stride, s_genEe.data(), vType);
        s_vuBypass = false;
    }
    lap(s_gend.tEeDraw);
    if (s_runFirst.empty()) return true;

    s_lumAlpha = 0;
    GsTex* tex = (s_texEnable && !fmt.pc && !fmt.p) ? bindTexture() : 0;
    s_dm.tex = tex != 0;
    s_dm.through = false;
    s_dm.fog = s_fog;
    s_dm.decal = s_texFunc == Renderer::TEXFUNC_REPLACE || s_alphaMask == 3;
    s_dm.texAlpha = s_texAlpha;
    s_dm.sScale = tex ? (float)s_tex.w / (float)(1 << tex->tw) : 1;
    s_dm.tScale = tex ? (float)s_tex.h / (float)(1 << tex->th) : 1;
    s_uiSpace = ortho;
    applyState(tex, false);

    int batches = 0, drawn = 0;
    for (size_t r = 0; r < s_runCount.size(); r++) { batches += (s_runCount[r] + fmt.batch - 1) / fmt.batch; drawn += s_runCount[r]; }
    const int need = VU_CONST_QW + 4 + batches * 10 + 8;
    if (s_vuOpen && vUsedQw() + need > VIFQ) vuPhaseClose();
    if (need > VIFQ) return false;
    vuPhaseOpen();
    lap(s_gend.tState);

    const bool mod = tex && !s_dm.decal;
    vCodes(0, 0, VIF_CODE(0, 0, VIF_CMD_FLUSHE, 0), vUnpack(0, VU_CONST_QW, 3, 0, false, false));
    float* c = (float*)s_vcur;
    memset(c, 0, VU_CONST_QW * 16);
    memcpy(c, mvp, 16 * sizeof(float));
    if (ortho) {
        c[16] = 0.5f * SW * s_uiK; c[17] = -0.5f * SH * s_uiK;
        c[20] = uiX(0.5f * SW) + OFS_X - 0.5f; c[21] = uiY(0.5f * SH) + OFS_Y - 0.5f;
    } else {
        c[16] = 0.5f * s_aspectK * FBW; c[17] = -0.5f * FBH;
        c[20] = 0.5f * FBW + OFS_X - 0.5f; c[21] = 0.5f * FBH + OFS_Y - 0.5f;
    }
    c[18] = -20000.0f; c[22] = 30000.0f + s_depthBias;
    c[24] = s_texScale[0] * s_dm.sScale; c[25] = s_texScale[1] * s_dm.tScale;
    c[26] = s_texOffset[0] * s_dm.sScale; c[27] = s_texOffset[1] * s_dm.tScale;
    if (s_fog && s_fogFar != s_fogNear) {
        c[28] = -255.0f / (s_fogFar - s_fogNear); c[29] = s_fogFar * 255.0f / (s_fogFar - s_fogNear);
    } else { c[28] = 0.0f; c[29] = 255.0f; }
    c[31] = 255.0f;
    c[32] = 64.0f; c[33] = 64.0f; c[34] = 4031.0f; c[35] = 4031.0f;

    c[36] = s_cull ? (s_ccw ? 1e12f : -1e12f) : 0.0f;
    c[37] = -1e12f;
    c[38] = 2048.0f;
    if (fmt.near) {
        c[40] = c[42] = 1.0f / 32768.0f; c[41] = c[43] = 256.0f / 32768.0f;
        for (int ch = 0; ch < 3; ch++) { c[44 + ch] = amb[ch]; c[48 + ch] = lx[ch]; c[52 + ch] = ly[ch]; }
    }

    const float k = mod ? 128.0f / 255.0f : 1.0f;
    c[56] = k; c[57] = k; c[58] = k;
    c[59] = (mod && s_texAlpha) ? 64.0f / 255.0f : 128.0f / 255.0f;
    if (fmt.pt || fmt.p) {
        int* ci = (int*)(c + 44);
        const unsigned int col = s_colour;
        const int r = col & 255, g = (col >> 8) & 255, b = (col >> 16) & 255, a = col >> 24;
        ci[0] = mod ? s_to128[r] : r; ci[1] = mod ? s_to128[g] : g; ci[2] = mod ? s_to128[b] : b;
        ci[3] = (mod && s_texAlpha) ? s_to64[a] : s_to128[a];
    }
    s_vcur += 2 * VU_CONST_QW;

    const int entry = (int)((const unsigned char*)fmt.entry - (const unsigned char*)&ps2ChunkVu1_CodeStart) / 8;
    const int tme = tex ? 1 : 0, fge = s_fog ? 1 : 0, abe = s_blend ? 1 : 0;
    const u64 primReg = GS_SET_PRIM(GS_PRIM_TRIANGLE, 1, tme, fge, abe, 0, 0, 0, 0);
    for (size_t r = 0; r < s_runCount.size(); r++)
    for (int first = s_runFirst[r], end = s_runFirst[r] + s_runCount[r]; first < end; first += fmt.batch) {
        const int n = end - first < fmt.batch ? end - first : fmt.batch;
        const unsigned int at = (unsigned int)(uintptr_t)(src + (size_t)first * fmt.stride) & 0x0FFFFFFF;
        const int qw = n * fmt.stride / 16;
        vCodes(0, 0, 0, vUnpack(0, 2, 3, 0, true, false));
        s_vcur[0] = GIF_SET_TAG(n, 1, 1, primReg, 0, 3);
        s_vcur[1] = (u64)(GIF_REG_ST | GIF_REG_RGBAQ << 4 | GIF_REG_XYZF2 << 8);
        s_vcur[2] = (u64)n; s_vcur[3] = 0;
        s_vcur += 4;
        if (fmt.pc) vCodes(0, 0, 0, vUnpack(2, n, 3, 0, true, false));
        else if (fmt.pt) vCodes(0, 0, 0, vUnpack(2, 5 * n, 0, 0, true, false));
        else if (fmt.p) vCodes(0, 0, 0, vUnpack(2, n, 2, 0, true, false));
        else vCodes(0, 0, 0, vUnpack(2, 2 * n, 2, 0, true, false));
        vCloseCnt();
        s_vcur[0] = DMATAG(qw, 0, DMA_TAG_REF, 0, at, 0); s_vcur[1] = 0; s_vcur += 2;
        vOpenCnt();
        if (fmt.pt || fmt.p) { vCodes(0, 0, 0, VIF_CODE(MSCAL_IMDT(entry), 0, VIF_CMD_MSCAL, 0)); continue; }
        if (fmt.pc) vCodes(0, 0, 0, vUnpack(32, 4 * n, 3, 2, true, true));
        else vCodes(0, 0, 0, vUnpack(62, 6 * n, 3, 2, true, true));
        vCloseCnt();
        s_vcur[0] = DMATAG(qw, 0, DMA_TAG_REF, 0, at, 0); s_vcur[1] = 0; s_vcur += 2;
        vOpenCnt();
        vCodes(0, 0, 0, VIF_CODE(MSCAL_IMDT(entry), 0, VIF_CMD_MSCAL, 0));
    }
    s_gend.draws++;
    s_gend.verts += drawn;
    lap(s_gend.tEmit);
    return true;
}

void vuInit() {
    s_vbuf = (u64*)memalign(64, VIFQ * 16);
    if (!s_vbuf) return;
    dma_channel_initialize(DMA_CHANNEL_VIF1, NULL, 0);
    dma_channel_fast_waits(DMA_CHANNEL_VIF1);
    const unsigned char* code = (const unsigned char*)&ps2ChunkVu1_CodeStart;
    const int bytes = (int)((const unsigned char*)&ps2ChunkVu1_CodeEnd - code);
    s_vcur = s_vbuf;
    int done = 0;
    while (done < bytes) {
        int n = (bytes - done) / 8;
        if (n > 256) n = 256;
        if (n & 1) n++;
        vOpenCnt();
        vCodes(0, 0, 0, VIF_CODE(MPG_IMDT(done / 8), (n == 256 ? 0 : n), VIF_CMD_MPG, 0));
        vCloseCnt();
        s_vcur[0] = DMATAG(n / 2, 0, DMA_TAG_REF, 0, (unsigned int)(uintptr_t)(code + done) & 0x0FFFFFFF, 0); s_vcur[1] = 0;
        s_vcur += 2;
        done += n * 8;
    }
    s_vcur[0] = DMATAG(0, 0, DMA_TAG_END, 0, 0, 0); s_vcur[1] = 0; s_vcur += 2;
    FlushCache(0);
    dma_channel_send_chain(DMA_CHANNEL_VIF1, s_vbuf, 0, 0, 0);
    dma_channel_wait(DMA_CHANNEL_VIF1, 0);
    waitVif1Idle();
}

void drawImpl(Renderer::ePrimitiveType prim, int count, const void* data, Renderer::eVertexType vType);

void draw(Renderer::ePrimitiveType prim, int count, const void* data, Renderer::eVertexType vType) {
    if (s_glintTint || lumMode() != 1) { drawImpl(prim, count, data, vType); return; }
    drawImpl(prim, count, data, vType);
    const int src = s_blendSrc, dst = s_blendDst;
    const unsigned int fs = s_fixSrc, fd = s_fixDst;
    s_blendSrc = Renderer::BLEND_FIX; s_blendDst = Renderer::BLEND_FIX;
    s_fixSrc = 0x404040; s_fixDst = 0xFFFFFF;
    s_glintTint = true;
    drawImpl(prim, count, data, vType);
    s_glintTint = false;
    s_blendSrc = src; s_blendDst = dst; s_fixSrc = fs; s_fixDst = fd;
}

void drawImpl(Renderer::ePrimitiveType prim, int count, const void* data, Renderer::eVertexType vType) {
    if (count <= 0 || !data) return;
    s_diag.draws++;
    applyTouched();
    const unsigned long long t0 = diagUs();
    if (vuDraw(prim, count, data, vType)) { s_td.vu += diagUs() - t0; return; }
    if (vuDrawGen(prim, count, data, vType)) { s_td.vu += diagUs() - t0; return; }
    struct DrawTimer {
        unsigned long long t0; bool chunk;
        ~DrawTimer() {
            const unsigned long long d = diagUs() - t0;
            (chunk ? s_td.eeChunk : s_td.other) += d;
            vtd()->us += d;
        }
    } drawTimer = { t0, vType == Renderer::VERTEX_TYPE_CHUNK };
    const bool through = ((int)vType >> 23) & 1;
    decode(data, count, vType);

    if (!through && (vType == Renderer::VERTEX_TYPE_PCT || vType == Renderer::VERTEX_TYPE_NEAR_PATCH) && count >= 48 &&
        top(Renderer::MATRIX_MODE_PROJECTION)[11] != 0.0f) {
        float mv[16], mvp[16];
        mul(mv, top(Renderer::MATRIX_MODE_VIEW), top(Renderer::MATRIX_MODE_MODEL));
        mul(mvp, top(Renderer::MATRIX_MODE_PROJECTION), mv);
        if (boxClass(meshBox(data, count, 24, 12), mvp) == 1) { s_gend.boxCulled++; return; }
    }
    s_lumAlpha = lumMode();
    GsTex* tex = (s_texEnable && (((int)vType & 3) != 0 || s_texProj != Renderer::TEXPROJ_NONE)) ? bindTexture() : 0;
    s_dm.tex = tex != 0;
    if (tex) s_diag.texDraws++;
    s_dm.through = through;
    s_dm.fog = s_fog && !through;
    s_dm.decal = s_texFunc == Renderer::TEXFUNC_REPLACE || s_alphaMask == 3;
    s_dm.texAlpha = s_texAlpha;

    s_dm.sScale = tex ? (float)s_tex.w / (float)(1 << tex->tw) : 1;
    s_dm.tScale = tex ? (float)s_tex.h / (float)(1 << tex->th) : 1;
    if (through && tex) { s_dm.sScale /= (float)s_tex.w; s_dm.tScale /= (float)s_tex.h; }

    {
        const float* pm = top(Renderer::MATRIX_MODE_PROJECTION);
        s_uiSpace = through || (pm[3] == 0.0f && pm[7] == 0.0f && pm[11] == 0.0f);
    }
    s_curVt = (int)vType & 0xFFFFFF;
    vtd()->draws++;
    if (through) transformThrough();
    else transform3D();
    applyState(tex, through);

    const int tme = tex ? 1 : 0, fge = s_dm.fog ? 1 : 0, abe = s_blend ? 1 : 0;

    if (prim == Renderer::PRIMITIVE_TYPE_SPRITES) {
        const bool uvMode = through;
        const u64 p = GS_SET_PRIM(GS_PRIM_SPRITE, 0, tme, 0, abe, 0, uvMode && tme ? 1 : 0, 0, 0);
        const int nreg = tex ? 3 : 2;
        const u64 regs = tex ? (u64)(GIF_REG_RGBAQ | (uvMode ? GIF_REG_UV : GIF_REG_ST) << 4 | GIF_REG_XYZF2 << 8)
                             : (u64)(GIF_REG_RGBAQ | GIF_REG_XYZF2 << 4);
        beginRegs(p, nreg, regs, 32766);
        for (int i = 0; i + 1 < count; i += 2) {
            if (through) {
                regsRoom(2);

                const Vtx &va = s_verts[i], &vb = s_verts[i + 1];
                if (!tex && !s_uiFill && va.x <= 0 && va.y <= 0 && vb.x >= SW && vb.y >= SH) {
                    CV ca = s_cv[i], cb = s_cv[i + 1];
                    ca.x = 0; ca.y = 0; cb.x = (float)FBW; cb.y = (float)FBH;
                    emitThroughVertex(ca, uvMode);
                    emitThroughVertex(cb, uvMode);
                    continue;
                }
                emitThroughVertex(s_cv[i], uvMode);
                emitThroughVertex(s_cv[i + 1], uvMode);
            } else {
                if (s_cv[i].w <= 0 || s_cv[i + 1].w <= 0) continue;
                vertexAttrs(i); vertexAttrs(i + 1);
                SV a, b;
                project(s_cv[i], a); project(s_cv[i + 1], b);
                regsRoom(2);

                CV ca = s_cv[i], cb = s_cv[i + 1];
                ca.x = a.x; ca.y = a.y; ca.z = a.z; cb.x = b.x; cb.y = b.y; cb.z = b.z;
                emitThroughVertex(ca, false);
                emitThroughVertex(cb, false);
            }
        }
        closeRegs();
        return;
    }

    const bool lines = prim == Renderer::PRIMITIVE_TYPE_LINE_LIST || prim == Renderer::PRIMITIVE_TYPE_LINE_STRIP;
    const int gsPrim = lines ? GS_PRIM_LINE : GS_PRIM_TRIANGLE;
    const u64 p = GS_SET_PRIM(gsPrim, 1, tme, fge, abe, 0, through && tme ? 1 : 0, 0, 0);
    const int nreg = tex ? 3 : 2;
    const u64 regs = tex ? (u64)(GIF_REG_RGBAQ | (through ? GIF_REG_UV : GIF_REG_ST) << 4 | GIF_REG_XYZF2 << 8)
                         : (u64)(GIF_REG_RGBAQ | GIF_REG_XYZF2 << 4);
    beginRegs(p, nreg, regs, lines ? 32766 : 32766);

    if (through) {

        auto tri = [&](int a, int b, int c) {
            if (s_cull) {
                const CV &A = s_cv[a], &B = s_cv[b], &C = s_cv[c];
                const float area = (B.x - A.x) * (C.y - A.y) - (C.x - A.x) * (B.y - A.y);
                if (s_ccw ? area > 0 : area < 0) return;
            }
            regsRoom(3);
            emitThroughVertex(s_cv[a], true); emitThroughVertex(s_cv[b], true); emitThroughVertex(s_cv[c], true);
        };
        if (lines) {
            const int step = prim == Renderer::PRIMITIVE_TYPE_LINE_LIST ? 2 : 1;
            for (int i = 0; i + 1 < count; i += step) { regsRoom(2); emitThroughVertex(s_cv[i], true); emitThroughVertex(s_cv[i + 1], true); }
        } else if (prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST) {
            for (int i = 0; i + 2 < count; i += 3) tri(i, i + 1, i + 2);
        } else if (prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP) {
            for (int i = 0; i + 2 < count; i++) { if (i & 1) tri(i + 1, i, i + 2); else tri(i, i + 1, i + 2); }
        } else {
            for (int i = 1; i + 1 < count; i++) tri(0, i, i + 1);
        }
        closeRegs();
        return;
    }

    if (lines) {
        const int step = prim == Renderer::PRIMITIVE_TYPE_LINE_LIST ? 2 : 1;
        for (int i = 0; i + 1 < count; i += step) { vertexAttrs(i); vertexAttrs(i + 1); emitLine(s_cv[i], s_cv[i + 1]); }
    } else if (prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST) {
        for (int i = 0; i + 2 < count; i += 3) emitTri(i, i + 1, i + 2);
    } else if (prim == Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP) {
        for (int i = 0; i + 2 < count; i++) {
            if (i & 1) emitTri(i + 1, i, i + 2);
            else emitTri(i, i + 1, i + 2);
        }
    } else {
        for (int i = 1; i + 1 < count; i++) emitTri(0, i, i + 1);
    }
    closeRegs();
}

void setView(int slot, int count, bool side) {
    const bool split = count > 1;
    const float tv = (480.0f / 272.0f) / s_tvK;
    FBW = split && side ? FRAME_W / 2 : FRAME_W;
    FBH = split && !side ? FRAME_H / 2 : FRAME_H;
    VIEW_X = side ? FBW * slot : 0;
    VIEW_Y = side ? 0 : FBH * slot;
    OFS_X = 2048 - FBW / 2;
    OFS_Y = 2048 - FBH / 2;
    s_aspectK = split ? 1.0f : s_tvK;
    s_viewAspect = !split ? 480.0f / 272.0f : side ? tv / 2 : tv * 2;
}
u64 xyOffsetReg() { return GS_SET_XYOFFSET((OFS_X - VIEW_X) * 16, (OFS_Y - VIEW_Y) * 16); }

void frameBaseline() {
    setView(0, 1, false);
    adBegin();
    ad(GS_REG_XYOFFSET, xyOffsetReg());
    ad(GS_REG_PRMODECONT, GS_SET_PRMODECONT(1));
    ad(GS_REG_COLCLAMP, GS_SET_COLCLAMP(1));
    ad(GS_REG_FBA, GS_SET_FBA(0));

    ad(GS_REG_TEXA, GS_SET_TEXA(0x00, 0, 0xFF));
    ad(GS_REG_DIMX, GS_SET_DIMX(4, 2, 5, 3, 0, 6, 1, 7, 5, 3, 4, 2, 1, 7, 0, 6));

    ad(GS_REG_TEST, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    ad(GS_REG_ZBUF, zbufReg(false));
    ad(GS_REG_FRAME, frameReg(0));
    ad(GS_REG_SCISSOR, GS_SET_SCISSOR(0, FBW - 1, 0, FBH - 1));
    ad(GS_REG_PRIM, GS_SET_PRIM(GS_PRIM_SPRITE, 0, 0, 0, 0, 0, 0, 0, 0));
    ad(GS_REG_RGBAQ, GS_SET_RGBAQ(0, 0, 0, 0x80, 0x3F800000));
    ad(GS_REG_XYZ2, GS_SET_XYZ(OFS_X * 16, OFS_Y * 16, 0));
    ad(GS_REG_XYZ2, GS_SET_XYZ((OFS_X + FBW) * 16, (OFS_Y + FBH) * 16, 0));
    adEnd();
    s_sentValid = false;
}

struct VideoMode { int x, y, width, height; };
const VideoMode kVideoMode[] = {
    { 0, 0, 0, 0 },
    { 652, 26, 2560, 224 },
    { 680, 37, 2560, 256 },
    { 232, 35, 1440, 480 },
};

void setLayout(bool wide, bool prog) {
    s_wide = wide;
    s_prog = prog;

    FRAME_W = wide && !prog ? 832 : 640;
    FRAME_H = !prog && graph_get_region() == GRAPH_MODE_PAL ? 512 : 448;
    s_tvK = (480.0f / 272.0f) / (wide ? 16.0f / 9.0f : 4.0f / 3.0f);
    setView(0, 1, false);
    FB_PAGES = (FRAME_W / 64) * ((FRAME_H + 63) / 64);
    PAGE_FB0 = 0; PAGE_FB1 = FB_PAGES; PAGE_Z = 2 * FB_PAGES; PAGE_TEX0 = 3 * FB_PAGES;
    s_vramNext = PAGE_TEX0;
    s_vramGen++;
    graph_initialize(PAGE_FB0 * 2048, FRAME_W, FRAME_H, GS_PSM_16S, 0, 0);

    if (prog) {

        graph_set_mode(GRAPH_MODE_NONINTERLACED, GRAPH_MODE_HDTV_480P, GRAPH_MODE_FRAME, GRAPH_DISABLE);
        const VideoMode& m = kVideoMode[GRAPH_MODE_HDTV_480P];
        const int magh = m.width / FRAME_W, dw = FRAME_W * magh;
        const int dx = m.x + (m.width - dw) / 2, dy = m.y + (m.height - FRAME_H) / 2;
        *GS_REG_DISPLAY1 = GS_SET_DISPLAY(dx, dy, magh - 1, 0, dw - 1, FRAME_H - 1);
        *GS_REG_DISPLAY2 = GS_SET_DISPLAY(dx, dy, magh - 1, 0, dw - 1, FRAME_H - 1);
        graph_set_framebuffer(0, PAGE_FB0 * 2048, FRAME_W, GS_PSM_16S, 0, 0);
        graph_set_framebuffer(1, PAGE_FB0 * 2048, FRAME_W, GS_PSM_16S, 0, 0);
        graph_enable_output();
    } else if (wide) {
        const VideoMode& m = kVideoMode[graph_get_region()];
        const int magh = m.width / FRAME_W, dw = FRAME_W * magh;
        const int dx = m.x + (m.width - dw) / 2, dy = (m.y - 1) * 2;
        const int magv = (2 * m.height) / FRAME_H;
        *GS_REG_DISPLAY1 = GS_SET_DISPLAY(dx, dy, magh - 1, magv - 1, dw - 1, FRAME_H - 1);
        *GS_REG_DISPLAY2 = GS_SET_DISPLAY(dx, dy, magh - 1, magv - 1, dw - 1, FRAME_H - 2);
    }
}
}

void renderPs2SetWidescreen(bool wide) { s_wideWanted = wide; }

void renderPs2SetProgressive(bool prog) { s_progWanted = prog; }

void renderPs2PixelsWritten(const void* p, size_t bytes) {
    if (s_touchLock < 0) return;
    sysSemaWait(s_touchLock);
    if (s_touchCount < TOUCH_MAX) { s_touchP[s_touchCount] = p; s_touchN[s_touchCount] = bytes; s_touchCount++; }
    else s_touchOverflow = true;
    sysSemaSignal(s_touchLock);
}

void Renderer::Initialise() {
    for (int i = 0; i < 256; i++) { s_to128[i] = (unsigned char)((i * 128 + 127) / 255); s_to64[i] = (unsigned char)((i * 16384 + 32512) / 65025); }
    s_arena = (unsigned char*)memalign(64, ARENA_BYTES);
    s_pkt[0] = (u64*)memalign(64, PKT_QW * 16);
    s_pkt[1] = (u64*)memalign(64, PKT_QW * 16);
    s_touchLock = sysSemaCreate("render_touch", 1, 1);
    {
        ee_sema_t sd = {};
        sd.init_count = 0;
        sd.max_count = 1;
        s_vsyncSema = CreateSema(&sd);
        if (s_vsyncSema >= 0) graph_add_vsync_handler(vsyncHandler);
    }
    dma_channel_initialize(DMA_CHANNEL_GIF, NULL, 0);
    dma_channel_fast_waits(DMA_CHANNEL_GIF);
    vuInit();
    setLayout(false, false);
    s_cur = pktBase();
    openCnt();
    for (int m = 0; m < 3; m++) { s_stack[m].top = 0; identity(s_stack[m].m[0].m); }
    identity(s_texMatrix);
    StateSetColour(0xFFFFFFFFu);
    StateSetDepthBias(0);
    StateSetTextureFunc(TEXFUNC_MODULATE, true);
    StateSetTextureScale(1, 1);
    StateSetTextureOffset(0, 0);
}
void Renderer::Terminate() {}
bool Renderer::StartFrame(unsigned int clearAbgr) {
    if (s_wideWanted != s_wide || s_progWanted != s_prog) setLayout(s_wideWanted, s_progWanted);
    s_uiShift[0] = s_uiShift[1] = 0;
    s_uiFill = false;
    s_uiK = 1;
    if (s_groupBoxes.size() > 384)
        for (auto it = s_groupBoxes.begin(); it != s_groupBoxes.end();)
            it = s_frameId - it->second.used > 120 ? s_groupBoxes.erase(it) : std::next(it);
    s_dirSortBytes = 0;
    if (s_dirRuns.size() > 1024)
        for (auto it = s_dirRuns.begin(); it != s_dirRuns.end();)
            it = s_frameId - it->second.used > 120 ? s_dirRuns.erase(it) : std::next(it);
    if (s_box.size() > 1024)
        for (auto it = s_box.begin(); it != s_box.end();)
            it = s_frameId - it->second.used > 120 ? s_box.erase(it) : std::next(it);

    if (s_genGroups.size() > 384)
        for (auto it = s_genGroups.begin(); it != s_genGroups.end();)
            it = s_frameId - it->second.used > 120 ? s_genGroups.erase(it) : std::next(it);
    s_arenaUsed = 0;
    for (void* p : s_deferred) chunkMeshFree(p);
    s_deferred.clear();
    applyTouched();
    frameBaseline();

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
void Renderer::EndFrame() {
    profEnd(PROF_HUD);
    const unsigned long long tEnd = diagUs();
    profBegin(PROF_GESYNC);
    adBegin();
    ad(GS_REG_FINISH, 1);
    adEnd();
    *(volatile u64*)0x12001000 = 2;
    pktSend(true);
    draw_wait_finish();
    const unsigned long long tGs = diagUs();
    const unsigned int drawn = sysTimeUs();
    s_td.gsDrain += tGs - tEnd;
    profEnd(PROF_GESYNC);
    profBegin(PROF_VBLANK);
    const unsigned int shownAt = s_presentedAt;
    waitVsync();
    profEnd(PROF_VBLANK);
    {
        const unsigned long long now = diagUs();
        s_td.endWait += now - tEnd;
        if (s_tFrameStart) s_td.frame += now - s_tFrameStart;
        s_tFrameStart = now;
    }

    const int fbp = (s_drawBuf ? PAGE_FB1 : PAGE_FB0) * 2048;
    graph_set_framebuffer(0, fbp, FRAME_W, GS_PSM_16S, 0, 0);
    graph_set_framebuffer(1, fbp, FRAME_W, GS_PSM_16S, 0, 0);
    s_drawBuf ^= 1;
    s_frameId++;
    lateStart(drawn, s_presentedAt - shownAt);
    profFrameEnd();
    if (PS2_DIAG && s_frameId % 120 == 0) {
        printf("[PS2R] f=%u draws=%d tex=%d bindFail=%d up=%d upKB=%d tris=%d sends=%d texCache=%d fmt=%d %dx%d\n",
               s_frameId, s_diag.draws, s_diag.texDraws, s_diag.bindFail, s_diag.uploads, s_diag.uploadBytes / 1024,
               s_diag.tris, s_diag.pktSends, (int)s_texCache.size(), s_tex.fmt, s_tex.w, s_tex.h);
        printf("[PS2R]  up: scratch=%d conv=%d evict=%d band=%d biggest %dx%d fmt*10+swz=%d why=%d vramGen=%u\n",
               s_diag.upScratch, s_diag.upConv, s_diag.upEvict, s_diag.upBand, s_diag.bigW, s_diag.bigH,
               s_diag.bigFmt, s_diag.bigWhy, s_vramGen);
        {
            struct mallinfo mi = mallinfo();
            extern unsigned int g_meshBytes, g_meshBytesPeak;
            extern unsigned int g_meshFallbacks, g_meshFallbackLayer[4];
            printf("[PS2R]  heap: used=%dKB free=%dKB meshOOM=%d mesh=%uKB meshPeak=%uKB stageGrow=%u (%u/%u/%u/%u)\n",
                   mi.uordblks / 1024, mi.fordblks / 1024, (int)g_meshOOM, g_meshBytes / 1024, g_meshBytesPeak / 1024,
                   g_meshFallbacks, g_meshFallbackLayer[0], g_meshFallbackLayer[1], g_meshFallbackLayer[2], g_meshFallbackLayer[3]);
#if ALLOC_TRACE
            extern void allocTraceDump();
            if (s_frameId % 600 == 0) allocTraceDump();
#endif
        }
        printf("[PS2R]  gen: boxMiss=%d far=%d draws=%d verts=%d eeTris=%d boxCulled=%d ms/frame prep=%.1f split=%.1f eeDraw=%.1f state=%.1f emit=%.1f\n",
               s_gend.boxMiss, s_gend.farMeshes, s_gend.draws, s_gend.verts, s_gend.ee, s_gend.boxCulled, s_gend.tPrep / 120000.0, s_gend.tSplit / 120000.0,
               s_gend.tEeDraw / 120000.0, s_gend.tState / 120000.0, s_gend.tEmit / 120000.0);
        memset(&s_gend, 0, sizeof s_gend);
        printf("[PS2R]  dir: skipped tris=%d bad=%d runs=%d\n", s_dirSkipped, s_dirBad, (int)s_dirRuns.size());
        s_dirSkipped = s_dirBad = 0;
        printf("[PS2R]  vu: splitEeTris=%d ", s_vud.splitEeTris);
        printf("draws=%d verts=%d batches=%d eeChunks=%d culled=%d phases=%d gifSpin=%d/%d to vifSpin=%d/%d to stat %08x %08x\n",
               s_vud.draws, s_vud.verts, s_vud.batches, s_vud.eeChunks, s_vud.culled, s_vud.phases,
               s_vud.gifSpinMax, s_vud.gifTimeouts, s_vud.vifSpinMax, s_vud.vifTimeouts, s_vud.gifStat, s_vud.vifStat);
        memset(&s_vud, 0, sizeof s_vud);
        printf("[PS2R]  vu ms/frame: class=%.1f split(incl. EE draws)=%.1f bind+state=%.1f emit(+phase syncs)=%.1f\n",
               s_td.vuClass / 120000.0, s_td.vuSplit / 120000.0, s_td.vuState / 120000.0, s_td.vuEmit / 120000.0);
        printf("[PS2R]  late start: slept %u us, slowest frame %d us, missed %u\n", s_lateUs, s_workWorst, s_lateMiss);
        printf("[PS2R]  gs drain (last send + GS finishing) ms/frame=%.1f\n", s_td.gsDrain / 120000.0);
        printf("[PS2R]  ms/frame: total=%.1f vu=%.1f eeChunk=%.1f otherDraws=%.1f vuSync=%.1f endFrame+vsync=%.1f (rest = game)\n",
               s_td.frame / 120000.0, s_td.vu / 120000.0, s_td.eeChunk / 120000.0, s_td.other / 120000.0,
               s_td.sync / 120000.0, s_td.endWait / 120000.0);
        memset(&s_td, 0, sizeof s_td);
        memset(&s_diag, 0, sizeof s_diag);
        for (VtDiag& d : s_vtd)
            if (d.draws) printf("[PS2R]  vt=%06x draws=%d in=%d off=%d out=%d cull=%d emit=%d ms/frame=%.1f\n",
                                d.vt, d.draws, d.in, d.off, d.out, d.cull, d.emit, d.us / 120000.0);
        memset(s_vtd, 0, sizeof s_vtd);
    }
}
void Renderer::FinishFrame() {
    vuPhaseClose();
    pktSend(true);
}
void Renderer::ListSync() {}
void Renderer::DeferFree(void* p) {
    s_genGroups.erase(p);
    s_groupBoxes.erase(p);
    s_box.erase(p);
    s_dirRuns.erase(p);
    for (size_t i = 0; i < s_texCache.size();)
        if (s_texCache[i]->px == p) dropTexture(i); else i++;
    s_deferred.push_back(p);
}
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
    const int w = FRAME_W, h = FRAME_H;
    int x0 = 0, y0 = 0;
    if (shrink <= 1 && outW <= 0 && outH <= 0) { shrink = 1; outW = w; outH = h; }
    else {
        if (outW <= 0) outW = SW / (shrink < 1 ? 1 : shrink);
        if (outH <= 0) outH = SH / (shrink < 1 ? 1 : shrink);

        shrink = (outH > 0 ? h / outH : 1);
        if (shrink < 1) shrink = 1;
        if (outW * shrink > w) outW = w / shrink;
        x0 = (w - outW * shrink) / 2; y0 = (h - outH * shrink) / 2;
    }
    unsigned short* px = (unsigned short*)memalign(64, w * h * 2);
    if (!px) return false;
    volatile u64* csr = (volatile u64*)0x12001000;
    volatile u64* busdir = (volatile u64*)0x12001040;
    volatile unsigned int* vif1Stat = (volatile unsigned int*)0x10003C00;
    volatile unsigned int* d1Chcr = (volatile unsigned int*)0x10009000;
    volatile unsigned int* d1Madr = (volatile unsigned int*)0x10009010;
    volatile unsigned int* d1Qwc = (volatile unsigned int*)0x10009020;

    vuPhaseClose();
    adBegin();
    ad(GS_REG_FINISH, 1);
    adEnd();
    *csr = 2;
    pktSend(true);
    for (int i = 0; i < 20000000 && !(*csr & 2); i++) {}
    *csr = 2;
    const int fbp = (s_drawBuf ? PAGE_FB1 : PAGE_FB0) * 32;
    adBegin();
    ad(GS_REG_BITBLTBUF, GS_SET_BITBLTBUF(fbp, FRAME_W / 64, GS_PSM_16S, 0, 0, 0));
    ad(GS_REG_TRXPOS, GS_SET_TRXPOS(0, 0, 0, 0, 0));
    ad(GS_REG_TRXREG, GS_SET_TRXREG(w, h));
    ad(GS_REG_FINISH, 1);
    ad(GS_REG_TRXDIR, GS_SET_TRXDIR(1));
    adEnd();
    pktSend(true);
    for (int i = 0; i < 20000000 && !(*csr & 2); i++) {}
    *csr = 2;

    for (int i = 0; i < 10000000 && (*vif1Stat & 0x1F000000u); i++) {}
    *vif1Stat = 1u << 23;
    *busdir = 1;
    FlushCache(0);
    *d1Madr = (unsigned int)(uintptr_t)px & 0x0FFFFFFF;
    *d1Qwc = (unsigned int)(w * h * 2 / 16);
    *d1Chcr = 0x100;
    __asm__ __volatile__("sync.l");
    for (int i = 0; i < 50000000 && (*d1Chcr & 0x100); i++) {}
    *busdir = 0;
    *vif1Stat = 0;
    InvalidDCache(px, (unsigned char*)px + w * h * 2);

    bool ok = false;
    FILE* f = fopen(path, "wb");
    png_structp png = f ? png_create_write_struct(PNG_LIBPNG_VER_STRING, 0, 0, 0) : 0;
    png_infop info = png ? png_create_info_struct(png) : 0;
    unsigned char* row = (unsigned char*)malloc((size_t)outW * 3);
    if (png && info && row && !setjmp(png_jmpbuf(png))) {
        png_init_io(png, f);
        png_set_IHDR(png, info, outW, outH, 8, PNG_COLOR_TYPE_RGB, PNG_INTERLACE_NONE, PNG_COMPRESSION_TYPE_DEFAULT,
                     PNG_FILTER_TYPE_DEFAULT);
        png_write_info(png, info);
        const unsigned int n = (unsigned int)(shrink * shrink);
        for (int y = 0; y < outH; y++) {
            for (int x = 0; x < outW; x++) {
                unsigned int sum[3] = { 0, 0, 0 };
                for (int sy = 0; sy < shrink; sy++)
                    for (int sx = 0; sx < shrink; sx++) {
                        const unsigned short c = px[(y0 + y * shrink + sy) * w + x0 + x * shrink + sx];
                        sum[0] += (c & 31) * 255 / 31; sum[1] += ((c >> 5) & 31) * 255 / 31; sum[2] += ((c >> 10) & 31) * 255 / 31;
                    }
                for (int k = 0; k < 3; k++) row[x * 3 + k] = (unsigned char)(sum[k] / n);
            }
            png_write_row(png, row);
        }
        png_write_end(png, info);
        ok = true;
    }
    if (png) png_destroy_write_struct(&png, info ? &info : 0);
    if (f) fclose(f);
    free(row);
    free(px);
    s_sentValid = false;
    return ok;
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
void Renderer::StateSetFrontFaceCCW(bool ccw) { s_ccw = ccw; }
void Renderer::StateSetBlendEnable(bool on) { s_blend = on; }
void Renderer::StateSetBlendFunc(eBlendFactor src, eBlendFactor dst, unsigned int fixSrc, unsigned int fixDst) {
    s_blendSrc = src; s_blendDst = dst; s_fixSrc = fixSrc; s_fixDst = fixDst;
}
void Renderer::StateSetAlphaTestEnable(bool on) { s_alphaTest = on; }
void Renderer::StateSetAlphaFunc(eCompare func, int ref, int) { s_alphaFunc = func; s_alphaRef = ref; }
void Renderer::StateSetDepthTestEnable(bool on) { s_depthTest = on; }
void Renderer::StateSetDepthWrite(bool on) { s_depthWrite = on; }
void Renderer::StateSetDepthFunc(eCompare func) { s_depthFunc = func; }

void ps2AlphaMask(int mode) { s_alphaMask = mode; }
void Renderer::StateSetDepthBias(int offset) { s_depthBias = offset; }
void Renderer::StateSetTextureWrap(bool clamp) { s_clamp = clamp; }
void Renderer::StateSetTextureFunc(eTexFunc func, bool useTextureAlpha) { s_texFunc = func; s_texAlpha = useTextureAlpha; }
void Renderer::StateSetTextureLodSlope(float slope, float bias) {
    s_lodConst = slope <= 0;
    s_lodK = s_lodConst ? 0 : lodSlopeK(slope, bias);
}
void Renderer::StateSetFogEnable(bool on) { s_fog = on; }
void Renderer::StateSetFog(float n, float f, unsigned int abgr) { s_fogNear = n; s_fogFar = f; s_fogColour = abgr; }
void Renderer::StateSetLightingEnable(bool on) { s_lighting = on; }
void Renderer::StateSetLightEnable(int light, bool on) { s_light[light & 3] = on; }
void Renderer::StateSetLightDirection(int light, const RenderVec3* d) {
    float* p = s_lightDir[light & 3];
    p[0] = d->x; p[1] = d->y; p[2] = d->z;
}
void Renderer::StateSetLightColour(int light, unsigned int abgr) {
    float* c = s_lightCol[light & 3];
    c[0] = channel(abgr, 0); c[1] = channel(abgr, 8); c[2] = channel(abgr, 16);
}
void Renderer::StateSetLightAmbientColour(unsigned int abgr) {
    s_ambient[0] = channel(abgr, 0); s_ambient[1] = channel(abgr, 8); s_ambient[2] = channel(abgr, 16);
}
void Renderer::StateSetLightMaterialFromVertex() {}
void Renderer::StateSetTextureOffset(float u, float v) { s_texOffset[0] = u; s_texOffset[1] = v; }
void Renderer::StateSetTextureMatrix(const float* m16) { memcpy(s_texMatrix, m16, sizeof s_texMatrix); }
void Renderer::StateSetTextureEnvColour(unsigned int) {}
void Renderer::StateSetScissor(int x, int y, int w, int h) {
    s_scissor[0] = x; s_scissor[1] = y; s_scissor[2] = x + w; s_scissor[3] = y + h;
}
void Renderer::StateSetClearDepth(unsigned int depth) { s_clearDepth = depth; }

void Renderer::StateSetClearColour(unsigned int abgr) { s_clearColour = abgr; }
void Renderer::Clear(int flags) {
    adBegin();
    ad(GS_REG_TEST, GS_SET_TEST(0, 0, 0, 0, 0, 0, 1, 1));
    ad(GS_REG_ZBUF, zbufReg((flags & CLEAR_DEPTH) != 0));
    ad(GS_REG_FRAME, frameReg((flags & CLEAR_COLOUR) ? 0 : 0xFFFFFFFFu));
    ad(GS_REG_SCISSOR, scissorReg());
    ad(GS_REG_PRIM, GS_SET_PRIM(GS_PRIM_SPRITE, 0, 0, 0, 0, 0, 0, 0, 0));
    ad(GS_REG_RGBAQ, GS_SET_RGBAQ(s_clearColour & 0xFF, (s_clearColour >> 8) & 0xFF, (s_clearColour >> 16) & 0xFF,
                                  0x80, 0x3F800000));
    const int z = (int)(s_clearDepth > 0xFFFF ? 0xFFFF : s_clearDepth);
    ad(GS_REG_XYZ2, GS_SET_XYZ(OFS_X * 16, OFS_Y * 16, z));
    ad(GS_REG_XYZ2, GS_SET_XYZ((OFS_X + FBW) * 16, (OFS_Y + FBH) * 16, z));
    adEnd();
    s_sentValid = false;
}
bool Renderer::StateGetBlendEnable() { return s_blend; }

void Renderer::DrawVertices(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }
void Renderer::DrawVerticesNoKick(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }
void Renderer::DrawVerticesScreen(ePrimitiveType prim, int count, const void* data, eVertexType vType) { draw(prim, count, data, vType); }

void Renderer::TextureSetFormat(int fmt, int mipLevels, bool swizzled) {
    s_tex.fmt = fmt;
    s_tex.levels = mipLevels;
    s_tex.swizzled = swizzled;
    s_tex.mipPx[0] = s_tex.mipPx[1] = s_tex.mipPx[2] = 0;
}
void Renderer::TextureSetLevel(int level, int w, int h, int stride, const void* pixels) {
    if (level >= 1 && level <= 3) s_tex.mipPx[level - 1] = pixels;
    if (level != 0) return;
    s_tex.w = w; s_tex.h = h; s_tex.stride = stride; s_tex.px = pixels;
}
void Renderer::TextureFlush() {}
void Renderer::TextureSetPalette(const unsigned int* abgr, int entries) { s_tex.pal = abgr; s_tex.palEntries = entries; }
void Renderer::StateSetTextureFilter(eTexFilter min, eTexFilter mag) { s_minFilter = min; s_linear = (mag & 1) != 0; }

void Renderer::StateSetTextureLodAuto(float bias) { s_lodConst = false; s_lodK = lodSlopeK(1.0f / 24.0f, bias); }
void Renderer::StateSetTextureLodConst(float lod) { s_lodConst = true; s_lodK = (int)lroundf(lod * 16.0f); }
void Renderer::StateSetTextureScale(float u, float v) { s_texScale[0] = u; s_texScale[1] = v; }
void Renderer::StateSetTextureProjection(eTexProjection src) { s_texProj = src; }
void* Renderer::TextureMemAlloc(unsigned int) { return 0; }
void Renderer::TextureMemFree(void*) {}

void Renderer::TextureForget(const void* p) {
    for (size_t i = 0; i < s_texCache.size();)
        if (s_texCache[i]->px == p) dropTexture(i); else i++;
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
void Renderer::UiSpare(int* x, int* y) { *x = (int)((FBW / s_uiK - SW) / 2); *y = (int)((FBH / s_uiK - SH) / 2); }
void Renderer::UiScale(float k) { s_uiK = k; }
void Renderer::UiShift(int dx, int dy) { s_uiShift[0] = dx; s_uiShift[1] = dy; }
void Renderer::UiFill(bool on) { s_uiFill = on; }
#if MAX_LOCAL_PLAYERS > 1
void Renderer::ViewSet(int slot, int count, bool side) {
    setView(slot, count, side);
    s_uiShift[0] = s_uiShift[1] = 0;
    StateSetScissor(0, 0, SW, SH);
    adBegin();
    ad(GS_REG_XYOFFSET, xyOffsetReg());
    adEnd();
    s_sentValid = false;
}
float Renderer::ViewAspect() { return s_viewAspect; }
#endif
