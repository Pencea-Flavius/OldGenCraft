
#include "render/render_manager.h"
#include "platform/sys.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/renderer/render.h"
#include "world/level/tile/entity/end_portal_tile_entity.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "platform/path.h"
#include <cmath>
#include <malloc.h>
#include "platform/dcache.h"

extern Texture g_tunnel;
extern bool    g_haveTunnel;

static Texture s_particleField;
static unsigned int __attribute__((aligned(64))) s_greyClut[256];
static int s_particleFieldState = 0;

static void genT8Mips(Texture* t) {
    const unsigned char* src = (const unsigned char*)t->data;
    int w = t->texW, h = t->texH, i = 0;
    while (w / 2 >= 16 && h / 2 >= 8 && i < TEXTURE_MAX_MIPS) {
        const int dw = w / 2, dh = h / 2;
        unsigned char* d = (unsigned char*)memalign(64, (size_t)dw * dh);
        if (!d) break;
        for (int y = 0; y < dh; y++)
            for (int x = 0; x < dw; x++) {
                const unsigned char* a = src + (2 * y) * w + 2 * x;
                d[y * dw + x] = (unsigned char)((a[0] + a[1] + a[w] + a[w + 1] + 2) >> 2);
            }
        t->mip[i++] = d;
        src = d; w = dw; h = dh;
    }
    t->mipCount = i;
}

static void bindMipped(const Texture* t) {
    textureBindLastBoundReset();
    g_renderer.TextureSetFormat(t->psm, t->mipCount, t->swizzled);
    g_renderer.TextureSetLevel(0, t->texW, t->texH, t->texW, t->data);
    int w = t->texW, h = t->texH;
    for (int i = 0; i < t->mipCount; i++) { w /= 2; h /= 2; g_renderer.TextureSetLevel(i + 1, w, h, w, t->mip[i]); }
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST_MIPMAP_NEAREST, Renderer::TEXFILTER_NEAREST);
    g_renderer.StateSetTextureWrap(false);
    g_renderer.StateSetTextureEnable(true);
    g_renderer.TextureFlush();
}

static void setLod(const Texture* t, float uPerBlock, float d) {
    const float texelsPerPixel = uPerBlock * (float)t->texW * d / 194.0f;
    float lod = texelsPerPixel > 1.0f ? log2f(texelsPerPixel) : 0.0f;
    if (lod > (float)t->mipCount) lod = (float)t->mipCount;
    g_renderer.StateSetTextureLodConst(lod);
}

static bool loadParticleField() {
    Texture rgba;
    if (!textureLoad(assetPath("data/images/misc/particlefield.png"), &rgba) &&
        !textureLoad("data/images/misc/particlefield.png", &rgba)) return false;
    const int n = rgba.texW * rgba.texH;
    unsigned char* idx = (unsigned char*)memalign(64, (size_t)n);
    if (!idx) { textureFree(&rgba); return false; }
    const unsigned char* px = (const unsigned char*)rgba.data;
    for (int i = 0; i < n; i++) idx[i] = px[i * 4];
    s_particleField = rgba;
    s_particleField.data = idx;
    s_particleField.psm = TEX_FMT_T8;
    s_particleField.mipCount = 0;
    for (int i = 0; i < TEXTURE_MAX_MIPS; i++) s_particleField.mip[i] = 0;
    s_particleField.vram = false;
    s_particleField.swizzled = false;
    rgba.mipCount = 0;
    textureFree(&rgba);
    genT8Mips(&s_particleField);
    for (int v = 0; v < 256; v++) s_greyClut[v] = 0xFF000000u | (v << 16) | (v << 8) | v;
    dcacheFlush(s_greyClut, sizeof(s_greyClut));
    textureSwizzle(&s_particleField);
    return true;
}

namespace {
struct PortalVertex { float u, v; float x, y, z; };
}

static const int   FIRST_LAYER = 12;
static bool layerKept(int i) { return i < 2 || i >= FIRST_LAYER; }
static float keptGain() {
    float all = 0, kept = 0;
    for (int i = 2; i < 16; i++) { all += 1.0f / (17 - i); if (layerKept(i)) kept += 1.0f / (17 - i); }
    return all / kept;
}

void renderEndPortalTile(TheEndPortalTileEntity* e, float) {
    if (!g_haveTunnel) return;
    if (s_particleFieldState == 0) s_particleFieldState = loadParticleField() ? 1 : -1;
    if (s_particleFieldState < 0) return;

    if (g_camY < e->y + 12 / 16.0f) return;
    PortalVertex* q = (PortalVertex*)g_renderer.FrameAlloc(16 * 6 * sizeof(PortalVertex));
    if (!q) return;

    const float xx = g_camX, yy = g_camY, zz = g_camZ;
    const float x = e->x - xx, y = e->y - yy, z = e->z - zz;
    const float DEG = 3.14159265f / 180.0f;
    const float cp = cosf(g_camPitchNow * DEG);
    const float xPO = -sinf(g_camYawNow * DEG) * cp * 0.05f;
    const float yPO = -sinf(g_camPitchNow * DEG) * 0.05f;
    const float zPO = cosf(g_camYawNow * DEG) * cp * 0.05f;
    const float time = (float)((sysTimeUs64() / 1000ULL) % 700000ULL) / 700000.0f;

    static const float s_gain = keptGain();
    gen::Random random(31100);
    const float hoff = 12 / 16.0f;

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetBlendEnable(true);
    for (int i = 0; i < 16; i++) {
        float dist = (float)(16 - i);
        float sscale = 1 / 16.0f;
        float br = 1.0f / (dist + 1);
        if (i == 0) {

            bindMipped(&g_tunnel);
            br = 0.1f;
            dist = 65;
            sscale = 1 / 8.0f;
            g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        }
        if (i == 1) {
            g_renderer.TextureSetPalette(s_greyClut, 256);
            bindMipped(&s_particleField);

            worldFogBlack(true);
            g_renderer.StateSetTextureWrap(false);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0xFFFFFFFF, 0xFFFFFFFF);
            sscale = 1 / 2.0f;
        }
        const float dd = -(y + hoff);
        const float ss1 = dd + yPO;
        const float ss2 = dd + dist + yPO;

        float r = random.nextFloat() * 0.5f + 0.1f;
        float g = random.nextFloat() * 0.5f + 0.4f;
        float b = random.nextFloat() * 0.5f + 0.5f;
        if (i == 0) r = g = b = 1;

        if (!layerKept(i)) continue;
        if (i >= 2) br *= s_gain;
        if (fabsf(ss1) < 1e-4f || fabsf(ss2) < 1e-4f) continue;
        const float Q = -ss1 / ss2;
        {
            const float ex = x + 0.5f, ey = y + hoff, ez = z + 0.5f;
            setLod(i == 0 ? &g_tunnel : &s_particleField, sscale / fabsf(Q), sqrtf(ex * ex + ey * ey + ez * ez));
        }
        const float ang = (i * i * 4321 + i * 9) * 2.0f * DEG;
        const float ca = cosf(ang), sa = sinf(ang);

        static const float corner[4][2] = { { 0, 0 }, { 0, 1 }, { 1, 1 }, { 1, 0 } };
        float u[4], v[4];
        for (int c = 0; c < 4; c++) {
            float s = (x + corner[c][0]) / Q + xPO * dist / ss1 - xx;
            float t = (z + corner[c][1]) / Q + zPO * dist / ss1 - zz;
            s -= 0.5f; t -= 0.5f;
            const float rs = s * ca - t * sa, rt = s * sa + t * ca;
            u[c] = (rs + 0.5f) * sscale;
            v[c] = (rt + 0.5f) * sscale + time;
        }

        const float fu = floorf(u[0]), fv = floorf(v[0]);
        PortalVertex* f = q + i * 6;
        const float px = e->x - g_relBaseX, py = e->y + hoff - g_relBaseY, pz = e->z - g_relBaseZ;
        PortalVertex k[4];
        for (int c = 0; c < 4; c++) {
            k[c].u = u[c] - fu; k[c].v = v[c] - fv;
            k[c].x = px + corner[c][0]; k[c].y = py; k[c].z = pz + corner[c][1];
        }
        f[0] = k[0]; f[1] = k[1]; f[2] = k[2];
        f[3] = k[0]; f[4] = k[2]; f[5] = k[3];
        unsigned int R = (unsigned int)(r * br * 255.0f), G = (unsigned int)(g * br * 255.0f),
                     B = (unsigned int)(b * br * 255.0f);
        if (R > 255) R = 255;
        if (G > 255) G = 255;
        if (B > 255) B = 255;
        g_renderer.StateSetColour(0xFF000000u | (B << 16) | (G << 8) | R);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, f, Renderer::VERTEX_TYPE_PT);
    }
    g_renderer.MatrixPop();
    worldFogBlack(false);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetColour(0xFFFFFFFFu);
}
