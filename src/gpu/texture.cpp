#include "util/endian.h"
#include "gpu/texture.h"

#include "platform/png_loader.h"
#include "render/render_manager.h"

#ifdef __psp__
static_assert(TEX_FMT_5650 == TEX_FMT_5650 && TEX_FMT_5551 == TEX_FMT_5551 && TEX_FMT_4444 == TEX_FMT_4444 &&
              TEX_FMT_8888 == TEX_FMT_8888 && TEX_FMT_T4 == TEX_FMT_T4 && TEX_FMT_T8 == TEX_FMT_T8 &&
              TEX_FMT_T16 == TEX_FMT_T16 && TEX_FMT_T32 == TEX_FMT_T32, "TEX_FMT_* are the GE's formats");
#endif
#include <cstdlib>
#include <cstring>
#include "platform/dcache.h"
#include <malloc.h>
#include <cstdio>
#include <dirent.h>
#include "platform/path.h"
#include "platform/sys.h"

#if PROF
static void texLoadLog(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
#include <cstdarg>
static void texLoadLog(const char* fmt, ...) {
    static FILE* fp = 0;
    if (!fp) fp = fopen(assetPath("tex_load.txt"), "w");
    if (!fp) return;
    va_list ap; va_start(ap, fmt); vfprintf(fp, fmt, ap); va_end(ap);
    fflush(fp);
}
#endif

static const Texture* s_lastBound = nullptr;

static int nextPow2(int v) {
    int p = 1;
    while (p < v)
        p <<= 1;
    return p;
}

unsigned int g_textureBindFailures = 0;
char g_textureLastFailed[80] = "";

unsigned int g_textureLoadFailures = 0;
const char*  g_textureFailReason = "";

static char  s_failReason[64] = "";
unsigned int g_textureFailHeapUsed = 0;
unsigned int g_textureFailHeapBig  = 0;

static unsigned int probeLargestBlock(void) {

    for (unsigned int sz = 1u << 24; sz >= 4096u; sz >>= 1) {
        void* volatile p = malloc(sz);
        if (p) { free(p); return sz; }
    }
    return 0;
}

static char s_failed[32][80];
static int  s_failedCount = 0;
static bool alreadyFailed(const char* path) {
    for (int i = 0; i < s_failedCount; i++)
        if (strcmp(s_failed[i], path) == 0) return true;
    return false;
}
void textureForgetFailures() { s_failedCount = 0; }

static void markFailed(const char* path, const char* why, bool optional = false) {
    if (optional) return;
    g_textureLoadFailures++;
    {
#if defined(PLATFORM_PC) && !defined(PLATFORM_ANDROID)
        struct mallinfo2 mi = mallinfo2();
#else
        struct mallinfo mi = mallinfo();
#endif
        g_textureFailHeapUsed = (unsigned int)mi.uordblks;
        g_textureFailHeapBig  = probeLargestBlock();
    }
    std::strncpy(s_failReason, why && why[0] ? why : "?", sizeof(s_failReason) - 1);
    s_failReason[sizeof(s_failReason) - 1] = 0;
    g_textureFailReason = s_failReason;

    char failed[80];
    std::strncpy(failed, path, sizeof(failed) - 1);
    failed[sizeof(failed) - 1] = 0;

    static char s_log[32][192];
    static int  s_logN = 0;
    if (s_logN < 32)
        snprintf(s_log[s_logN++], sizeof(s_log[0]), "%s | %s | heap big %uK used %uK\n", failed,
                 s_failReason, g_textureFailHeapBig / 1024, g_textureFailHeapUsed / 1024);
    if (FILE* f = fopen(assetPath("tex_fail.txt"), "w")) {
        for (int i = 0; i < s_logN; i++) fputs(s_log[i], f);
        fclose(f);
    }

    std::strncpy(g_textureLastFailed, failed, sizeof(g_textureLastFailed) - 1);
    g_textureLastFailed[sizeof(g_textureLastFailed) - 1] = 0;
    if (s_failedCount >= (int)(sizeof(s_failed) / sizeof(s_failed[0]))) return;
    snprintf(s_failed[s_failedCount], sizeof(s_failed[0]), "%s", failed);
    s_failedCount++;
}

static inline unsigned short pack16(const unsigned char* s, int psm) {
    if (psm == TEX_FMT_4444)
        return (unsigned short)(((s[3] >> 4) << 12) | ((s[2] >> 4) << 8) |
                                ((s[1] >> 4) << 4)  |  (s[0] >> 4));
    if (psm == TEX_FMT_5551)
        return (unsigned short)(((s[3] >> 7) << 15) | ((s[2] >> 3) << 10) |
                                ((s[1] >> 3) << 5)  |  (s[0] >> 3));

    return (unsigned short)(((s[2] >> 3) << 11) | ((s[1] >> 2) << 5) | (s[0] >> 3));
}

#if defined(PLATFORM_WII) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX) || defined(PLATFORM_PSP) || \
    (defined(PLATFORM_PS2) && !defined(ALLOC_TRACE))
#define TEX_BORROW 1
#endif
#if TEX_BORROW
void* chunkMeshBorrow(size_t n);
void chunkMeshFree(void* p);
#endif
static void* texAlloc(bool wantVram, size_t bytes, bool* gotVram) {
#if !TEXTURE_USE_VRAM
    wantVram = false;
#endif
    if (wantVram) {
        if (void* v = g_renderer.TextureMemAlloc((unsigned int)bytes)) { *gotVram = true; return v; }
    }
    *gotVram = false;
    void* p = memalign(64, bytes);
#if TEX_BORROW
    if (!p) p = chunkMeshBorrow(bytes);
#endif
    return p;
}

static void texFree(bool vram, void* p) {
    if (!p) return;
    if (vram) g_renderer.TextureMemFree(p);
    else {
        g_renderer.TextureForget(p);
#if TEX_BORROW
        chunkMeshFree(p);
#else
        free(p);
#endif
    }
}

struct PreFile { char path[96]; unsigned char* data; unsigned int size; };
static PreFile* s_pre = 0;
static int s_preN = 0, s_preCap = 0;

static PreFile* preFind(const char* path) {

    if (const char* rel = strstr(path, "data/images/")) path = rel;
    for (int i = 0; i < s_preN; i++) if (strcmp(s_pre[i].path, path) == 0) return &s_pre[i];
    return 0;
}

int texturePreloadDir(const char* dir, int most) {
    DIR* d = opendir(dir);
    if (!d) return 0;
    int got = 0;
#if PROF
    const unsigned int t0 = sysTimeUs();
    unsigned long bytes = 0;
#endif
    for (struct dirent* e; got < most && (e = readdir(d)) != 0;) {
        const size_t n = strlen(e->d_name);
        if (n < 5 || strcmp(e->d_name + n - 4, ".png") != 0) continue;
        char path[96];
        if (snprintf(path, sizeof path, "%s/%s", dir, e->d_name) >= (int)sizeof path) continue;
        if (preFind(path)) continue;
        FILE* fp = fopen(path, "rb");
        if (!fp) continue;
        fseek(fp, 0, SEEK_END);
        const long size = ftell(fp);
        fseek(fp, 0, SEEK_SET);
        unsigned char* data = size > 0 ? (unsigned char*)malloc((size_t)size) : 0;
        const bool ok = data && fread(data, 1, (size_t)size, fp) == (size_t)size;
        fclose(fp);
        if (!ok) { free(data); continue; }
        if (s_preN == s_preCap) {
            const int cap = s_preCap ? s_preCap * 2 : 32;
            PreFile* grown = (PreFile*)realloc(s_pre, (size_t)cap * sizeof(PreFile));
            if (!grown) { free(data); break; }
            s_pre = grown; s_preCap = cap;
        }
        PreFile& p = s_pre[s_preN++];
        snprintf(p.path, sizeof p.path, "%s", path);
        p.data = data; p.size = (unsigned int)size;
        got++;
#if PROF
        bytes += (unsigned long)size;
#endif
    }
    closedir(d);
#if PROF
    if (most > 1) texLoadLog("preload %s: %d files %lu KB read in %u ms\n", dir, got, bytes / 1024, (sysTimeUs() - t0) / 1000u);
#endif
    return got;
}

static char s_packDir[256];
void textureSetPack(const char* dir) { snprintf(s_packDir, sizeof s_packDir, "%s", dir ? dir : ""); }
const char* textureGetPack() { return s_packDir; }
static const char* packPath(const char* path, char* buf, size_t n) {
    const char* rest = s_packDir[0] ? strstr(path, "data/images/") : 0;
    if (!rest) return path;
    snprintf(buf, n, "%s/images/%s", s_packDir, rest + 12);
    FILE* f = fopen(buf, "rb");
    if (!f) return path;
    fclose(f);
    return buf;
}

struct TexSrc { Texture* t; int level, w, h; char asked[160]; char read[160]; };
static TexSrc* s_src = 0;
static int s_srcN = 0, s_srcCap = 0;
static int s_texGen = 0;
int textureGeneration() { return s_texGen; }

static void srcRemember(Texture* t, int level, int w, int h, const char* asked, const char* read) {
    if (!strstr(asked, "data/images/") || strlen(asked) >= sizeof(s_src[0].asked)) return;
    TexSrc* e = 0;
    for (int i = 0; i < s_srcN && !e; i++) if (s_src[i].t == t && s_src[i].level == level) e = &s_src[i];
    if (!e) {
        if (s_srcN == s_srcCap) {
            const int cap = s_srcCap ? s_srcCap * 2 : 64;
            TexSrc* grown = (TexSrc*)realloc(s_src, (size_t)cap * sizeof(TexSrc));
            if (!grown) return;
            s_src = grown; s_srcCap = cap;
        }
        e = &s_src[s_srcN++];
    }
    e->t = t; e->level = level; e->w = w; e->h = h;
    snprintf(e->asked, sizeof e->asked, "%s", asked);
    snprintf(e->read, sizeof e->read, "%s", read);
}
static void srcForget(Texture* t) {
    for (int i = 0; i < s_srcN;) {
        if (s_src[i].t == t) s_src[i] = s_src[--s_srcN];
        else i++;
    }
}

static bool textureLoadPsmRaw(const char* path, Texture* out, int psm, bool wantVram,
                              bool optional, unsigned int offset,
                              const unsigned char* mem, unsigned int memSize);
static bool textureLoadPsm(const char* path, Texture* out, int psm, bool wantVram = false,
                           bool optional = false, unsigned int offset = 0,
                           const unsigned char* mem = 0, unsigned int memSize = 0) {
    char packBuf[320];
    const char* read = (!mem && offset == 0) ? packPath(path, packBuf, sizeof packBuf) : path;
    const bool ok = textureLoadPsmRaw(read, out, psm, wantVram, optional, offset, mem, memSize);
    if (ok && !mem && offset == 0) srcRemember(out, -1, out->realW, out->realH, path, read);
    return ok;
}

static bool textureLoadPsmRaw(const char* path, Texture* out, int psm, bool wantVram,
                              bool optional, unsigned int offset,
                              const unsigned char* mem, unsigned int memSize) {
#if TEXTURE_FORCE_8888
    psm = TEX_FMT_8888;
#endif
    if (alreadyFailed(path)) { memset(out, 0, sizeof(*out)); return false; }
    if (!mem && offset == 0 && s_preN) {
        if (PreFile* pf = preFind(path)) {
            PreFile taken = *pf;
            *pf = s_pre[--s_preN];
            const bool ok = textureLoadPsmRaw(path, out, psm, wantVram, optional, 0, taken.data, taken.size);
            free(taken.data);
            return ok;
        }
    }

    memset(out, 0, sizeof(*out));
#if PROF
    const unsigned int tLoad0 = sysTimeUs();
#endif

    int w = 0, h = 0;
    PngReader* png = mem ? pngOpenMem(mem + offset, memSize, &w, &h) : pngOpenAt(path, offset, &w, &h);
    if (!png) {

        markFailed(path, g_pngLastError[0] ? g_pngLastError : "open", optional);
        return false;
    }

    int texW = nextPow2(w);
    int texH = nextPow2(h);
#if defined(PLATFORM_WII)

    if (psm == TEX_FMT_5650) { texW = (w + 7) & ~7; texH = (h + 7) & ~7; }
#endif

    const bool is16 = (psm == TEX_FMT_4444 || psm == TEX_FMT_5551 || psm == TEX_FMT_5650);
    const size_t bpp = is16 ? 2 : 4;
    const size_t bytes = (size_t)texW * texH * bpp;

    void* data = texAlloc(wantVram, bytes, &out->vram);
    if (!data) {

        pngClose(png);
        markFailed(path, "mem", optional);
        return false;
    }
    memset(data, 0, bytes);

    unsigned char* row = (unsigned char*)malloc((size_t)w * 4);
    if (!row) {
        texFree(out->vram, data);
        pngClose(png);
        markFailed(path, "row", optional);
        return false;
    }
    for (int y = 0; y < h; y++) {
        if (!pngReadRow(png, row)) {

            free(row);
            texFree(out->vram, data);
            pngClose(png);
            markFailed(path, g_pngLastError[0] ? g_pngLastError : "decode", optional);
            return false;
        }
        if (is16) {
            const unsigned char* s = row;
            unsigned short* d = (unsigned short*)data + (size_t)y * texW;
            for (int x = 0; x < w; x++, s += 4)
                d[x] = pack16(s, psm);
        } else {
            memcpy((unsigned char*)data + (size_t)y * texW * 4, row, (size_t)w * 4);
        }
    }
    free(row);
    pngClose(png);

    dcacheFlush(data, bytes);

    out->realW = w;
    out->realH = h;
    out->texW = texW;
    out->texH = texH;
    out->data = data;
    out->psm  = psm;
#if PROF
    texLoadLog("%s %dx%d fmt%d %s %u ms\n", path, w, h, psm, mem ? "decode" : "read+decode",
               (sysTimeUs() - tLoad0) / 1000u);
#endif
    return true;
}

bool textureLoad(const char* path, Texture* out) {
    return textureLoadPsm(path, out, TEX_FMT_8888);
}

bool textureLoad4444(const char* path, Texture* out) {
    return textureLoadPsm(path, out, TEX_FMT_4444);
}

bool textureLoad16(const char* path, Texture* out, int psm) {
    return textureLoadPsm(path, out, psm);
}

bool textureLoad16Optional(const char* path, Texture* out, int psm) {
    return textureLoadPsm(path, out, psm, false, true);
}

bool textureLoad16At(const char* path, unsigned int offset, Texture* out, int psm) {
    return textureLoadPsm(path, out, psm, false, true, offset);
}

bool textureLoad16Mem(const char* name, const unsigned char* mem, unsigned int offset, unsigned int size,
                      Texture* out, int psm) {
    return textureLoadPsm(name, out, psm, false, true, offset, mem, size);
}

bool textureLoadVram(const char* path, Texture* out, int psm) {
    return textureLoadPsm(path, out, psm, true);
}

void textureFree(Texture* tex) {

    if (tex == s_lastBound) s_lastBound = 0;
    srcForget(tex);

    texFree(tex->vram, tex->data);
    for (int i = 0; i < tex->mipCount; i++)
        texFree(tex->vram, tex->mip[i]);
    memset(tex, 0, sizeof(*tex));
}

bool textureLoadMipLevel(Texture* tex, int level, const char* path) {
    if (level < 0 || level >= TEXTURE_MAX_MIPS) return false;
    int w = 0, h = 0;
    char packBuf[320];
    const char* read = packPath(path, packBuf, sizeof packBuf);
    PngReader* png = pngOpen(read, &w, &h);
    if (!png) return false;

    bool gotVram = false;
    void* data = texAlloc(tex->vram, (size_t)w * h * 4, &gotVram);
    if (!data) { pngClose(png); return false; }

    if (tex->vram && !gotVram) { texFree(false, data); pngClose(png); return false; }

    for (int y = 0; y < h; y++)
        if (!pngReadRow(png, (unsigned char*)data + (size_t)y * w * 4)) {
            texFree(gotVram, data);
            pngClose(png); return false;
        }
    pngClose(png);
    dcacheFlush(data, (size_t)w * h * 4);

    texFree(tex->vram, tex->mip[level]);
    tex->mip[level] = data;
    if (level + 1 > tex->mipCount) tex->mipCount = level + 1;
    srcRemember(tex, level, w, h, path, read);
    return true;
}

static bool decodeInto(void* dst, int dstW, int psm, const char* path, int w, int h) {
    int pw = 0, ph = 0;
    PngReader* png = pngOpen(path, &pw, &ph);
    if (!png) return false;
    if (pw != w || ph != h) { pngClose(png); return false; }
    unsigned char* row = (unsigned char*)malloc((size_t)w * 4);
    if (!row) { pngClose(png); return false; }
    const bool is16 = (psm == TEX_FMT_4444 || psm == TEX_FMT_5551 || psm == TEX_FMT_5650);
    bool ok = true;
    for (int y = 0; y < h && ok; y++) {
        if (!pngReadRow(png, row)) { ok = false; break; }
        if (is16) {
            const unsigned char* s = row;
            unsigned short* d = (unsigned short*)dst + (size_t)y * dstW;
            for (int x = 0; x < w; x++, s += 4) d[x] = pack16(s, psm);
        } else {
            memcpy((unsigned char*)dst + (size_t)y * dstW * 4, row, (size_t)w * 4);
        }
    }
    free(row);
    pngClose(png);
    dcacheFlush(dst, (size_t)dstW * h * (is16 ? 2 : 4));
    return ok;
}

int textureVerifyLoaded(int* fromPack, int* checked, void (*log)(const char*)) {
    int bad = 0;
    *fromPack = *checked = 0;
    for (int i = 0; i < s_srcN; i++) {
        const TexSrc& e = s_src[i];
        if (e.t->swizzled) continue;
        char buf[320];
        const char* want = packPath(e.asked, buf, sizeof buf);
        const void* px = e.level < 0 ? e.t->data : (e.level < e.t->mipCount ? e.t->mip[e.level] : 0);
        if (!px) continue;
        const int stride = e.level < 0 ? e.t->texW : e.w;
        const int psm = e.level < 0 ? e.t->psm : TEX_FMT_8888;
        const bool is16 = (psm == TEX_FMT_4444 || psm == TEX_FMT_5551 || psm == TEX_FMT_5650);
        const bool terrain = strstr(e.asked, "data/images/terrain") != 0;
        const int animX = terrain ? (e.level < 0 ? 13 * 16 : (13 * 16) >> (e.level + 1)) : e.w;
        int pw = 0, ph = 0, diff = 0;
        PngReader* png = pngOpen(want, &pw, &ph);
        unsigned char* row = png ? (unsigned char*)malloc((size_t)pw * 4) : 0;
        if (!png || !row || pw != e.w || ph != e.h) diff = -1;
        for (int y = 0; diff >= 0 && y < e.h; y++) {
            if (!pngReadRow(png, row)) { diff = -1; break; }
            for (int x = 0; x < e.w && x < animX; x++) {
                const unsigned char* sp = row + x * 4;
                if (sp[3] == 0) continue;
                if (is16) diff += ((const unsigned short*)px)[(size_t)y * stride + x] != pack16(sp, psm);
                else diff += memcmp((const unsigned char*)px + ((size_t)y * stride + x) * 4, sp, 4) != 0;
            }
        }
        free(row);
        if (png) pngClose(png);
        (*checked)++;
        if (want != e.asked) (*fromPack)++;
        if (diff) {
            bad++;
            char msg[400];
            snprintf(msg, sizeof msg, "  MISMATCH %s (level %d): %d texels%s", want, e.level, diff,
                     diff < 0 ? " (could not read)" : "");
            if (log) log(msg);
        }
    }
    return bad;
}

int textureReloadForPack() {
    int changed = 0;
    for (int i = 0; i < s_srcN; i++) {
        TexSrc& e = s_src[i];
        char buf[320];
        const char* now = packPath(e.asked, buf, sizeof buf);
        if (strcmp(now, e.read) == 0 || e.t->swizzled) continue;
        void* dst = e.level < 0 ? e.t->data : (e.level < e.t->mipCount ? e.t->mip[e.level] : 0);
        if (!dst) continue;
        const int dstW = e.level < 0 ? e.t->texW : e.w;
        const int psm = e.level < 0 ? e.t->psm : TEX_FMT_8888;
        if (!decodeInto(dst, dstW, psm, now, e.w, e.h)) continue;
        snprintf(e.read, sizeof e.read, "%s", now);
        changed++;
    }
    if (changed) { s_texGen++; s_lastBound = 0; }
    return changed;
}

static void downsample2x(const unsigned char* src, int srcW, int srcH, unsigned char* dst) {
    int dstW = srcW / 2, dstH = srcH / 2;
    for (int y = 0; y < dstH; y++) {
        const unsigned char* row0 = src + (size_t)(y * 2)     * srcW * 4;
        const unsigned char* row1 = src + (size_t)(y * 2 + 1) * srcW * 4;
        unsigned char* out = dst + (size_t)y * dstW * 4;
        for (int x = 0; x < dstW; x++) {
            const unsigned char* p[4] = {
                row0 + (size_t)(x * 2)     * 4, row0 + (size_t)(x * 2 + 1) * 4,
                row1 + (size_t)(x * 2)     * 4, row1 + (size_t)(x * 2 + 1) * 4
            };
            int aSum = p[0][3] + p[1][3] + p[2][3] + p[3][3];
            unsigned char* o = out + x * 4;
            if (aSum == 0) {
                o[0] = o[1] = o[2] = o[3] = 0;
                continue;
            }
            for (int c = 0; c < 3; c++) {
                int wsum = p[0][c] * p[0][3] + p[1][c] * p[1][3] + p[2][c] * p[2][3] + p[3][c] * p[3][3];
                o[c] = (unsigned char)(wsum / aSum);
            }

            bool pureCutout = (p[0][3] == 0 || p[0][3] == 255) && (p[1][3] == 0 || p[1][3] == 255) &&
                              (p[2][3] == 0 || p[2][3] == 255) && (p[3][3] == 0 || p[3][3] == 255);
            o[3] = pureCutout ? (unsigned char)255 : (unsigned char)((aSum + 2) / 4);
        }
    }
}

static void bleedLevel(unsigned int* px, int w, int h, int tile) {
    if (!px || tile < 1) return;
    unsigned int* tmp = (unsigned int*)malloc((size_t)w * h * 4);
    if (!tmp) return;
    for (int pass = 0; pass < 2; pass++) {
        memcpy(tmp, px, (size_t)w * h * 4);
        bool changed = false;
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                unsigned int c = leTexel(tmp[y * w + x]);
                if (c >> 24) continue;
                if (c & 0x00FFFFFFu) continue;
                const int tx = x - x % tile, ty = y - y % tile;
                unsigned int r = 0, g = 0, b = 0, n = 0;
                for (int dy = -1; dy <= 1; dy++)
                    for (int dx = -1; dx <= 1; dx++) {
                        const int nx = x + dx, ny = y + dy;
                        if ((!dx && !dy) || nx < tx || ny < ty || nx >= tx + tile || ny >= ty + tile) continue;
                        const unsigned int q = leTexel(tmp[ny * w + nx]);
                        if (!(q >> 24) && !(q & 0x00FFFFFFu)) continue;
                        r += q & 0xFF; g += (q >> 8) & 0xFF; b += (q >> 16) & 0xFF; n++;
                    }
                if (!n) continue;
                r /= n; g /= n; b /= n;
                if (!r && !g && !b) r = 1;
                px[y * w + x] = leTexel(r | (g << 8) | (b << 16));
                changed = true;
            }
        if (!changed) break;
    }
    free(tmp);
    dcacheFlush(px, (size_t)w * h * 4);
}

void textureBleedTransparent(Texture* tex, int tile) {
    if (!tex || tex->psm != TEX_FMT_8888 || tex->swizzled) return;
    int w = tex->texW, h = tex->texH;
    bleedLevel((unsigned int*)tex->data, w, h, tile);
    for (int i = 0; i < tex->mipCount; i++) {
        w /= 2; h /= 2; tile /= 2;
        bleedLevel((unsigned int*)tex->mip[i], w, h, tile);
    }
}

void textureGenMips(Texture* tex, int minSize) {
    if (minSize < 1) minSize = 1;
    int w = tex->texW, h = tex->texH;
    int i = 0;
    const unsigned char* src = (const unsigned char*)tex->data;
    while (w / 2 >= minSize && h / 2 >= minSize && i < TEXTURE_MAX_MIPS) {
        int dstW = w / 2, dstH = h / 2;
        if (!tex->mip[i]) {
            bool gotVram = false;
            tex->mip[i] = texAlloc(tex->vram, (size_t)dstW * dstH * 4, &gotVram);
            if (!tex->mip[i]) break;

            if (tex->vram && !gotVram) { texFree(false, tex->mip[i]); tex->mip[i] = 0; break; }
        }
        downsample2x(src, w, h, (unsigned char*)tex->mip[i]);
        dcacheFlush(tex->mip[i], (size_t)dstW * dstH * 4);
        src = (const unsigned char*)tex->mip[i];
        w = dstW; h = dstH;
        i++;
    }
    tex->mipCount = i;
}

static void swizzleBlock(void* dst, const void* src, int rowBytes, int height) {
    int wBlocks = rowBytes / 16;
    int hBlocks = height / 8;
    int srcPitch = (rowBytes - 16) / 4;
    int srcRow = rowBytes * 8;

    const unsigned char* ysrc = (const unsigned char*)src;
    unsigned int* out = (unsigned int*)dst;

    for (int by = 0; by < hBlocks; by++) {
        const unsigned char* xsrc = ysrc;
        for (int bx = 0; bx < wBlocks; bx++) {
            const unsigned int* s = (const unsigned int*)xsrc;
            for (int j = 0; j < 8; j++) {
                *out++ = *s++;
                *out++ = *s++;
                *out++ = *s++;
                *out++ = *s++;
                s += srcPitch;
            }
            xsrc += 16;
        }
        ysrc += srcRow;
    }
}

static void swizzleLevelInPlace(void** dataPtr, int w, int h, int bpp) {
    int rowBytes = w * bpp;
    size_t size = (size_t)rowBytes * h;
    void* tmp = memalign(16, size);
    if (!tmp) return;
    swizzleBlock(tmp, *dataPtr, rowBytes, h);
    memcpy(*dataPtr, tmp, size);
    free(tmp);
    dcacheFlush(*dataPtr, size);
}

void textureSwizzle(Texture* tex) {
    if (tex->swizzled || !tex->data) return;
    const int bpp = (tex->psm == TEX_FMT_8888) ? 4 : (tex->psm == TEX_FMT_T8) ? 1 : 2;
    if ((tex->texW * bpp) % 16 || tex->texH % 8) return;
    swizzleLevelInPlace(&tex->data, tex->texW, tex->texH, bpp);
    int w = tex->texW, h = tex->texH;
    for (int i = 0; i < tex->mipCount; i++) {
        w /= 2; h /= 2;
        if (tex->mip[i] && (w * bpp) % 16 == 0 && h % 8 == 0) swizzleLevelInPlace(&tex->mip[i], w, h, bpp);
    }
    tex->swizzled = true;
}

void textureSwizzleBandInto(Texture* tex, int yTop, int bandH, const void* linearBandRGBA) {
    int rowBytes = tex->texW * 4;
    int blockX = rowBytes / 16;
    size_t bandSize = (size_t)rowBytes * bandH;
    void* tmp = memalign(16, bandSize);
    if (!tmp) return;
    swizzleBlock(tmp, linearBandRGBA, rowBytes, bandH);
    size_t offset = (size_t)(yTop / 8) * blockX * 128;
    memcpy((unsigned char*)tex->data + offset, tmp, bandSize);
    free(tmp);
    dcacheFlush((unsigned char*)tex->data + offset, bandSize);
}

void textureBindLastBoundReset() { s_lastBound = nullptr; }

static float s_mipBias = -1.5f;

void textureMipAuto() { g_renderer.StateSetTextureLodAuto(s_mipBias); }

void textureBind(const Texture* tex) {

    if (!tex || !tex->data || tex->texW <= 0 || tex->texH <= 0) {
        g_textureBindFailures++;
        s_lastBound = 0;
        g_renderer.StateSetTextureEnable(false);
        return;
    }

    if (tex != s_lastBound) {
    s_lastBound = tex;

    g_renderer.TextureSetFormat(tex->psm, tex->mipCount, tex->swizzled);
    g_renderer.TextureSetLevel(0, tex->texW, tex->texH, tex->texW, tex->data);
    int w = tex->texW, h = tex->texH;
    for (int i = 0; i < tex->mipCount; i++) {
        w /= 2; h /= 2;
        g_renderer.TextureSetLevel(i + 1, w, h, w, tex->mip[i]);
    }
    }

    {
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);

    g_renderer.StateSetTextureFilter(tex->mipCount ? Renderer::TEXFILTER_NEAREST_MIPMAP_LINEAR : Renderer::TEXFILTER_NEAREST, Renderer::TEXFILTER_NEAREST);

    if (tex->mipCount) g_renderer.StateSetTextureLodAuto(s_mipBias);
    else               g_renderer.StateSetTextureLodConst(0.0f);
    g_renderer.StateSetTextureWrap(true);
    }
    g_renderer.StateSetTextureEnable(true);

    g_renderer.TextureFlush();
}

void textureBindNoMip(const Texture* tex) {
    if (!tex || !tex->data || tex->texW <= 0 || tex->texH <= 0) {
        g_textureBindFailures++;
        textureBindLastBoundReset();
        g_renderer.StateSetTextureEnable(false);
        return;
    }
    textureBindLastBoundReset();
    g_renderer.TextureSetFormat(tex->psm, 0, tex->swizzled);
    g_renderer.TextureSetLevel(0, tex->texW, tex->texH, tex->texW, tex->data);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST, Renderer::TEXFILTER_NEAREST);
    g_renderer.StateSetTextureLodConst(0.0f);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetTextureEnable(true);
    g_renderer.TextureFlush();
}
