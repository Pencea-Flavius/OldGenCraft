
#include "render/render_manager.h"
#include "client/renderer/weather_render.h"
#include "platform/dcache.h"
#include "world/level/weather.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "util/prof.h"
#include <malloc.h>
#include <cmath>

extern World g_world;
extern int g_cloudTicks;
extern float g_relBaseX, g_relBaseY, g_relBaseZ;

#if defined(PLATFORM_WII)
static const int RAIN_RADIUS = 9;
#else
static const int RAIN_RADIUS = 6;
#endif
static const int MAX_COLS = (2 * RAIN_RADIUS + 1) * (2 * RAIN_RADIUS + 1);
static const int REBUILD_TICKS = 20;

namespace {
struct RainVertex { float u, v; unsigned int color; float x, y, z; };
const unsigned BUF_BYTES = (MAX_COLS * 6 * sizeof(RainVertex) + 63) & ~63u;

struct Built {
    RainVertex* v;
    int nRain, nSnow;

    int ox, oy, oz;
};
Built s_buf[2];
int   s_cur = -1;
int   s_px, s_py, s_pz, s_darken = -1, s_levelStep = -1, s_tick = 0;

inline unsigned int lightGrey(float b, float alpha) {
    if (b > 1.0f) b = 1.0f;
    if (alpha < 0.0f) alpha = 0.0f;
    if (alpha > 1.0f) alpha = 1.0f;
    unsigned int c = (unsigned int)(b * 255.0f);
    return ((unsigned int)(alpha * 255.0f) << 24) | (c << 16) | (c << 8) | c;
}

inline float columnRand(int x, int z, unsigned salt) {
    unsigned h = (unsigned)((x * x * 3121 + x * 45238971) ^ (z * z * 418711 + z * 13761)) ^ salt;
    h ^= h >> 15; h *= 0x2c1b3c6dU; h ^= h >> 12; h *= 0x297a2d39U; h ^= h >> 15;
    return (h & 0xFFFF) / 65536.0f;
}

void build(Built& b, World* w, int x0, int y0, int z0, float rainLevel) {
    const int r = RAIN_RADIUS;
    RainVertex* snowEnd = b.v + MAX_COLS * 6;
    b.nRain = b.nSnow = 0;
    b.ox = x0; b.oy = y0; b.oz = z0;
    for (int x = x0 - r; x <= x0 + r; x++)
        for (int z = z0 - r; z <= z0 + r; z++) {
            if (!worldReady(w, x, z)) continue;
            bool rains = weatherBiomeRains(w, x, z), snows = weatherBiomeSnows(w, x, z);
            if (!rains && !snows) continue;
            int floor = worldTopRainBlock(w, x, z);
            int yy0 = y0 - r, yy1 = y0 + r;
            if (yy0 < floor) yy0 = floor;
            if (yy1 < floor) yy1 = floor;
            if (yy0 == yy1) continue;
            int yl = floor < y0 ? y0 : floor;

            float dxp = (float)(x - x0), dzp = (float)(z - z0);
            float d2 = dxp * dxp + dzp * dzp;
            float inv = d2 > 0 ? 0.5f / sqrtf(d2) : 0.0f;
            float xa = -dzp * inv, za = dxp * inv;
            float dd2 = d2 / (float)(r * r);

            const float lum = lightRGBLuma(lightColorAt(w, x, yl, z)) / 255.0f;
            float ax = x - x0 - xa + 0.5f, az = z - z0 - za + 0.5f;
            float cx = x - x0 + xa + 0.5f, cz = z - z0 + za + 0.5f;
            float fy0 = (float)(yy0 - y0), fy1 = (float)(yy1 - y0);
            float phase = columnRand(x, z, 0) * 4.0f;
            float v0 = yy0 / 4.0f + phase, v1 = yy1 / 4.0f + phase;

            {
                const float whole = floorf(v0);
                v0 -= whole; v1 -= whole;
            }

            if (weatherBiomeTemperature(w, x, z) >= 0.15f) {
                unsigned int c0 = lightGrey(lum, ((1 - dd2) * 0.5f + 0.5f) * rainLevel);
                unsigned int c1 = c0 & 0x00FFFFFFu;
                RainVertex q0 = { 0, v0, c0, ax, fy0, az }, q1 = { 1, v0, c0, cx, fy0, cz };
                RainVertex q2 = { 1, v1, c1, cx, fy1, cz }, q3 = { 0, v1, c1, ax, fy1, az };
                RainVertex* o = b.v + b.nRain;
                o[0] = q0; o[1] = q1; o[2] = q2; o[3] = q0; o[4] = q2; o[5] = q3;
                b.nRain += 6;
            } else {
                float uo = columnRand(x, z, 0x9e3779b9U);
                unsigned int c = lightGrey(lum * 0.75f + g_brightRamp[15] * 0.25f, ((1 - dd2) * 0.3f + 0.5f) * rainLevel);
                RainVertex q0 = { uo, v0, c, ax, fy0, az }, q1 = { 1 + uo, v0, c, cx, fy0, cz };
                RainVertex q2 = { 1 + uo, v1, c, cx, fy1, cz }, q3 = { uo, v1, c, ax, fy1, az };
                b.nSnow += 6;
                RainVertex* o = snowEnd - b.nSnow;
                o[0] = q0; o[1] = q1; o[2] = q2; o[3] = q0; o[4] = q2; o[5] = q3;
            }
        }

    dcacheFlush(b.v, BUF_BYTES);
}

void draw(const RainVertex* v, int n, const Texture* tex, float uOff, float vOff) {
    if (!n || !tex) return;
    textureBindNoMip(tex);
    g_renderer.StateSetTextureWrap(false);
    g_renderer.StateSetTextureOffset(uOff, vOff);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PCT);
}
}

void weatherRenderFree() {
    for (Built& b : s_buf) { if (b.v) g_renderer.DeferFree(b.v); b.v = 0; }
    s_cur = -1;
}

void renderSnowAndRain(float a, float px, float py, float pz, const Texture* rainTex, const Texture* snowTex) {
    World* w = &g_world;
    float rainLevel = weatherRainLevel(w, a);
    if (rainLevel <= 0) { s_cur = -1; return; }

    if (!s_buf[0].v || !s_buf[1].v) {
        for (int i = 0; i < 2; i++)
            if (!s_buf[i].v) s_buf[i].v = (RainVertex*)memalign(64, BUF_BYTES);
        if (!s_buf[0].v || !s_buf[1].v) return;
    }

    int x0 = (int)floorf(px), y0 = (int)floorf(py), z0 = (int)floorf(pz);
    int levelStep = (int)(rainLevel * 16.0f);
    int tick = g_cloudTicks;
    if (s_cur < 0 || x0 != s_px || y0 != s_py || z0 != s_pz || levelStep != s_levelStep ||
        g_skyDarken != s_darken || tick - s_tick >= REBUILD_TICKS || tick < s_tick) {
        int next = s_cur < 0 ? 0 : 1 - s_cur;
        profBegin(PROF_RAINBUILD);
        build(s_buf[next], w, x0, y0, z0, rainLevel);
        profEnd(PROF_RAINBUILD);
        s_cur = next;
        s_px = x0; s_py = y0; s_pz = z0;
        s_levelStep = levelStep; s_darken = g_skyDarken; s_tick = tick;
    }
    const Built& b = s_buf[s_cur];
    profAdd(PROFC_RAINCOLS, (b.nRain + b.nSnow) / 6);
    if (!b.nRain && !b.nSnow) return;

    float time = tick + a;
    float rainV = fmodf(time * 0.11f, 1.0f);
    float snowV = fmodf(time / 512.0f, 1.0f);
    float snowU = fmodf(time * 0.0015f, 1.0f);

    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 2, 0xff);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    {
        RenderVec3 t = { b.ox - g_relBaseX, b.oy - g_relBaseY, b.oz - g_relBaseZ };
        g_renderer.MatrixTranslateV(&t);
    }
    draw(b.v, b.nRain, rainTex, 0.0f, rainV);
    draw(b.v + MAX_COLS * 6 - b.nSnow, b.nSnow, snowTex, snowU, snowV);
    g_renderer.MatrixPop();
    g_renderer.StateSetTextureOffset(0.0f, 0.0f);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);
    g_renderer.StateSetFaceCull(true);
}
