#include "util/endian.h"
#include "client/renderer/water_anim.h"
#include "platform/dcache.h"
#include "gpu/texture.h"
#include "platform/time.h"
#include <cmath>
#include <cstdlib>
#include <cstdio>

extern Texture g_terrain;
extern bool    g_haveTerrain;

#include "client/renderer/liquid_frames.h"

#if defined(PLATFORM_WII) || defined(PLATFORM_3DS)

void renderGxTexelsWritten(const void* px, int x, int y, int w, int h);
#endif

#if defined(PLATFORM_3DS)
bool renderC3dTiles(const void* px, int x, int y, int size, unsigned int* store, bool save);
#endif
namespace {
struct Flipbook {
    int col, row, size, nSeq;
    const unsigned char (*seq)[2];
    const unsigned int* pal;
    const unsigned char* px;
    int pos, sub, shown;

    Texture pack;
    int packFrames, packSeqN;
    unsigned char packSeq[128][2];
};
#define BOOK(c, r, sz, N) { c, r, sz, (int)(sizeof(N##_SEQ) / sizeof(N##_SEQ[0])), N##_SEQ, N##_PAL, N##_PX, 0, 0, -1, {}, 0, 0, {} }
Flipbook s_books[5] = {
    BOOK(13, 12, 16, WATER), BOOK(14, 12, 32, WATER_FLOW),
    BOOK(13, 14, 16, LAVA),  BOOK(14, 14, 32, LAVA_FLOW),
    BOOK(14, 0, 16, PORTAL),
};
#undef BOOK

static unsigned int crispBlend(unsigned int c0, unsigned int c1) {
    int a0 = (c0 >> 24) & 0xFF, a1 = (c1 >> 24) & 0xFF;
    unsigned int a = 255;
    if (a0 + a1 < 255) { a = 0; a0 = 1; a1 = 1; }
    else if (a0 > a1)  { a0 = 255; a1 = 1; }
    else               { a0 = 1; a1 = 255; }
    unsigned int out = a << 24;

    const int sh = a0 + a1 == 2 ? 1 : 8;
    for (int ch = 0; ch < 24; ch += 8)
        out |= (unsigned int)((((c0 >> ch) & 0xFF) * a0 + ((c1 >> ch) & 0xFF) * a1) >> sh) << ch;
    return out;
}

#if defined(PLATFORM_3DS)
unsigned int* s_ready[5][128];
bool frameTiles(const Flipbook& b, unsigned int* store, bool save) {
    for (int l = 0; l <= 2; l++) {
        const int size = b.size >> l;
        if (!renderC3dTiles(l ? g_terrain.mip[l - 1] : g_terrain.data, b.col * (16 >> l), b.row * (16 >> l), size, store, save)) return false;
        store += size * size;
    }
    return true;
}
#endif
void blitFrame(const Flipbook& b, int frame) {
#if defined(PLATFORM_3DS)
    unsigned int** const ready = frame < 128 ? &s_ready[&b - s_books][frame] : 0;
    if (ready && *ready && frameTiles(b, *ready, false)) return;
#endif
    const unsigned char* src = b.px + frame * b.size * b.size;
    unsigned int* base = (unsigned int*)g_terrain.data;
    if (!base) return;
    const int x0 = b.col * 16, y0 = b.row * 16;
    if (b.packFrames) {
        const unsigned int* f = (const unsigned int*)b.pack.data + frame * b.size * b.pack.texW;
        for (int y = 0; y < b.size; y++)
            for (int x = 0; x < b.size; x++)
                base[(y0 + y) * g_terrain.texW + x0 + x] = f[y * b.pack.texW + x];
    } else
    for (int y = 0; y < b.size; y++)
        for (int x = 0; x < b.size; x++)
            base[(y0 + y) * g_terrain.texW + x0 + x] = leTexel(b.pal[src[y * b.size + x]]);
    for (int level = 1; level <= 2; level++) {
        const unsigned int* up = (const unsigned int*)(level == 1 ? g_terrain.data : g_terrain.mip[level - 2]);
        unsigned int* dst = (unsigned int*)g_terrain.mip[level - 1];
        if (!up || !dst) break;
        const int upStride = g_terrain.texW >> (level - 1), stride = g_terrain.texW >> level;
        const int s = b.size >> level;
        const int lx = b.col * (16 >> level), ly = b.row * (16 >> level);
        for (int y = 0; y < s; y++)
            for (int x = 0; x < s; x++) {
                const unsigned int* p = up + (2 * (ly + y)) * upStride + 2 * (lx + x);
                dst[(ly + y) * stride + lx + x] =
                    leTexel(crispBlend(crispBlend(leTexel(p[0]), leTexel(p[1])),
                                       crispBlend(leTexel(p[upStride + 1]), leTexel(p[upStride]))));
            }
    }
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS)
    for (int l = 0; l <= 2; l++)
        renderGxTexelsWritten(l ? g_terrain.mip[l - 1] : g_terrain.data, x0 >> l, y0 >> l, b.size >> l, b.size >> l);
#endif
#if defined(PLATFORM_3DS)
    if (ready && !*ready && (*ready = (unsigned int*)malloc(b.size * b.size * 21 / 16 * 4)) && !frameTiles(b, *ready, true)) {
        free(*ready);
        *ready = 0;
    }
#endif
}

bool cycle(Flipbook& b) {
    const unsigned char (*seq)[2] = b.packFrames ? b.packSeq : b.seq;
    const int n = b.packFrames ? b.packSeqN : b.nSeq;
    if (b.shown < 0) { b.pos = b.sub = 0; b.shown = seq[0][0]; blitFrame(b, b.shown); return true; }
    if (++b.sub < seq[b.pos][1]) return false;
    b.sub = 0;
    b.pos = (b.pos + 1) % n;
    const int f = seq[b.pos][0];
    if (f == b.shown) return false;
    b.shown = f;
    blitFrame(b, f);
    return true;
}
}

void liquidsReloadPack() {
    static const char* const kNames[5] = { "water", "water_flow", "lava", "lava_flow", "portal" };
    const char* dir = textureGetPack();
    for (int i = 0; i < 5; i++) {
        Flipbook& b = s_books[i];
        if (b.packFrames) { textureFree(&b.pack); b.packFrames = 0; }
#if defined(PLATFORM_3DS)
        for (unsigned int*& r : s_ready[i]) { free(r); r = 0; }
#endif
        b.shown = -1;
        if (!dir || !*dir) continue;
        char path[320];
        snprintf(path, sizeof path, "%s/images/anim/%s.png", dir, kNames[i]);
        Texture t = {};
        if (!textureLoad(path, &t)) continue;
        const int frames = t.realW == b.size ? t.realH / b.size : 0;
        if (frames <= 0) { textureFree(&t); continue; }
        b.pack = t;
        b.packSeqN = 0;
        snprintf(path, sizeof path, "%s/images/anim/%s.txt", dir, kNames[i]);
        if (FILE* f = fopen(path, "rb")) {
            int fr, ticks, c;
            while (b.packSeqN < 128 && fscanf(f, " %d", &fr) == 1) {
                ticks = 1;
                if ((c = fgetc(f)) == '*') { if (fscanf(f, "%d", &ticks) != 1) ticks = 1; c = fgetc(f); }
                if (fr >= 0 && fr < frames) {
                    b.packSeq[b.packSeqN][0] = (unsigned char)fr;
                    b.packSeq[b.packSeqN][1] = (unsigned char)(ticks < 1 ? 1 : ticks > 255 ? 255 : ticks);
                    b.packSeqN++;
                }
                if (c != ',' && c != '\n' && c != '\r' && c != ' ') break;
            }
            fclose(f);
        }
        if (b.packSeqN == 0)
            for (; b.packSeqN < frames && b.packSeqN < 128; b.packSeqN++) {
                b.packSeq[b.packSeqN][0] = (unsigned char)b.packSeqN;
                b.packSeq[b.packSeqN][1] = 1;
            }
        b.packFrames = frames;
    }
}

static float fireBufA[2][16 * 20];
static float fireBufB[2][16 * 20];
static float* fireCurrent[2] = { fireBufA[0], fireBufA[1] };
static float* fireNext[2]    = { fireBufB[0], fireBufB[1] };

static float mthRandom() {
    return (float)rand() / (float)RAND_MAX;
}

void animateWaterTexture() {
    static float timer = 0.0f;

    float now = gameSeconds();
    if (now - timer < 0.05f) return;
    timer = now;

    if (!g_haveTerrain) return;

    unsigned int* texPixels = (unsigned int*)g_terrain.data;
    int texW = g_terrain.texW;

    bool liquids = false;
    for (int i = 0; i < 4; i++) liquids |= cycle(s_books[i]);
    const bool portal = cycle(s_books[4]);

    for (int f = 0; f < 2; f++) {
        float* cur = fireCurrent[f];
        float* nxt = fireNext[f];

        const float K = 1.0f / (24.0f * 1.06f);
        for (int y = 0; y < 19; y++) {
            const float* a = cur + y * 16; const float* b = a + 16;
            float* o = nxt + y * 16;
            float left = 0.0f, mid = a[0] + b[0];
            for (int x = 0; x < 16; x++) {
                const float right = x < 15 ? a[x + 1] + b[x + 1] : 0.0f;
                o[x] = (b[x] * 18.0f + left + mid + right) * K;
                left = mid; mid = right;
            }
        }
        for (int x = 0; x < 16; x++)
            nxt[x + 19 * 16] = mthRandom() * mthRandom() * mthRandom() * 4.0f +
                               mthRandom() * 0.1f + 0.2f;
        float* tmp = fireNext[f]; fireNext[f] = fireCurrent[f]; fireCurrent[f] = tmp;
    }

    for (int f = 0; f < 2; f++) {
        float* cur = fireCurrent[f];
#if defined(PLATFORM_3DS)

        static unsigned int heat[257];
        if (!heat[256])
            for (int i = 0; i <= 256; i++) {
                const float p = i / 256.0f, p2 = p * p, p4 = p2 * p2;
                heat[i] = (i < 128 ? 0u : 255u << 24) | (unsigned)(p4 * p4 * p2 * 255.0f) << 16 | (unsigned)(p2 * 255.0f) << 8 | (unsigned)(p * 155.0f + 100.0f);
            }
        for (int y = 0; y < 16; y++) {
            unsigned int* const o = texPixels + ((1 + f) * 16 + y) * texW + 15 * 16;
            for (int x = 0; x < 16; x++) {
                const int i = (int)(cur[y * 16 + x] * (1.8f * 256));
                o[x] = heat[i < 0 ? 0 : i > 256 ? 256 : i];
            }
        }
        continue;
#endif
        for (int i = 0; i < 256; i++) {
            int x = i % 16, y = i / 16;
            float fpow = cur[i] * 1.8f;
            if (fpow > 1.0f) fpow = 1.0f;
            if (fpow < 0.0f) fpow = 0.0f;
            int fr = (int)(fpow * 155.0f + 100.0f);
            int fg = (int)(fpow * fpow * 255.0f);
            int fb = (int)(fpow * fpow * fpow * fpow * fpow * fpow * fpow * fpow * fpow * fpow * 255.0f);
            int fa = (fpow < 0.5f) ? 0 : 255;
            unsigned int fireCol = ((unsigned)fa << 24) | ((unsigned)fb << 16) | ((unsigned)fg << 8) | (unsigned)fr;
            texPixels[((1 + f) * 16 + y) * texW + (15 * 16 + x)] = leTexel(fireCol);
        }
    }
#if defined(PLATFORM_WII) || defined(PLATFORM_3DS)
    renderGxTexelsWritten(texPixels, 15 * 16, 16, 16, 32);
    return;
#endif

    dcacheFlush(&texPixels[16 * texW], 32 * texW * sizeof(unsigned int));

    if (liquids || portal)
        for (int level = 0; level <= 2; level++) {
            void* px = level == 0 ? g_terrain.data : g_terrain.mip[level - 1];
            if (!px) continue;
            const int stride = g_terrain.texW >> level, rows = 16 >> level;
            if (liquids) dcacheFlush((unsigned int*)px + 12 * rows * stride, 4 * rows * stride * sizeof(unsigned int));
            if (portal)  dcacheFlush(px, rows * stride * sizeof(unsigned int));
        }
}
