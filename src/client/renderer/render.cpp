#include "world/level/local_players.h"
#if defined(PLATFORM_GC)
#include "platform/gc/gc.h"
#endif
#include "render/render_manager.h"
#include "client/texture_pack.h"
#include "platform/sys.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "world/level/storage/worldlist.h"
#include "world/level/levelgen/world_gen.h"
#include "world/level/dimension.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "world/level/weather.h"
#include "client/renderer/level/frustum.h"
#include "client/renderer/weather_render.h"
#include "client/skin/skin_pack.h"
#include "client/renderer/render.h"
#include "platform/dcache.h"
#include "net/net_game.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/item/armor_item.h"
#include "client/player/player.h"
#include "client/renderer/level/near_patch.h"
#include "client/gamemode/gamemode.h"

#include "gpu/texture.h"
#include "gpu/font.h"
#include "gpu/sprite.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk_cache.h"
#include "util/mth.h"
#include "world/level/level.h"
#include "world/level/mob_spawner.h"
#include "client/renderer/entity/entity_render_dispatcher.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "world/level/chunk/chunk.h"
#include "platform/path.h"
#include "client/renderer/item_hand.h"
#include "client/renderer/entity/player_model.h"
#include "client/renderer/particle.h"
#include "world/level/storage/level_storage.h"
#include "world/level/tile/portal_tile.h"
#include "world/item/map_item.h"
#include "world/entity/tripod_camera.h"
#include "util/prof.h"
#include "platform/time.h"
#include <cstring>

#include <stdio.h>
#include "platform/input.h"
#include <cmath>
#include <malloc.h>
#include "world/level/levelgen/Random.h"
#include <cstdlib>

extern World g_world;
extern Level g_level;
extern bool  g_worldBuilt;
extern bool  g_saveShowProgress;

extern float g_timerAlpha;
extern int   g_viewBobbing;
#define PLAYER_EYE 1.62f

int   g_noMipmap = 0;
int   g_showFps  = 0;
int   g_showCoords = 0;
float g_viewDist = WORLD_VIEW_DIST;

static const float DEG2RAD = 3.14159265f / 180.0f;

#include "client/renderer/water_anim.h"
#include "client/gui/gen_screen.h"
#include "client/gui/screens/screen.h"
#include "client/gui/hud.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/levelgen/bonus_chest_feature.h"
#include "world/level/game_options.h"

static WorldList* s_optionsList = 0;
static int s_optionsIndex = -1;
void activeWorldSetGameMode(int gameType) {
    if (s_optionsList) worldListSetGameMode(s_optionsList, s_optionsIndex, gameType);
}
static void persistGameOptions(int hostOptions, int gameRules) {
    if (s_optionsList) worldListSetOptions(s_optionsList, s_optionsIndex, hostOptions, gameRules);
}

Texture g_terrain;
bool    g_haveTerrain = false;

static volatile bool g_loadedFromDisk = false;

static volatile int g_genPhase = 0;

static bool s_worldIsNew = true;

static const char* hopTitle(int to, int from) {
    if (to == DIM_NETHER)   return "Entering The Nether";
    if (from == DIM_NETHER) return "Leaving The Nether";
    if (to == DIM_END)      return "Entering The END";
    return "Leaving The END";
}
static const char* hopTitle() { return hopTitle(g_dimHopTo, g_dimHopFrom); }
static const char* saveTitle() {
    if (g_dimHopTarget != DIM_NO_HOP) return hopTitle(g_dimHopTarget, g_dimHopFrom);
    extern bool g_saveIsAuto;
    return g_saveIsAuto ? "Preparing to Autosave Level" : "Preparing to Save Level";
}
Texture g_guiBlocks;
bool    g_haveGuiBlocks = false;

Texture g_clouds;
bool    g_haveClouds = false;
Texture g_sun;
bool    g_haveSun = false;
Texture g_moon;
Texture g_tunnel;
bool    g_haveTunnel = false;
bool    g_haveMoon = false;
Texture g_rainTex, g_snowTex;
bool    g_haveRain = false, g_haveSnow = false;
Texture g_particlesTex;
bool    g_haveParticles = false;
Texture g_explosionTex;
bool    g_haveExplosion = false;
Texture g_xpOrbTex;
bool    g_haveXpOrb = false;

extern int g_cloudTicks;

int g_animateTextures = 1;
int g_hideGui = 0;
int g_displayHand = 1;

static bool loadTexMip(Texture* out, int level, const char* rel) {
    return textureLoadMipLevel(out, level, assetPath(rel)) || textureLoadMipLevel(out, level, rel);
}

static bool loadTex(Texture* out, const char* rel) {
    return textureLoad(assetPath(rel), out) || textureLoad(rel, out);
}

static bool loadTex16(Texture* out, const char* rel, int psm) {
    return textureLoad16(assetPath(rel), out, psm) || textureLoad16(rel, out, psm);
}

static bool loadTexVram(Texture* out, const char* rel, int psm) {
    return textureLoadVram(assetPath(rel), out, psm) || textureLoadVram(rel, out, psm);
}

float g_camX = 0.0f, g_camY = 0.0f, g_camZ = 0.0f;
float g_worldFov = 70.0f;
float g_fovOverride = 0;
float g_nearZPlane = 0.25f;

enum WorldGenStage { GS_IDLE, GS_SHOW, GS_TERRAIN, GS_TERRAIN_WAIT, GS_MESHING };

static volatile bool g_worldAllocFailed = false;
static WorldGenStage g_genStage = GS_IDLE;
#define MESH_CHUNKS_PER_FRAME 8

namespace {
struct CloudVertex {
    float u, v;
    unsigned int color;
    float x, y, z;
};

struct CloudFastVertex {
    float u, v;
    float x, y, z;
};
struct ColorVertex {
    unsigned int color;
    float x, y, z;
};
}

#define SKY_DOME_COLOR 0xFFFFA779u

#define SKY_DOME_OFFSET 16.0f

#define VOID_PLANE_Y    activeLevelSource().horizonHeight()
#define VOID_CAP_GAP    8.0f
#define VOID_MIN_GAP    0.3f

#define SKY_FOG_FAR 150.0f

#define SKY_SECTORS 24

static const float SKY_RING_R[] = { 0.0f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f,
                                    30.0f, 60.0f, 110.0f, 160.0f, 210.0f };
#define SKY_RINGS      ((int)(sizeof(SKY_RING_R) / sizeof(SKY_RING_R[0])))
#define SKY_MESH_VERTS (SKY_SECTORS * 3 + (SKY_RINGS - 2) * SKY_SECTORS * 6)

unsigned int g_skyColorNow = SKY_COLOR;

unsigned int g_clearColorNow = SKY_COLOR;
PLAYER_STATE(g_clearColorNow)
static unsigned int g_skyDomeColorNow = SKY_DOME_COLOR;
static unsigned int g_voidColorNow    = 0xFF201008u;
static unsigned int g_cloudColorNow = 0xCCFFFFFFu;

static unsigned int scaleABGR(unsigned int c, float fr, float fg, float fb) {
    unsigned int r = (unsigned int)(( c        & 0xFF) * fr);
    unsigned int g = (unsigned int)(((c >> 8)  & 0xFF) * fg);
    unsigned int b = (unsigned int)(((c >> 16) & 0xFF) * fb);
    return (c & 0xFF000000u) | (b << 16) | (g << 8) | r;
}

static inline float skySunAngle(float alpha) {
    return worldTimeOfDay(g_world.dayTime, alpha) * 2.0f * 3.14159265f;
}

static bool skySunriseColor(float alpha, float* rr, float* gg, float* bb, float* aa) {
    float td = worldTimeOfDay(g_world.dayTime, alpha);
    float c = cosf(td * 2.0f * 3.14159265f);
    if (c < -0.4f || c > 0.4f) return false;
    float t = (c / 0.4f) * 0.5f + 0.5f;
    float a = 1.0f - (1.0f - sinf(t * 3.14159265f)) * 0.99f;
    *rr = t * 0.3f + 0.7f;
    *gg = t * t * 0.7f + 0.2f;
    *bb = 0.2f;
    *aa = a * a;
    return true;
}

static float skySunIntensity(float alpha, float yawDeg, float pitchDeg, float minDot) {
    float sunA = skySunAngle(alpha);

    float sx = 0.25f, sy = cosf(sunA), sz = sinf(sunA);

    const float D2R = 3.14159265f / 180.0f;
    float cp = cosf(pitchDeg * D2R), sp = sinf(pitchDeg * D2R);
    float lx = -cp * sinf(yawDeg * D2R), ly = sp, lz = cp * cosf(yawDeg * D2R);
    float d = (lx * sx + ly * sy + lz * sz + 1.0f) * 0.5f;
    if (d > 1.0f) d = 1.0f; else if (d <= minDot) d = minDot;
    return (d - minDot) / (1.0f - minDot);
}

float g_camYawNow = 0.0f;
float g_camPitchNow = 0.0f;

static unsigned int weatherDesaturate(unsigned int c, float level, float amount, float lumaScale) {
    if (level <= 0.0f) return c;
    float r = (c & 0xFF) / 255.0f, g = ((c >> 8) & 0xFF) / 255.0f, b = ((c >> 16) & 0xFF) / 255.0f;
    float mid = (r * 0.30f + g * 0.59f + b * 0.11f) * lumaScale;
    float ba = 1.0f - level * amount;
    r = r * ba + mid * (1 - ba);
    g = g * ba + mid * (1 - ba);
    b = b * ba + mid * (1 - ba);
    return (c & 0xFF000000u) | ((unsigned int)(b * 255.0f) << 16) | ((unsigned int)(g * 255.0f) << 8)
                             | (unsigned int)(r * 255.0f);
}

static unsigned int weatherFlash(unsigned int c, float f) {
    if (f <= 0.0f) return c;
    float r = (c & 0xFF) / 255.0f, g = ((c >> 8) & 0xFF) / 255.0f, b = ((c >> 16) & 0xFF) / 255.0f;
    r = r * (1 - f) + 0.8f * f;
    g = g * (1 - f) + 0.8f * f;
    b = b * (1 - f) + 1.0f * f;
    return (c & 0xFF000000u) | ((unsigned int)(b * 255.0f) << 16) | ((unsigned int)(g * 255.0f) << 8)
                             | (unsigned int)(r * 255.0f);
}

static void depthDarken() {
    float yy = g_camY * activeLevelSource().clearColorScale();
    if (yy < 1.0f) {
        if (yy < 0.0f) yy = 0.0f;
        yy = yy * yy;
        g_skyColorNow = scaleABGR(g_skyColorNow, yy, yy, yy);
        g_skyDomeColorNow = scaleABGR(g_skyDomeColorNow, yy, yy, yy);
    }
}

static void updateDayColors(float alpha) {

    if (!dimIsNatural()) {
        const unsigned int NETHER_FOG = 0xFF080833u;
        const unsigned int END_FOG = 0xFF000000u
            | ((unsigned int)(0xa0 / 255.0f * 0.15f * 255.0f) << 16)
            | ((unsigned int)(0x80 / 255.0f * 0.15f * 255.0f) << 8)
            |  (unsigned int)(0xa0 / 255.0f * 0.15f * 255.0f);
        g_skyDomeColorNow = g_skyColorNow = g_cloudColorNow = dimIsEnd() ? END_FOG : NETHER_FOG;
        depthDarken();
        g_voidColorNow = g_skyColorNow;
        return;
    }
    float td = worldTimeOfDay(g_world.dayTime, alpha);
    float c = cosf(td * 2.0f * 3.14159265f);

    float sb = c * 2.0f + 0.5f;
    if (sb < 0.0f) sb = 0.0f;
    if (sb > 1.0f) sb = 1.0f;

    float fb = c * 2.0f + 0.5f;
    if (fb < 0.0f) fb = 0.0f;
    if (fb > 1.0f) fb = 1.0f;
    g_skyDomeColorNow = scaleABGR(SKY_DOME_COLOR, sb, sb, sb);
    g_skyColorNow     = scaleABGR(SKY_COLOR, fb*0.94f+0.06f, fb*0.94f+0.06f, fb*0.91f+0.09f);
    g_cloudColorNow   = scaleABGR(0xCCFFFFFFu, fb*0.90f+0.10f, fb*0.90f+0.10f, fb*0.85f+0.15f);

    float sr, sg, sb2, sa;
    if (skySunriseColor(alpha, &sr, &sg, &sb2, &sa)) {
        float w = skySunIntensity(alpha, g_camYawNow, g_camPitchNow, 0.35f) * sa;
        if (w > 0.0f) {
            float inv = 1.0f - w;
            unsigned int fr = ( g_skyColorNow        & 0xFF);
            unsigned int fg = ((g_skyColorNow >> 8)  & 0xFF);
            unsigned int fbb= ((g_skyColorNow >> 16) & 0xFF);
            unsigned int nr = (unsigned int)(sr * 255.0f * w + fr  * inv);
            unsigned int ng = (unsigned int)(sg * 255.0f * w + fg  * inv);
            unsigned int nb = (unsigned int)(sb2 * 255.0f * w + fbb * inv);
            if (nr > 255) nr = 255;
            if (ng > 255) ng = 255;
            if (nb > 255) nb = 255;
            g_skyColorNow = (g_skyColorNow & 0xFF000000u) | (nb << 16) | (ng << 8) | nr;
        }
    }

    {
        float rain = weatherRainLevel(&g_world, alpha);
        float thunder = weatherThunderLevel(&g_world, alpha);
        float flash = 0.0f;
        if (g_world.lightningBoltTime > 0) {
            flash = g_world.lightningBoltTime - alpha;
            if (flash > 1.0f) flash = 1.0f;
            flash *= 0.45f;
        }
        g_skyDomeColorNow = weatherFlash(weatherDesaturate(weatherDesaturate(
            g_skyDomeColorNow, rain, 0.75f, 0.6f), thunder, 0.75f, 0.2f), flash);
        g_skyColorNow = weatherFlash(weatherDesaturate(weatherDesaturate(
            g_skyColorNow, rain, 0.75f, 0.6f), thunder, 0.75f, 0.2f), flash);
        if (rain > 0.0f)
            g_skyColorNow = scaleABGR(g_skyColorNow, 1 - rain * 0.5f, 1 - rain * 0.5f, 1 - rain * 0.4f);
        if (thunder > 0.0f)
            g_skyColorNow = scaleABGR(g_skyColorNow, 1 - thunder * 0.5f, 1 - thunder * 0.5f, 1 - thunder * 0.5f);
        g_cloudColorNow = weatherDesaturate(weatherDesaturate(
            g_cloudColorNow, rain, 0.95f, 0.6f), thunder, 0.95f, 0.2f);
    }

    {

        depthDarken();
    }

    {
        float dr = ( g_skyDomeColorNow        & 0xFF) / 255.0f;
        float dg = ((g_skyDomeColorNow >> 8)  & 0xFF) / 255.0f;
        float db = ((g_skyDomeColorNow >> 16) & 0xFF) / 255.0f;
        float vr = dr * 0.2f + 0.04f, vg = dg * 0.2f + 0.04f, vb = db * 0.6f + 0.1f;
        if (vr > 1.0f) vr = 1.0f;
        if (vg > 1.0f) vg = 1.0f;
        if (vb > 1.0f) vb = 1.0f;
        g_voidColorNow = 0xFF000000u | ((unsigned int)(vb * 255.0f) << 16)
                                     | ((unsigned int)(vg * 255.0f) << 8)
                                     |  (unsigned int)(vr * 255.0f);
    }
}

static inline int skyMoonPhase() {
    return (int)((g_world.dayTime / TICKS_PER_DAY) % 8);
}

static float skyStarBrightness(float alpha) {
    float td = worldTimeOfDay(g_world.dayTime, alpha);
    float v = 1.0f - (2.0f * cosf(td * 2.0f * 3.14159265f) + 0.75f);
    if (v < 0.0f) v = 0.0f; else if (v > 1.0f) v = 1.0f;
    return v * v * 0.5f;
}

struct SkyVertex { float u, v; float x, y, z; };
struct StarVertex { float x, y, z; };

static void renderSunOrMoon(float alpha, bool isSun, float px, float py, float pz) {
    const Texture* tex = isSun ? &g_sun : &g_moon;
    if (isSun ? !g_haveSun : !g_haveMoon) return;

    float deg = fmodf((isSun ? 0.0f : 180.0f) + skySunAngle(alpha) / 6.2832f * 360.0f, 360.0f);
    if (deg > 105.0f && deg < 255.0f) return;

    float u0 = 1.0f, u1 = 0.0f, v0 = 0.0f, v1 = 1.0f, size = 30.0f;
    if (!isSun) {
        int p = skyMoonPhase();
        int col = p % 4, row = (p / 4) % 2;
        u0 = (col + 1) * 0.25f; u1 = col * 0.25f;
        v0 = row * 0.5f;        v1 = (row + 1) * 0.5f;
        size = 20.0f;
    }

    SkyVertex* q = (SkyVertex*)g_renderer.FrameAlloc(6 * sizeof(SkyVertex));
    if (!q) return;

    textureBind(tex);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0xFFFFFFFF, 0xFFFFFFFF);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.StateSetFogEnable(false);

    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 c = { px, py, pz };
    g_renderer.MatrixTranslateV(&c);
    g_renderer.MatrixRotateX(deg * (3.14159265f / 180.0f));

    const float y = 120.0f;
    q[0].u=u0; q[0].v=v0; q[0].x=-size; q[0].y=y; q[0].z=-size;
    q[1].u=u1; q[1].v=v0; q[1].x= size; q[1].y=y; q[1].z=-size;
    q[2].u=u1; q[2].v=v1; q[2].x= size; q[2].y=y; q[2].z= size;
    q[3].u=u0; q[3].v=v0; q[3].x=-size; q[3].y=y; q[3].z=-size;
    q[4].u=u1; q[4].v=v1; q[4].x= size; q[4].y=y; q[4].z= size;
    q[5].u=u0; q[5].v=v1; q[5].x=-size; q[5].y=y; q[5].z= size;

    {
        unsigned int rb = (unsigned int)((1.0f - weatherRainLevel(&g_world, alpha)) * 255.0f);
        g_renderer.StateSetColour(0xFF000000u | (rb << 16) | (rb << 8) | rb);
    }
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, q, Renderer::VERTEX_TYPE_PT);

    g_renderer.MatrixPop();
    g_renderer.StateSetFogEnable(true);
    g_renderer.StateSetFaceCull(true);
}

static void renderEndSky(float px, float py, float pz) {
    if (!g_haveTunnel) return;

    enum { SKY_END_N = 8, ROW = (SKY_END_N + 1) * 2 };
    SkyVertex* q = (SkyVertex*)g_renderer.FrameAlloc(6 * SKY_END_N * ROW * sizeof(SkyVertex));
    if (!q) return;

    textureBind(&g_tunnel);
    g_renderer.StateSetTextureWrap(false);

    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST_MIPMAP_NEAREST, Renderer::TEXFILTER_NEAREST);
    g_renderer.StateSetTextureLodConst(2.5f);
    g_renderer.StateSetFogEnable(false);
    g_renderer.StateSetAlphaTestEnable(false);

    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.StateSetColour(0xFF282828u);

    for (int i = 0; i < 6; i++) {
        g_renderer.MatrixPush();
        g_renderer.MatrixSetIdentity();
        RenderVec3 c = { px, py, pz };
        g_renderer.MatrixTranslateV(&c);
        const float d90 = 3.14159265f / 2.0f;
        if (i == 1) g_renderer.MatrixRotateX(d90);
        if (i == 2) g_renderer.MatrixRotateX(-d90);
        if (i == 3) g_renderer.MatrixRotateX(2.0f * d90);
        if (i == 4) g_renderer.MatrixRotateZ(d90);
        if (i == 5) g_renderer.MatrixRotateZ(-d90);

        for (int r = 0; r < SKY_END_N; r++) {
            SkyVertex* f = q + (i * SKY_END_N + r) * ROW;
            const float x0 = -100 + 200.0f * r / SKY_END_N, x1 = -100 + 200.0f * (r + 1) / SKY_END_N;
            const float u0 = 16.0f * r / SKY_END_N, u1 = 16.0f * (r + 1) / SKY_END_N;
            for (int k = 0; k <= SKY_END_N; k++) {
                const float z = -100 + 200.0f * k / SKY_END_N, v = 16.0f * k / SKY_END_N;
                SkyVertex* a = f + k * 2;
                a[0].u = u0; a[0].v = v; a[0].x = x0; a[0].y = -100; a[0].z = z;
                a[1].u = u1; a[1].v = v; a[1].x = x1; a[1].y = -100; a[1].z = z;
            }
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP, ROW, f, Renderer::VERTEX_TYPE_PT);
        }
        g_renderer.MatrixPop();
    }

    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetFogEnable(true);
    g_renderer.StateSetFaceCull(true);
}

#define STAR_COUNT 1500

#define STAR_SIZE_SCALE 1.5f
#if defined(PLATFORM_3DS)
void renderC3dKeep(const void* mesh);
#else
static inline void renderC3dKeep(const void*) {}
#endif
static StarVertex* g_stars = 0;
static int g_starVerts = 0;

void skyBuildStars(void) {
    if (g_stars) return;
    g_stars = (StarVertex*)memalign(16, STAR_COUNT * 6 * sizeof(StarVertex));
    if (!g_stars) return;
    Random rng(10842);
    int n = 0;
    for (int i = 0; i < STAR_COUNT; i++) {

        float x = rng.nextFloat() * 2.0f - 1.0f;
        float y = rng.nextFloat() * 2.0f - 1.0f;
        float z = rng.nextFloat() * 2.0f - 1.0f;
        float sz = (rng.nextFloat() * 0.1f + 0.15f) * STAR_SIZE_SCALE;
        float d2 = x * x + y * y + z * z;
        if (d2 >= 1.0f || d2 <= 0.01f) continue;
        float inv = 1.0f / sqrtf(d2);
        x *= inv; y *= inv; z *= inv;
        float cx = x * 100.0f, cy = y * 100.0f, cz = z * 100.0f;

        float a1 = atan2f(x, z),                       s1 = sinf(a1), c1 = cosf(a1);
        float a2 = atan2f(sqrtf(x * x + z * z), y),    s2 = sinf(a2), c2 = cosf(a2);
        float a3 = rng.nextFloat() * 2.0f * 3.14159265f, s3 = sinf(a3), c3 = cosf(a3);

        StarVertex corner[4];
        for (int k = 0; k < 4; k++) {
            float p = (float)((k & 2) - 1) * sz;
            float q = (float)((((k + 1) & 2)) - 1) * sz;
            float A = p * c3 - q * s3;
            float B = p * s3 + q * c3;
            corner[k].x = cx - A * c2 * s1 - B * c1;
            corner[k].y = cy + A * s2;
            corner[k].z = cz - A * c2 * c1 + B * s1;
        }
        g_stars[n++] = corner[0]; g_stars[n++] = corner[1]; g_stars[n++] = corner[2];
        g_stars[n++] = corner[0]; g_stars[n++] = corner[2]; g_stars[n++] = corner[3];
    }
    g_starVerts = n;

    dcacheFlush(g_stars, (size_t)g_starVerts * sizeof(StarVertex));
}

void skyFreeStars(void) { free(g_stars); g_stars = 0; g_starVerts = 0; }

static void renderStars(float alpha, float px, float py, float pz) {
    float sb = skyStarBrightness(alpha) * (1.0f - weatherRainLevel(&g_world, alpha));
    if (sb <= 0.0f || !g_stars || !g_starVerts) return;

    g_renderer.StateSetTextureEnable(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0xFFFFFFFF, 0xFFFFFFFF);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.StateSetFogEnable(false);

    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 eye = { px, py, pz };
    g_renderer.MatrixTranslateV(&eye);
    g_renderer.MatrixRotateX(skySunAngle(alpha));

    unsigned int c = (unsigned int)(sb * 255.0f);
    if (c > 255) c = 255;
    g_renderer.StateSetColour(0xFF000000u | (c << 16) | (c << 8) | c);
    renderC3dKeep(g_stars);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, g_starVerts, g_stars, Renderer::VERTEX_TYPE_P);
    g_renderer.StateSetColour(0xFFFFFFFFu);

    g_renderer.MatrixPop();
    g_renderer.StateSetFogEnable(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetTextureEnable(true);
}

static void skyBackdrop(unsigned int color) {
    struct CV { unsigned int color; float x, y, z; };

    CV* v = (CV*)g_renderer.FrameAllocPriority(4 * sizeof(CV));
    if (!v) return;
    v[0].color = color; v[0].x = 0.0f;               v[0].y = 0.0f;                v[0].z = 0.0f;
    v[1].color = color; v[1].x = (float)Renderer::SCREEN_WIDTH; v[1].y = 0.0f;               v[1].z = 0.0f;
    v[2].color = color; v[2].x = 0.0f;               v[2].y = (float)Renderer::SCREEN_HEIGHT; v[2].z = 0.0f;
    v[3].color = color; v[3].x = (float)Renderer::SCREEN_WIDTH; v[3].y = (float)Renderer::SCREEN_HEIGHT; v[3].z = 0.0f;
    g_renderer.StateSetTextureEnable(false);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetFogEnable(false);
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.DrawVerticesScreen(Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP, 4, v, Renderer::VERTEX_TYPE_PC_2D);
    g_renderer.StateSetFogEnable(true);
    g_renderer.StateSetTextureEnable(true);

}

float g_fogAmount = 0.0f;
static unsigned char s_eyeBlk = 0;
static bool liquidEyeFog(int bx, int by, int bz,
                         float* fogNear, float* fogFar, unsigned int* fogCol) {
    if (!isWaterId(s_eyeBlk) && !isLavaId(s_eyeBlk)) return false;
    unsigned int m = lightRGBLuma(lightColorAt(&g_world, bx, by, bz));
    unsigned int b, g, r;

    if (isWaterId(s_eyeBlk)) { b = (230 * m) / 255; g = (102 * m) / 255; r = ( 25 * m) / 255;
                               *fogNear = -3.0f; *fogFar = 16.0f; }
    else                     { b = ( 25 * m) / 255; g = ( 51 * m) / 255; r = (204 * m) / 255;
                               *fogNear = -0.8f; *fogFar = 1.3f;  }
    *fogCol = 0xFF000000u | (b << 16) | (g << 8) | r;
    return true;
}

static unsigned int skyRadialColor(unsigned int inner, unsigned int outer, float r, float yoff,
                                   float fadeEnd = SKY_FOG_FAR) {
    float d = sqrtf(r * r + yoff * yoff);
    float t = d / fadeEnd;
    if (t > 1.0f) t = 1.0f;
    float f = t * t * (3.0f - 2.0f * t);
    unsigned int out = 0xFF000000u;
    for (int ch = 0; ch < 3; ch++) {
        int a = (int)((inner >> (ch * 8)) & 0xFF);
        int b = (int)((outer >> (ch * 8)) & 0xFF);
        out |= (unsigned int)(a + (int)((b - a) * f + 0.5f)) << (ch * 8);
    }
    return out;
}

static void skyBuildDisc(ColorVertex* v, unsigned int inner, unsigned int outer, float yoff,
                         float fadeEnd = SKY_FOG_FAR) {

    unsigned int rc[SKY_RINGS];
    for (int ring = 0; ring < SKY_RINGS; ring++)
        rc[ring] = skyRadialColor(inner, outer, SKY_RING_R[ring], yoff, fadeEnd);
    static float s_cs[SKY_SECTORS + 1], s_sn[SKY_SECTORS + 1];
    static bool s_anglesReady = false;
    if (!s_anglesReady) {
        const float STEP = 6.2831853f / (float)SKY_SECTORS;
        for (int k = 0; k <= SKY_SECTORS; k++) { s_cs[k] = cosf(k * STEP); s_sn[k] = sinf(k * STEP); }
        s_anglesReady = true;
    }
    int i = 0;
    for (int sct = 0; sct < SKY_SECTORS; sct++) {
        float c0 = s_cs[sct], n0 = s_sn[sct], c1 = s_cs[sct + 1], n1 = s_sn[sct + 1];

        float r1 = SKY_RING_R[1];
        unsigned int cc = rc[0];
        unsigned int c1c = rc[1];
        v[i].color=cc;  v[i].x=0;       v[i].y=0; v[i].z=0;       i++;
        v[i].color=c1c; v[i].x=r1 * c0; v[i].y=0; v[i].z=r1 * n0; i++;
        v[i].color=c1c; v[i].x=r1 * c1; v[i].y=0; v[i].z=r1 * n1; i++;
        for (int ring = 1; ring + 1 < SKY_RINGS; ring++) {
            float ra = SKY_RING_R[ring], rb = SKY_RING_R[ring + 1];

            unsigned int ca = rc[ring], cb = rc[ring + 1];
            v[i].color=ca; v[i].x=ra*c0; v[i].y=0; v[i].z=ra*n0; i++;
            v[i].color=cb; v[i].x=rb*c0; v[i].y=0; v[i].z=rb*n0; i++;
            v[i].color=cb; v[i].x=rb*c1; v[i].y=0; v[i].z=rb*n1; i++;
            v[i].color=ca; v[i].x=ra*c0; v[i].y=0; v[i].z=ra*n0; i++;
            v[i].color=cb; v[i].x=rb*c1; v[i].y=0; v[i].z=rb*n1; i++;
            v[i].color=ca; v[i].x=ra*c1; v[i].y=0; v[i].z=ra*n1; i++;
        }
    }
    dcacheFlush(v, (size_t)SKY_MESH_VERTS * sizeof(ColorVertex));
}

static void renderSky(float px, float py, float pz) {
    g_renderer.StateSetTextureEnable(false);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetFaceCull(false);

    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetDepthWrite(false);

    RenderVec3 t = { px, py + SKY_DOME_OFFSET, pz };
    g_renderer.MatrixTranslateV(&t);

    const unsigned int dc = g_skyDomeColorNow;
    const unsigned int fc = g_skyColorNow;

    static struct { ColorVertex* v; unsigned int dc, fc; } s_dome[MAX_LOCAL_PLAYERS];
    ColorVertex*& v = s_dome[currentPlayerSlot()].v;
    unsigned int &builtDc = s_dome[currentPlayerSlot()].dc, &builtFc = s_dome[currentPlayerSlot()].fc;
    if (!v) {
        v = (ColorVertex*)memalign(16, (size_t)SKY_MESH_VERTS * sizeof(ColorVertex));
        if (!v) {

            g_renderer.StateSetDepthTestEnable(true);
            g_renderer.StateSetDepthWrite(true);
            return;
        }
    }
    if (dc != builtDc || fc != builtFc) {
        builtDc = dc; builtFc = fc;
        skyBuildDisc(v, dc, fc, SKY_DOME_OFFSET);
    }

    g_renderer.StateSetFogEnable(false);
    renderC3dKeep(v);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, SKY_MESH_VERTS, v, Renderer::VERTEX_TYPE_PC);
    g_renderer.StateSetFogEnable(true);

    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetDepthTestEnable(true);
    g_renderer.StateSetTextureEnable(true);
}

static void renderSkyVoid(float px, float py, float pz) {
    g_renderer.StateSetTextureEnable(false);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    const unsigned int fc = g_skyColorNow;

    {

        if (py > VOID_PLANE_Y) {
        float dy = py - VOID_PLANE_Y;
        int dyKey = (int)(dy * 0.125f);
        const unsigned int vc = g_voidColorNow;

        extern float g_viewDistEff;
        float voidFade = 0.8f * g_viewDistEff;
        if (voidFade < 8.0f) voidFade = 8.0f;
        if (voidFade > SKY_FOG_FAR) voidFade = SKY_FOG_FAR;
        static struct Plane { ColorVertex* v; unsigned int vc, fc; int dy; float fade; } s_plane[MAX_LOCAL_PLAYERS];
        Plane& pl = s_plane[currentPlayerSlot()];
        ColorVertex*& vv = pl.v;
        if (!vv) vv = (ColorVertex*)memalign(16, (size_t)SKY_MESH_VERTS * sizeof(ColorVertex));
        if (vv && (vc != pl.vc || fc != pl.fc || dyKey != pl.dy || voidFade != pl.fade)) {
            pl.vc = vc; pl.fc = fc; pl.dy = dyKey; pl.fade = voidFade;
            skyBuildDisc(vv, vc, fc, (float)dyKey * 8.0f, voidFade);
        }
        if (vv) {
            g_renderer.MatrixSetIdentity();

            float vy = VOID_PLANE_Y;
            if (vy > py - VOID_MIN_GAP) vy = py - VOID_MIN_GAP;
            RenderVec3 vt = { px, vy, pz };
            g_renderer.MatrixTranslateV(&vt);
            g_renderer.StateSetFogEnable(false);
            renderC3dKeep(vv);
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, SKY_MESH_VERTS, vv, Renderer::VERTEX_TYPE_PC);
            g_renderer.StateSetFogEnable(true);
            g_renderer.MatrixSetIdentity();
        }
        }

        if (py < VOID_PLANE_Y) {
            static struct { ColorVertex* v; unsigned int fc; } s_cap[MAX_LOCAL_PLAYERS];
            ColorVertex*& cv = s_cap[currentPlayerSlot()].v;
            unsigned int& cBuiltFc = s_cap[currentPlayerSlot()].fc;
            if (!cv) cv = (ColorVertex*)memalign(16, (size_t)SKY_MESH_VERTS * sizeof(ColorVertex));
            if (cv && fc != cBuiltFc) {
                cBuiltFc = fc;
                skyBuildDisc(cv, 0xFF000000u, fc, VOID_CAP_GAP);
            }
            if (cv) {
                g_renderer.MatrixSetIdentity();
                RenderVec3 bt = { px, py - VOID_CAP_GAP, pz };
                g_renderer.MatrixTranslateV(&bt);
                g_renderer.StateSetFogEnable(false);
                renderC3dKeep(cv);
                g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, SKY_MESH_VERTS, cv, Renderer::VERTEX_TYPE_PC);
                g_renderer.StateSetFogEnable(true);
                g_renderer.MatrixSetIdentity();
            }
        }
    }

    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetDepthTestEnable(true);
    g_renderer.StateSetTextureEnable(true);

    g_renderer.StateSetFaceCull(true);
}

int g_cloudMode = 1;

static float        s_worldFogNear  = 0.0f;
static float        s_worldFogFar   = WORLD_VIEW_DIST;
static unsigned int s_worldFogColor = SKY_COLOR;

void worldFogBlack(bool black) {
    g_renderer.StateSetFog(s_worldFogNear, s_worldFogFar, black ? 0u : s_worldFogColor);
}

#define CLOUD_FAST_HEIGHT activeLevelSource().cloudHeight()

#define CLOUD_HEIGHT      CLOUD_FAST_HEIGHT

#define CLOUD_FAR         320.0f

#define CLOUD_SECTORS 24

static const float CLOUD_RING_R[] = { 0.0f, 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f, 8.0f, 16.0f,
                                      30.0f, 60.0f, 110.0f, 180.0f, 256.0f };
#define CLOUD_RINGS      ((int)(sizeof(CLOUD_RING_R) / sizeof(CLOUD_RING_R[0])))
#define CLOUD_DISC_VERTS (CLOUD_SECTORS * 3 + (CLOUD_RINGS - 2) * CLOUD_SECTORS * 6)

static CloudFastVertex* g_cloudFastMesh = 0;
static int g_cloudFastVerts = 0;

static bool buildCloudFastMesh(void) {
    if (g_cloudFastMesh) return true;
    g_cloudFastMesh = (CloudFastVertex*)memalign(16,
                          CLOUD_DISC_VERTS * sizeof(CloudFastVertex));
    if (!g_cloudFastMesh) return false;

    float cs[CLOUD_SECTORS + 1], sn[CLOUD_SECTORS + 1];
    for (int k = 0; k <= CLOUD_SECTORS; k++) {
        float ang = (float)k * (6.2831853f / (float)CLOUD_SECTORS);
        cs[k] = cosf(ang); sn[k] = sinf(ang);
    }

    CloudFastVertex* v = g_cloudFastMesh;
    int n = 0;
    #define CLOUD_PUT(RX, RZ) do {                                  \
        float wx_ = (RX), wz_ = (RZ);                               \
        v[n].u = wx_; v[n].v = wz_;                                 \
        v[n].x = wx_; v[n].y = 0.0f; v[n].z = wz_; n++;             \
    } while (0)
    for (int k = 0; k < CLOUD_SECTORS; k++) {
        float c0 = cs[k], n0 = sn[k], c1 = cs[k + 1], n1 = sn[k + 1];
        float r1 = CLOUD_RING_R[1];
        CLOUD_PUT(0.0f, 0.0f);
        CLOUD_PUT(r1 * c0, r1 * n0);
        CLOUD_PUT(r1 * c1, r1 * n1);
        for (int ring = 1; ring + 1 < CLOUD_RINGS; ring++) {
            float ra = CLOUD_RING_R[ring], rb = CLOUD_RING_R[ring + 1];
            CLOUD_PUT(ra * c0, ra * n0);
            CLOUD_PUT(rb * c0, rb * n0);
            CLOUD_PUT(rb * c1, rb * n1);
            CLOUD_PUT(ra * c0, ra * n0);
            CLOUD_PUT(rb * c1, rb * n1);
            CLOUD_PUT(ra * c1, ra * n1);
        }
    }
    #undef CLOUD_PUT

    g_cloudFastVerts = n;
    dcacheFlush(g_cloudFastMesh, (size_t)n * sizeof(CloudFastVertex));
    return true;
}

static void renderCloudsFast(float alpha, float px, float py, float pz) {
    (void)py;
    if (!g_haveClouds) return;

    if (!buildCloudFastMesh()) return;

    textureBind(&g_clouds);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetDepthTestEnable(true);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetTextureWrap(false);

    RenderVec3 t = { px, CLOUD_FAST_HEIGHT, pz };
    g_renderer.MatrixTranslateV(&t);

    const float TEX_SPAN = 2048.0f;
    const float inv      = 1.0f / TEX_SPAN;
    float scroll = fmodf(((float)g_cloudTicks + alpha) * 0.03f, TEX_SPAN);
    float uo = fmodf(px + scroll, TEX_SPAN) * inv;
    float vo = fmodf(pz,          TEX_SPAN) * inv;

    g_renderer.StateSetTextureScale(inv, inv);
    g_renderer.StateSetTextureOffset(uo, vo);

    g_renderer.StateSetColour(g_cloudColorNow);

    renderC3dKeep(g_cloudFastMesh);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, g_cloudFastVerts, g_cloudFastMesh, Renderer::VERTEX_TYPE_PT);

    g_renderer.StateSetTextureScale(1.0f, 1.0f);
    g_renderer.StateSetTextureOffset(0.0f, 0.0f);
    g_renderer.StateSetColour(0xFFFFFFFFu);

}

#define CLOUD_THICKNESS  4.0f
#define CLOUD_CELL       12.0f
#define CLOUD_CELLS      32

#define CLOUD_SUB        10
#define CLOUD_SUB_NEAR   3
#define CLOUD_NEAR_GAP   24.0f
#define CLOUD_SUB_VERTS  ((CLOUD_SUB * CLOUD_SUB * 2 + 4 * CLOUD_SUB * (int)CLOUD_THICKNESS) * 6)

#define CLOUD_MAX_VERTS  (CLOUD_CELLS * CLOUD_CELLS * 36)
static CloudVertex* g_cloudVertices = 0;
static int   g_numCloudVertices = 0;
static float g_lastCloudPx = -999999.0f;
static float g_lastCloudPz = -999999.0f;
static float g_lastCloudSnappedOffset = -999999.0f;
static bool  g_lastWasInClouds = false;
static float g_lastCloudY = 0.0f;
static bool  g_lastWasNearLayer = false;

#define CLOUD_TINT_KEY(c) ((c) & 0x00F8F8F8u)
static unsigned int g_lastCloudColor = 0xFFFFFFFFu;
static int s_cloudTexGen = 0;

#define CLOUD_CELLS_TWO 22
static int cloudCells() { return g_level.localCount() > 1 ? CLOUD_CELLS_TWO : CLOUD_CELLS; }
static int s_cloudShared = 0, s_cloudGen = 1;
static int s_cloudBuilt = 0;
PLAYER_STATE(s_cloudBuilt)
PLAYER_STATE(g_numCloudVertices)
PLAYER_STATE(g_lastCloudPx)
PLAYER_STATE(g_lastCloudPz)
PLAYER_STATE(g_lastCloudSnappedOffset)
PLAYER_STATE(g_lastWasInClouds)
PLAYER_STATE(g_lastCloudY)
PLAYER_STATE(g_lastWasNearLayer)
PLAYER_STATE(g_lastCloudColor)
PLAYER_STATE(s_cloudTexGen)

static void renderCloudsFancy(float alpha, float px, float py, float pz) {
    if (!g_haveClouds || !g_clouds.data) return;
    if (!g_cloudVertices) {
        g_cloudVertices = (CloudVertex*)memalign(16, CLOUD_MAX_VERTS * sizeof(CloudVertex));
        if (!g_cloudVertices) return;
    }
    const int cells = cloudCells();
    const bool two = cells != CLOUD_CELLS;
    if (cells != s_cloudShared) { s_cloudShared = cells; s_cloudGen++; }
    const int maxVerts = two ? CLOUD_MAX_VERTS / 2 : CLOUD_MAX_VERTS;
    CloudVertex* const verts = g_cloudVertices + (two ? g_level.currentPlayerIdx() * maxVerts : 0);

    const float qS = CLOUD_CELL;
    const int   texW = g_clouds.texW, texH = g_clouds.texH;

    unsigned char baseB = (g_cloudColorNow >> 16) & 0xFF;
    unsigned char baseG = (g_cloudColorNow >> 8)  & 0xFF;
    unsigned char baseR =  g_cloudColorNow        & 0xFF;

    bool inClouds = (py >= CLOUD_HEIGHT - CLOUD_THICKNESS - 2.0f && py <= CLOUD_HEIGHT + 2.0f);

    bool nearLayer = fabsf(py - CLOUD_HEIGHT) < CLOUD_NEAR_GAP;
    unsigned int aTop = inClouds ? 0xC0 : 0xD0, aSide = inClouds ? 0xB0 : 0xC0,
                 aBot = inClouds ? 0x90 : 0xAA;
    #define CLOUD_COL(a, f) (((unsigned int)(a) << 24) \
        | ((unsigned int)(baseB * (f)) << 16) | ((unsigned int)(baseG * (f)) << 8) \
        | (unsigned int)(baseR * (f)))
    unsigned int colorTop    = CLOUD_COL(aTop,  1.0f);
    unsigned int colorSide   = CLOUD_COL(aSide, 1.0f);
    unsigned int colorBottom = CLOUD_COL(aBot,  0.75f);
    #undef CLOUD_COL

    float cloudOffset  = fmodf(((float)g_cloudTicks + alpha) * 0.0375f, texW * qS);
    float gridPx = floorf(px / qS) * qS, gridPz = floorf(pz / qS) * qS;
    float snappedOffset = floorf(cloudOffset / qS) * qS;
    float slideOffset   = cloudOffset - snappedOffset;

    if (s_cloudBuilt != s_cloudGen || gridPx != g_lastCloudPx || gridPz != g_lastCloudPz ||
        snappedOffset != g_lastCloudSnappedOffset || inClouds != g_lastWasInClouds ||
        nearLayer != g_lastWasNearLayer || CLOUD_HEIGHT != g_lastCloudY ||
        CLOUD_TINT_KEY(g_cloudColorNow) != g_lastCloudColor || textureGeneration() != s_cloudTexGen) {
        s_cloudBuilt = s_cloudGen;
        s_cloudTexGen = textureGeneration();
        g_lastCloudPx = gridPx; g_lastCloudPz = gridPz;
        g_lastCloudSnappedOffset = snappedOffset; g_lastWasInClouds = inClouds;
        g_lastWasNearLayer = nearLayer;
        g_lastCloudY = CLOUD_HEIGHT;
        g_lastCloudColor = CLOUD_TINT_KEY(g_cloudColorNow);

        const unsigned short* px16 = (const unsigned short*)g_clouds.data;

        struct Solid {
            const unsigned short* p; int w, h; float qS, off;
            bool operator()(float wx, float wz) const {
                int x = (int)floorf((wx + off) / qS) % w; if (x < 0) x += w;
                int y = (int)floorf(wz / qS) % h;         if (y < 0) y += h;
                return (p[y * w + x] & 0x8000) != 0;
            }
        } isSolid = { px16, texW, texH, qS, snappedOffset };

        int n = 0;
        CloudVertex* v = verts;
        for (int cx = -cells / 2; cx < cells / 2; cx++) {
            for (int cz = -cells / 2; cz < cells / 2; cz++) {
                float x0 = gridPx + cx * qS, z0 = gridPz + cz * qS;
                if (!isSolid(x0, z0)) continue;
                if (n + CLOUD_SUB_VERTS > maxVerts) break;

                float x1 = gridPx + (cx + 1) * qS, z1 = gridPz + (cz + 1) * qS;
                float y0 = CLOUD_HEIGHT - CLOUD_THICKNESS, y1 = CLOUD_HEIGHT;

                float texX = fmodf(x0 + snappedOffset, texW * qS); if (texX < 0) texX += texW * qS;
                float texZ = fmodf(z0, texH * qS);                 if (texZ < 0) texZ += texH * qS;
                float u0 = texX / (texW * qS), u1 = (texX + qS) / (texW * qS);
                float v0 = texZ / (texH * qS), v1 = (texZ + qS) / (texH * qS);

                #define CLOUD_QUAD(tu0, tv0, tu1, tv1, col, ax,ay,az, bx,by,bz, cx_,cy_,cz_, dx,dy,dz) \
                    do { \
                        v[n++] = { tu0, tv0, col, ax,  ay,  az  }; \
                        v[n++] = { tu0, tv1, col, cx_, cy_, cz_ }; \
                        v[n++] = { tu1, tv0, col, bx,  by,  bz  }; \
                        v[n++] = { tu1, tv0, col, bx,  by,  bz  }; \
                        v[n++] = { tu0, tv1, col, cx_, cy_, cz_ }; \
                        v[n++] = { tu1, tv1, col, dx,  dy,  dz  }; \
                    } while (0)

                float uM = (u0 + u1) * 0.5f, vM = (v0 + v1) * 0.5f;
                bool openL = !isSolid(x0 - qS, z0), openR = !isSolid(x0 + qS, z0);
                bool openF = !isSolid(x0, z0 - qS), openB = !isSolid(x0, z0 + qS);

                bool inner = (cx >= -1 && cx <= 1 && cz >= -1 && cz <= 1);
                bool ring  = (cx >= -2 && cx <= 2 && cz >= -2 && cz <= 2);
                int sub  = (inClouds && inner && !two) ? CLOUD_SUB
                         : (nearLayer && ring) ? CLOUD_SUB_NEAR : 1;
                int vsub = (sub == 1) ? 1 : (int)CLOUD_THICKNESS;
                float sx = qS / sub, sy = CLOUD_THICKNESS / vsub;

                for (int i = 0; i < sub; i++) {

                    float ax0 = (i == 0)       ? x0 : x0 + i * sx;
                    float ax1 = (i == sub - 1) ? x1 : x0 + (i + 1) * sx;
                    float au0 = u0 + (u1 - u0) * i / sub, au1 = u0 + (u1 - u0) * (i + 1) / sub;
                    for (int j = 0; j < sub; j++) {
                        float az0 = (j == 0)       ? z0 : z0 + j * sx;
                        float az1 = (j == sub - 1) ? z1 : z0 + (j + 1) * sx;
                        float av0 = v0 + (v1 - v0) * j / sub, av1 = v0 + (v1 - v0) * (j + 1) / sub;

                        CLOUD_QUAD(au0, av0, au1, av1, colorBottom,
                                   ax0,y0,az1, ax1,y0,az1, ax0,y0,az0, ax1,y0,az0);
                        CLOUD_QUAD(au0, av0, au1, av1, colorTop,
                                   ax0,y1,az0, ax1,y1,az0, ax0,y1,az1, ax1,y1,az1);

                        for (int k = 0; k < vsub; k++) {

                            float ay0 = y0 + k * sy, ay1 = y0 + (k + 1) * sy;
                            if (openL && i == 0)
                                CLOUD_QUAD(uM,vM,uM,vM, colorSide, x0,ay1,az0, x0,ay1,az1, x0,ay0,az0, x0,ay0,az1);
                            if (openR && i == sub - 1)
                                CLOUD_QUAD(uM,vM,uM,vM, colorSide, x1,ay1,az1, x1,ay1,az0, x1,ay0,az1, x1,ay0,az0);
                            if (openF && j == 0)
                                CLOUD_QUAD(uM,vM,uM,vM, colorSide, ax1,ay1,z0, ax0,ay1,z0, ax1,ay0,z0, ax0,ay0,z0);
                            if (openB && j == sub - 1)
                                CLOUD_QUAD(uM,vM,uM,vM, colorSide, ax0,ay1,z1, ax1,ay1,z1, ax0,ay0,z1, ax1,ay0,z1);
                        }
                    }
                }
                #undef CLOUD_QUAD
            }
        }
        g_numCloudVertices = n;

        if (n) dcacheFlush(verts, n * sizeof(CloudVertex));
    }
    if (!g_numCloudVertices) return;
    renderC3dKeep(verts);

    textureBind(&g_clouds);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetFrontFaceCCW(true);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetDepthTestEnable(true);
    g_renderer.StateSetTextureWrap(false);
    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST, Renderer::TEXFILTER_NEAREST);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 slide = { -slideOffset, 0.0f, 0.0f };
    g_renderer.MatrixTranslateV(&slide);

    const Renderer::eVertexType fmt = Renderer::VERTEX_TYPE_PCT;

    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0x00000000, 0xFFFFFFFF);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, g_numCloudVertices, verts, fmt);
    if (inClouds) {
        g_renderer.StateSetFrontFaceCCW(false);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, g_numCloudVertices, verts, fmt);
        g_renderer.StateSetFrontFaceCCW(true);
    }

    g_renderer.StateSetDepthWrite(false);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, g_numCloudVertices, verts, fmt);
    if (inClouds) {
        g_renderer.StateSetFrontFaceCCW(false);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, g_numCloudVertices, verts, fmt);
    }

    g_renderer.MatrixPop();

}

static void renderCloudPass(float a, float px, float py, float pz) {
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixSetIdentity();
    g_renderer.StateSetFogEnable(true);

    bool fancy = (g_cloudMode == 2);
    float distToCloud = fabsf((fancy ? CLOUD_HEIGHT : CLOUD_FAST_HEIGHT) - py);
    float cloudFogNear = distToCloud * 0.8f;
    if (cloudFogNear < 32.0f) cloudFogNear = 32.0f;

    g_renderer.StateSetFog(cloudFogNear, fancy ? 280.0f * cloudCells() / CLOUD_CELLS : distToCloud + 64.0f, g_clearColorNow);

    if (fancy) renderCloudsFancy(a, px, py, pz);
    else       renderCloudsFast(a, px, py, pz);

    g_renderer.StateSetFrontFaceCCW(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetDepthTestEnable(true);
    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetColour(0xFFFFFFFFu);

    g_renderer.StateSetFog(s_worldFogNear, s_worldFogFar, s_worldFogColor);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixSetIdentity();
}

void cloudFreeMesh(void) {
    renderC3dKeep(0);
    free(g_cloudVertices);
    g_cloudVertices = 0;
    g_numCloudVertices = 0;
    s_cloudGen++;
    free(g_cloudFastMesh);
    g_cloudFastMesh = 0;
    g_cloudFastVerts = 0;
    g_lastCloudPx = g_lastCloudPz = g_lastCloudSnappedOffset = -999999.0f;
}

static void overlayDraw(const Texture* tex, float u, float v, float uw, float vh, unsigned int color) {
    int sx, sy;
    g_renderer.UiSpare(&sx, &sy);
#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    extern int renderGxMargins();
    sx += renderGxMargins(); sy += renderGxMargins();
#endif
    spriteDraw(tex, -sx, -sy, 480 + 2 * sx, 272 + 2 * sy, u, v, uw, vh, color);
}

static void drawInWallOverlay(float ix, float iy, float iz) {
    if (!g_haveTerrain) return;

    int hx = Mth::floor(ix), hy = Mth::floor(iy), hz = Mth::floor(iz);
    unsigned char id = worldBlock(&g_world, hx, hy, hz);
    if (!isOpaque(id)) return;
    int col, row; unsigned int tint;
    tileForBlock(id, worldData(&g_world, hx, hy, hz), F_LEFT, &col, &row, &tint);

    const unsigned int color = 0xFF1A1A1Au;
    textureBind(&g_terrain);

    g_renderer.StateSetBlendEnable(false);
    overlayDraw(&g_terrain, col * 16.0f, row * 16.0f, 16.0f, 16.0f, color);
    g_renderer.StateSetBlendEnable(true);
}

static void drawPortalOverlay(float a) {
    const LocalPlayer* p = g_level.player;
    if (!p || !g_haveTerrain) return;
    if (p->hasEffect(MobEffect::CONFUSION)) return;
    float br = p->oPortalTime + (p->portalTime - p->oPortalTime) * a;
    if (br <= 0) return;
    if (br < 1) { br = br * br; br = br * br; br = br * 0.8f + 0.2f; }
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    textureBindNoMip(&g_terrain);
    const unsigned int al = (unsigned int)(br * 255.0f);
    overlayDraw(&g_terrain, 14 * 16.0f, 0.0f, 16.0f, 16.0f, (al << 24) | 0x00FFFFFFu);
    g_renderer.StateSetAlphaTestEnable(true);
}

static void drawPumpkinOverlay() {
    extern int g_thirdPerson;
    if (g_thirdPerson != 0 || !g_level.player) return;
    ItemInstance* head = g_level.player->getArmor(ArmorItem::SLOT_HEAD);
    if (!head || head->isNull() || head->id != BLOCK_PUMPKIN) return;
    static Texture tex;
    static int state = 0;
    if (state == 0) state = loadTex16(&tex, "data/images/misc/pumpkinblur.png", TEX_FMT_4444) ? 1 : -1;
    if (state < 0) return;
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    textureBind(&tex);
    overlayDraw(&tex, 0, 0, (float)tex.realW, (float)tex.realH, 0xFFFFFFFFu);

    g_renderer.StateSetAlphaTestEnable(true);
}

static void fireScreenEffect() {
    if (!g_level.player || !g_level.player->isOnFire()) return;

    g_renderer.SetupPerspective(handFov(), 0.02f, 4.0f);
    g_renderer.StateSetDepthTestEnable(false);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetFogEnable(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    textureBindNoMip(&g_terrain);
    struct V { float u, v; unsigned int c; float x, y, z; };
    const unsigned int col = 0xE6FFFFFFu;
    const float size = 1.0f, z0 = -0.5f;
    const float x0 = -size / 2, x1 = x0 + size, y0 = -size / 2, y1 = y0 + size;

    const float T = 1.0f / 16.0f, HT = T / 32.0f;
    for (int i = 0; i < 2; i++) {
        const float u0 = 15.0f * T + HT, u1 = 16.0f * T - HT;
        const float v0 = (1 + i) * T + HT, v1 = (2 + i) * T - HT;
        g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
        g_renderer.MatrixSetIdentity();
        RenderVec3 tr = { -(i * 2 - 1) * 0.24f, -0.3f, 0.0f };
        g_renderer.MatrixTranslateV(&tr);
        g_renderer.MatrixRotateY((i * 2 - 1) * 10.0f * DEG2RAD);
        V* q = (V*)g_renderer.FrameAlloc(4 * sizeof(V));
        if (!q) break;
        q[0] = { u1, v1, col, x0, y0, z0 };
        q[1] = { u0, v1, col, x1, y0, z0 };
        q[2] = { u0, v0, col, x1, y1, z0 };
        q[3] = { u1, v0, col, x0, y1, z0 };
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_FAN, 4, q, Renderer::VERTEX_TYPE_PCT);
    }

    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetFogEnable(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetDepthTestEnable(true);
}

static bool s_portalWarp = false;
static RenderMatrix s_portalWarpM;
static void portalWarpSetup(float a) {
    const LocalPlayer* p = g_level.player;
    const float pt = p ? p->oPortalTime + (p->portalTime - p->oPortalTime) * a : 0.0f;
    s_portalWarp = pt > 0;
    if (!s_portalWarp) return;
    float skew = 5 / (pt * pt + 5) - pt * 0.04f;
    skew *= skew;

    const float multiplier = p->hasEffect(MobEffect::CONFUSION) ? 7.0f : 20.0f;
    const float ang = (g_cloudTicks + a) * multiplier * DEG2RAD;

    const float c = cosf(ang), s = sinf(ang), t = 1 - c, k = 0.70710678f;
    const float ax = 0, ay = k, az = k;
    float Rm[3][3] = {
        { t*ax*ax + c,    t*ax*ay - s*az, t*ax*az + s*ay },
        { t*ax*ay + s*az, t*ay*ay + c,    t*ay*az - s*ax },
        { t*ax*az - s*ay, t*ay*az + s*ax, t*az*az + c    } };
    const float sc[3] = { 1 / skew, 1, 1 };
    float M[3][3];
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++) {
            float v = 0;
            for (int q = 0; q < 3; q++) v += Rm[i][q] * sc[q] * Rm[j][q];
            M[i][j] = v;
        }

    s_portalWarpM.m[0] = M[0][0]; s_portalWarpM.m[1] = M[1][0]; s_portalWarpM.m[2] = M[2][0]; s_portalWarpM.m[3] = 0;
    s_portalWarpM.m[4] = M[0][1]; s_portalWarpM.m[5] = M[1][1]; s_portalWarpM.m[6] = M[2][1]; s_portalWarpM.m[7] = 0;
    s_portalWarpM.m[8] = M[0][2]; s_portalWarpM.m[9] = M[1][2]; s_portalWarpM.m[10] = M[2][2]; s_portalWarpM.m[11] = 0;
    s_portalWarpM.m[12] = 0; s_portalWarpM.m[13] = 0; s_portalWarpM.m[14] = 0; s_portalWarpM.m[15] = 1;
}

static void loadWorldView(float ex, float ey, float ez,
                          float cx, float cy, float cz, float roll,
                          float bx, float by, float bz) {
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_VIEW);
    g_renderer.MatrixSetIdentity();
    if (s_portalWarp) g_renderer.MatrixMult(s_portalWarpM.m);
    if (roll != 0.0f) g_renderer.MatrixRotateZ(roll * DEG2RAD);
    RenderVec3 eye = { ex - bx, ey - by, ez - bz };
    RenderVec3 ctr = { cx - bx, cy - by, cz - bz };
    RenderVec3 up  = { 0.0f, 1.0f, 0.0f };
    g_renderer.MatrixLookAtV(&eye, &ctr, &up);
}

static void renderCrack(float ex, float ey, float ez, int bx, int by, int bz, float progress) {
    if (progress <= 0.0f || !g_haveTerrain) return;
    unsigned char id   = worldBlock(&g_world, bx, by, bz);

    if (id == BLOCK_AIR) return;

    int stage = (int)(progress * 10.0f);
    if (stage < 0) stage = 0; else if (stage > 9) stage = 9;

    {

        static ChunkVertex s_shape[MESH_BLOCK_SHAPE_MAX];
        const int total = meshBlockShape(&g_world, bx, by, bz, s_shape);
        if (total == 0 || total > MESH_BLOCK_SHAPE_MAX) return;
        if (total > 0) {
            ChunkVertex* mesh = (ChunkVertex*)g_renderer.FrameAlloc(total * sizeof(ChunkVertex));
            if (!mesh) return;
            memcpy(mesh, s_shape, total * sizeof(ChunkVertex));
            const float T = 1.0f / 16.0f;
            for (int t = 0; t + 2 < total; t += 3) {
                ChunkVertex* v = mesh + t;

                const int col = (int)floorf((v[0].u + v[1].u + v[2].u) / (3.0f * T));
                const int row = (int)floorf((v[0].v + v[1].v + v[2].v) / (3.0f * T));
                const float du = (stage - col) * T, dv = (15 - row) * T;
                for (int k = 0; k < 3; k++) {
                    v[k].u += du; v[k].v += dv;
                    v[k].color = 0xFFFFFFFFu;
                }
            }
            textureBind(&g_terrain);
            if (g_terrain.mipCount && !g_noMipmap) g_renderer.StateSetTextureLodConst(0.0f);
            g_renderer.StateSetBlendEnable(true);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_OTHER_COLOUR, Renderer::BLEND_FIX);

            g_renderer.StateSetFrontFaceCCW(true);
            g_renderer.StateSetFaceCull(true);
            g_renderer.StateSetDepthWrite(false);
            g_renderer.StateSetDepthBias(Renderer::OVERLAY_DEPTH_BIAS);
            g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
            g_renderer.MatrixPush();
            g_renderer.MatrixSetIdentity();
            extern float g_relBaseX, g_relBaseY, g_relBaseZ;
            RenderVec3 tr = { -g_relBaseX, -g_relBaseY, -g_relBaseZ };
            g_renderer.MatrixTranslateV(&tr);
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, total, mesh, Renderer::VERTEX_TYPE_PCT);
            g_renderer.MatrixPop();
            if (g_terrain.mipCount && !g_noMipmap) textureMipAuto();
            g_renderer.StateSetDepthBias(0);
            g_renderer.StateSetDepthWrite(true);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
            return;
        }

    }

    float boxes[TILE_MAX_BOXES][6];
    int nb = worldSelectionBoxes(&g_world, bx, by, bz, boxes);
    if (nb <= 0) return;

    const float EPS = Renderer::OVERLAY_DEPTH_BIAS < 80 ? 0.002f : 0.01f;
    const float T   = 1.0f / 16.0f;
    const float HT  = T / 32.0f;

    const float cu0 = stage * T + HT, cu1 = (stage + 1) * T - HT;
    const float cv0 = 15 * T + HT,    cv1 = 16 * T - HT;

    static const unsigned char FQ[6][4][3] = {
        {{0,1,0},{1,1,0},{1,1,1},{0,1,1}},
        {{0,0,0},{1,0,0},{1,0,1},{0,0,1}},
        {{0,0,1},{1,0,1},{1,1,1},{0,1,1}},
        {{0,0,0},{1,0,0},{1,1,0},{0,1,0}},
        {{1,0,0},{1,0,1},{1,1,1},{1,1,0}},
        {{0,0,0},{0,0,1},{0,1,1},{0,1,0}},
    };
    static const int   TRI[6]    = {0,1,2,2,3,0};

    static const signed char FAXIS[6] = { 1, 1, 2, 2, 0, 0 };
    static const signed char FSIGN[6] = { 1,-1, 1,-1, 1,-1 };

    ChunkVertex* mesh = (ChunkVertex*)g_renderer.FrameAlloc(nb * 36 * sizeof(ChunkVertex));
    if (!mesh) return;
    int total = 0;
    for (int b = 0; b < nb; b++) {
        float lo[3] = { boxes[b][0] - EPS, boxes[b][1] - EPS, boxes[b][2] - EPS };
        float hi[3] = { boxes[b][3] + EPS, boxes[b][4] + EPS, boxes[b][5] + EPS };
        const float eye[3] = { ex, ey, ez };
        for (int f = 0; f < 6; f++) {
            int ax = FAXIS[f];
            bool facing = FSIGN[f] > 0 ? (eye[ax] > hi[ax]) : (eye[ax] < lo[ax]);
            if (!facing) continue;
            for (int t = 0; t < 6; t++) {
                const unsigned char* c = FQ[f][TRI[t]];
                ChunkVertex& v = mesh[total++];
                v.color = 0xFFFFFFFFu;
                v.x = c[0] ? hi[0] : lo[0];
                v.y = c[1] ? hi[1] : lo[1];
                v.z = c[2] ? hi[2] : lo[2];

                float fx = v.x - bx, fy = v.y - by, fz = v.z - bz;
                if (fx < 0) fx = 0; else if (fx > 1) fx = 1;
                if (fy < 0) fy = 0; else if (fy > 1) fy = 1;
                if (fz < 0) fz = 0; else if (fz > 1) fz = 1;

                float tu, tv;
                if (ax == 1)      { tu = fx;        tv = fz; }
                else if (ax == 2) { tu = FSIGN[f] > 0 ? fx : 1 - fx;
                                    tv = 1 - fy; }
                else              { tu = FSIGN[f] > 0 ? 1 - fz : fz;
                                    tv = 1 - fy; }
                v.u = cu0 + tu * (cu1 - cu0);
                v.v = cv0 + tv * (cv1 - cv0);
            }
        }
    }
    if (total <= 0) return;

    textureBind(&g_terrain);

    if (g_terrain.mipCount && !g_noMipmap) g_renderer.StateSetTextureLodConst(0.0f);
    g_renderer.StateSetBlendEnable(true);

    g_renderer.StateSetBlendFunc(Renderer::BLEND_OTHER_COLOUR, Renderer::BLEND_FIX);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetDepthWrite(false);

    g_renderer.StateSetDepthBias(Renderer::OVERLAY_DEPTH_BIAS);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    extern float g_relBaseX, g_relBaseY, g_relBaseZ;
    RenderVec3 tr = { -g_relBaseX, -g_relBaseY, -g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, total, mesh, Renderer::VERTEX_TYPE_PCT);
    g_renderer.MatrixPop();
    if (g_terrain.mipCount && !g_noMipmap) textureMipAuto();
    g_renderer.StateSetDepthBias(0);

    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
}

static void renderMiningCrack(float ex, float ey, float ez) {
    if (g_mining.active)
        renderCrack(ex, ey, ez, g_mining.x, g_mining.y, g_mining.z, g_mining.progress);
#if MAX_LOCAL_PLAYERS > 1
    const MiningState& t = miningOfOther();
    if (g_level.localCount() > 1 && t.active) renderCrack(ex, ey, ez, t.x, t.y, t.z, t.progress);
#endif
    for (int i = 0; i < Level::MAX_TILE_CRACKS; i++) {
        Level::TileCrack& c = g_level.tileCracks[i];
        if (!c.id) continue;
        if (c.id > 0 && !g_level.getEntity(c.id)) { c.id = 0; continue; }

        bool beaten = false;
        for (int j = 0; j < Level::MAX_TILE_CRACKS && !beaten; j++) {
            const Level::TileCrack& o = g_level.tileCracks[j];
            if (j == i || !o.id || o.x != c.x || o.y != c.y || o.z != c.z) continue;
            beaten = o.progress > c.progress || (o.progress == c.progress && j < i);
        }
        if (beaten) continue;

        renderCrack(ex, ey, ez, c.x, c.y, c.z, (c.progress + 0.05f) / 10.0f);
    }
}

int g_blockOutline = 1;
static void renderSelectionOutline(float ex, float ey, float ez) {
    (void)ex; (void)ey; (void)ez;
    if (!g_blockOutline || g_photoPending) return;
    if (!g_worldBuilt || !g_level.player) return;

    float aimY = g_level.player->yRot, aimX = g_level.player->xRot;
#if defined(PLATFORM_ANDROID)
    if (inputTouchActive() && !inputTouchAiming() && !inputTouchCrosshair()) return;
    inputTouchPick(&aimY, &aimX);
#endif
    BlockHit hit = worldPick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z,
                             aimY, aimX, 5.0f);

    if (!hit.hit) return;
    unsigned char id = worldBlock(&g_world, hit.x, hit.y, hit.z);
    if (id == BLOCK_INVISIBLE_BEDROCK) return;

    float boxes[TILE_MAX_BOXES][6];
    int nb = worldSelectionBoxes(&g_world, hit.x, hit.y, hit.z, boxes);
    if (nb <= 0) return;

    if (isStairs(id)) {
        boxes[0][0] = (float)hit.x;     boxes[0][1] = (float)hit.y;     boxes[0][2] = (float)hit.z;
        boxes[0][3] = hit.x + 1.0f;     boxes[0][4] = hit.y + 1.0f;     boxes[0][5] = hit.z + 1.0f;
        nb = 1;
    }

    (void)id;
    extern float g_relBaseX, g_relBaseY, g_relBaseZ;
    RenderVec3 tr = { -g_relBaseX, -g_relBaseY, -g_relBaseZ };

    {
        const float GROW = 0.002f;
        const unsigned int COL = 0xFF000000u;

        static const unsigned char EDGE[12][2] = {
            {0,1},{1,3},{3,2},{2,0},
            {4,5},{5,7},{7,6},{6,4},
            {0,4},{1,5},{2,6},{3,7},
        };

        struct FillVtx { unsigned int color; float x, y, z; };

        FillVtx* v = (FillVtx*)g_renderer.FrameAlloc((nb * 24 > 108 ? nb * 24 : 108) * sizeof(FillVtx));
    if (!v) return;
        int n = 0;

        const float EPS = 1.0f / 512.0f;
        const float org[3] = { (float)hit.x, (float)hit.y, (float)hit.z };
        unsigned char occ = 0;
        bool snapped = true;

        for (int b = 0; b < nb && snapped; b++) {
            int h[6];
            for (int c = 0; c < 6; c++) {
                float local = (boxes[b][c] - org[c % 3]) * 2.0f;
                h[c] = (int)(local < 0.0f ? local - 0.5f : local + 0.5f);
                if (h[c] < 0 || h[c] > 2 || local - h[c] > EPS || h[c] - local > EPS) snapped = false;
            }
            if (!snapped) break;
            for (int oz = 0; oz < 2; oz++)
            for (int oy = 0; oy < 2; oy++)
            for (int ox = 0; ox < 2; ox++) {
                const int o[3] = { ox, oy, oz };
                bool inside = true;
                for (int a = 0; a < 3; a++)
                    if (o[a] < h[a] || o[a] + 1 > h[a + 3]) inside = false;
                if (inside) occ |= (unsigned char)(1 << (ox + 2 * oy + 4 * oz));
            }
        }

        if (snapped && occ) {

            static const bool kDrawEdge[16] = {
                false, true,  true,  false, true,  false, true,  true,
                true,  true,  false, true,  false, true,  true,  false
            };
            static const int PERP[3][2] = { {1,2}, {0,2}, {0,1} };

            for (int a = 0; a < 3; a++) {
                int p = PERP[a][0], q = PERP[a][1];
                for (int i = 0; i <= 2; i++)
                for (int j = 0; j <= 2; j++)
                for (int k = 0; k < 2; k++) {
                    int mask = 0;
                    for (int dv = 0; dv < 2; dv++)
                    for (int du = 0; du < 2; du++) {
                        int o[3];
                        o[a] = k; o[p] = i - 1 + du; o[q] = j - 1 + dv;
                        if (o[p] < 0 || o[p] > 1 || o[q] < 0 || o[q] > 1) continue;
                        if (occ & (1 << (o[0] + 2 * o[1] + 4 * o[2]))) mask |= 1 << (du + 2 * dv);
                    }
                    if (!kDrawEdge[mask]) continue;

                    for (int e = 0; e < 2; e++) {
                        int c[3];
                        c[a] = k + e; c[p] = i; c[q] = j;
                        FillVtx& fv = v[n++];
                        fv.color = COL;
                        float w3[3];
                        for (int ax = 0; ax < 3; ax++)
                            w3[ax] = org[ax] + (c[ax] == 0 ? -GROW : c[ax] == 2 ? 1.0f + GROW : 0.5f);
                        fv.x = w3[0]; fv.y = w3[1]; fv.z = w3[2];
                    }
                }
            }
        } else {
            for (int b = 0; b < nb; b++) {
                float lo[3] = { boxes[b][0] - GROW, boxes[b][1] - GROW, boxes[b][2] - GROW };
                float hi[3] = { boxes[b][3] + GROW, boxes[b][4] + GROW, boxes[b][5] + GROW };
                for (int e = 0; e < 12; e++)
                    for (int p = 0; p < 2; p++) {
                        int c = EDGE[e][p];
                        FillVtx& fv = v[n++];
                        fv.color = COL;
                        fv.x = (c & 1) ? hi[0] : lo[0];
                        fv.y = (c & 2) ? hi[1] : lo[1];
                        fv.z = (c & 4) ? hi[2] : lo[2];
                    }
            }
        }

        if (n > 0) {
            g_renderer.StateSetTextureEnable(false);
            g_renderer.StateSetBlendEnable(false);
            g_renderer.StateSetFaceCull(false);
            g_renderer.StateSetDepthWrite(false);
            g_renderer.StateSetDepthBias(Renderer::OVERLAY_DEPTH_BIAS);
            g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
            g_renderer.MatrixPush();
            g_renderer.MatrixSetIdentity();
            g_renderer.MatrixTranslateV(&tr);
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_LINE_LIST, n, v, Renderer::VERTEX_TYPE_PC);
            g_renderer.MatrixPop();
            g_renderer.StateSetDepthBias(0);
            g_renderer.StateSetDepthWrite(true);
            g_renderer.StateSetFaceCull(true);
        }
    }

    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetTextureEnable(true);
}

bool gameProgressScreenUp() { return g_saveRequested || !g_worldBuilt; }

static bool        s_settling = false;
extern bool        g_worldSettling;
static float       s_settleT0 = 0.0f;
static float       s_settleRing[30];
static int         s_settleN = 0;
static const char* s_settleTitle = "";
#if MAX_LOCAL_PLAYERS > 1
extern int g_dimOf[];
#endif
bool gameSettling() { return s_settling; }
void gameSettleBegin(int to, int from) {
    s_settling = true; s_settleTitle = hopTitle(to, from); s_settleN = 0;
    s_settleT0 = nowSeconds();
}
static void gameSettleBegin(const char* title) {
    s_settling = g_worldSettling = true; s_settleTitle = title; s_settleN = 0;
    s_settleT0 = nowSeconds();
}
bool gameSettleOverlay(MenuState& s) {
    if (!s_settling) return false;
    const float now = nowSeconds();
    if (playerCrossing(g_level.players[0])) { s_settleT0 = now; s_settleN = 0; }
    const float t30ago = s_settleRing[s_settleN % 30];
    s_settleRing[s_settleN % 30] = now;
    s_settleN++;
    const bool calm = s_settleN > 30 && now - t30ago < 1.15f;
    if ((calm && now - s_settleT0 > 0.5f) || now - s_settleT0 > 8.0f) {
        s_settling = g_worldSettling = false;
        profLoadMark("settled");
    }

    g_renderer.Clear(Renderer::CLEAR_COLOUR | Renderer::CLEAR_DEPTH);
    drawGeneratingScreen(s, 100, "Generating spawn area", s_settleTitle);
    return true;
}

void gameRender(MenuState& s) {
    profBegin(PROF_XPRE);

    static bool s_iconShotDone = false;
    if (g_worldBuilt && g_saveRequested && !s_iconShotDone && !g_photoPending && g_dimHopTarget == DIM_NO_HOP) {
        s_iconShotDone = true;
        const char* iconDir = LevelStorage::getActiveDir();
        if (iconDir && iconDir[0] != '\0') {
            snprintf(g_photoIconPath, sizeof(g_photoIconPath), "%s/icon.png", iconDir);
            g_photoPending = true;
            g_photoIsIcon  = true;

        }
    }
    if (g_worldBuilt && g_saveRequested && !g_photoPending) {
        static int saveStage = 0;
        struct SaveArgs { World* w; long long seed; int gamemode; char dir[320]; char name[64]; bool commit; };
        static SaveArgs sArgs;
        static volatile bool g_saveThreadDone = false;
        extern volatile int g_powerSuspended;

#if defined(PLATFORM_PSP)
        extern int g_lowMemPsp;
        if (saveStage == 0 && g_lowMemPsp) saveStage = 1;
#endif
        if (saveStage == 0) { drawGeneratingScreen(s, 0, "Preparing Chunks...", saveTitle(), true); saveStage = 1; return; }
        if (saveStage == 1 && g_powerSuspended) { drawGeneratingScreen(s, 0, "Preparing Chunks...", saveTitle(), true); return; }
        if (saveStage == 1 && g_dimHopTarget == DIM_NO_HOP && netSaveWait()) { drawGeneratingScreen(s, 0, "Preparing Chunks...", saveTitle(), true); return; }
        if (saveStage == 1) {

            for (int me = g_level.currentPlayerIdx(), p = 0; (g_quitAfterSave || g_dimHopTarget != DIM_NO_HOP) && p < g_level.playerCount; p++) {
                g_level.setCurrentPlayer(p);
                closeGameScreens();
                g_level.setCurrentPlayer(me);
            }
            sArgs.w = &g_world;

            sArgs.commit = g_dimHopTarget == DIM_NO_HOP;
            const char* actDir = LevelStorage::getActiveDir();
            if (actDir && actDir[0] != '\0') {
                strncpy(sArgs.dir, actDir, sizeof(sArgs.dir) - 1);
                sArgs.dir[sizeof(sArgs.dir) - 1] = '\0';
                sArgs.seed = LevelStorage::getActiveSeed();
                sArgs.gamemode = LevelStorage::getActiveGameType();
                strncpy(sArgs.name, LevelStorage::getActiveName(), sizeof(sArgs.name) - 1);
                sArgs.name[sizeof(sArgs.name) - 1] = '\0';
            } else {
                bool sel = (s.worldSelected >= 0 && s.worldSelected < s.worlds.count);
                sArgs.seed = sel ? s.worlds.seeds[s.worldSelected] : 0;
                sArgs.gamemode = sel ? s.worlds.gameModes[s.worldSelected] : 1;
                char rel[320];
                snprintf(rel, sizeof(rel), "saves/%s", sel ? s.worlds.names[s.worldSelected] : "world");
                strncpy(sArgs.dir, savePath(rel), sizeof(sArgs.dir) - 1);
                sArgs.dir[sizeof(sArgs.dir) - 1] = '\0';
                strncpy(sArgs.name, sel ? s.worlds.displayNames[s.worldSelected] : "World", sizeof(sArgs.name) - 1);
                sArgs.name[sizeof(sArgs.name) - 1] = '\0';
            }
            g_terrainProgress = 0;
            g_saveThreadDone = false;
            int thid = sysThreadCreate("world_save", [](unsigned int, void* argp) -> int {
                SaveArgs* a = (SaveArgs*)argp;
                LevelStorage::save(a->w, a->dir, a->seed, a->gamemode, a->name, false, a->commit);
                g_saveThreadDone = true;

                sysThreadExitDelete();
                return 0;
            }, 0x22, 0x10000, 0);
            if (thid >= 0) sysThreadStart(thid, sizeof(SaveArgs), &sArgs);
            else { LevelStorage::save(sArgs.w, sArgs.dir, sArgs.seed, sArgs.gamemode, sArgs.name, false, sArgs.commit); g_saveThreadDone = true; }
            drawGeneratingScreen(s, 0, "Preparing Chunks...", saveTitle(), true);
            saveStage = 2;
            return;
        }

        drawGeneratingScreen(s, g_terrainProgress,
                             g_terrainProgress >= 100 ? "Finalizing..." : "Preparing Chunks...",
                             saveTitle(), true);
        if (g_saveThreadDone) {

            g_saveRequested = false; g_saveIsAuto = false; saveStage = 0;
            s_iconShotDone = false;

            if (sArgs.commit) {
                const char* slash = strrchr(sArgs.dir, '/');
                const char* base = slash ? slash + 1 : sArgs.dir;
                for (int i = 0; i < s.worlds.count; i++)
                    if (strcmp(s.worlds.names[i], base) == 0) { worldListCommit(&s.worlds, i); break; }
            }
#if defined(PLATFORM_GC)
            extern bool saveWasIncomplete();

            bool listed = true;
            if (sArgs.commit) { if (g_quitAfterSave) listed = cardFlush(); else cardFlushSoon(); }
            if (sArgs.commit && (saveWasIncomplete() || (!listed && gcCanSave()))) {
                g_quitAfterSave = false;
                hudChatMessage("Not everything could be saved. Is the Memory Card full, or was it taken out?");
            } else if (sArgs.commit && !gcCanSave())
                hudChatMessage(gcNoSaveWhy());
#elif defined(PLATFORM_PC)
            extern bool saveWasIncomplete();
            if (sArgs.commit && saveWasIncomplete()) {
                g_quitAfterSave = false;
                hudChatMessage("The world could not be saved. Is the storage full?");
            }
#endif
            g_terrainProgress = 0;
            extern MiningState g_mining;
            g_mining.active = false; g_mining.progress = 0.0f;

            if (g_quitAfterSave) {
                g_quitAfterSave = false;
                quitToMenuNoSave(s);
            }

            if (g_dimHopTarget != DIM_NO_HOP) dimensionHopTeardown();
        }
        return;
    }
    if (!g_worldBuilt) {
        if (g_genStage == GS_IDLE) { g_genStage = GS_SHOW; g_worldAllocFailed = false; }

        if (g_genStage == GS_SHOW) {

            drawGeneratingScreen(s, 0, "", g_dimHopEntry ? hopTitle() : "Initializing server");
            g_genStage = GS_TERRAIN;
            return;
        }
        if (g_genStage == GS_TERRAIN) {

            if (s.worldSelected >= 0 && s.worldSelected < s.worlds.count) {
                char pack[40];
                texturePackForWorld(s.worlds.names[s.worldSelected], pack, sizeof pack);
                texturePackApply(pack);
            }

            { extern float worldViewDistEffective(float); worldViewDistEffective(g_viewDist); }

            textureForgetFailures();

            if (!g_haveTerrain) {
                g_haveTerrain = loadTexVram(&g_terrain, "data/images/terrain.png", TEX_FMT_8888);
                if (g_haveTerrain) {
                    bool m1 = loadTexMip(&g_terrain, 0, "data/images/terrainMipMapLevel2.png");
                    bool m2 = loadTexMip(&g_terrain, 1, "data/images/terrainMipMapLevel3.png");
                    if (!m1 || !m2) textureGenMips(&g_terrain, 16);

                    textureBleedTransparent(&g_terrain, 16);
                }
            }
            if (!g_haveGuiBlocks)
                g_haveGuiBlocks = loadTexVram(&g_guiBlocks, "data/images/gui/gui_blocks.png", TEX_FMT_5551);
            if (!g_haveClouds)
                g_haveClouds = loadTex16(&g_clouds, "data/images/environment/clouds.png", TEX_FMT_5551);

            if (!g_haveSun)
                g_haveSun = loadTex(&g_sun, "data/images/environment/sun.png");
            if (!g_haveMoon)
                g_haveMoon = loadTex(&g_moon, "data/images/environment/moon_phases.png");

            if (!g_haveTunnel)
            {

                g_haveTunnel = textureLoad(assetPath("data/images/misc/tunnel.png"), &g_tunnel) ||
                               textureLoad("data/images/misc/tunnel.png", &g_tunnel);
                if (g_haveTunnel) { textureGenMips(&g_tunnel, 8); textureSwizzle(&g_tunnel); }
            }

            if (!g_haveRain)
                g_haveRain = loadTex16(&g_rainTex, "data/images/environment/rain.png", TEX_FMT_4444);
            if (!g_haveSnow)
                g_haveSnow = loadTex16(&g_snowTex, "data/images/environment/snow.png", TEX_FMT_4444);
            skyBuildStars();
            if (!g_haveParticles)
                g_haveParticles = loadTex(&g_particlesTex, "data/images/particles.png");
            if (!g_haveExplosion)
                g_haveExplosion = loadTex(&g_explosionTex, "data/images/misc/explosion.png");
            if (!g_haveXpOrb)
                g_haveXpOrb = loadTex(&g_xpOrbTex, "data/images/item/xporb.png");

            bool sel = (s.worldSelected >= 0 && s.worldSelected < s.worlds.count);
            long long seedVal = sel ? s.worlds.seeds[s.worldSelected] : 0;

            struct TerrainArgs { World* w; long long seed; int gamemode; int worldType; bool mapFeatures; bool bonusChest;
                                 char dir[320]; char name[64]; bool findSeed; WorldList* list; int index; };
            static TerrainArgs tArgs;
            tArgs.w = &g_world;
            tArgs.seed = seedVal;
            tArgs.gamemode = sel ? s.worlds.gameModes[s.worldSelected] : g_netClient ? netGameType() : 1;
            tArgs.worldType = sel ? s.worlds.worldTypes[s.worldSelected] : g_netClient ? netWorldType() : WORLD_TYPE_OLD;
            tArgs.mapFeatures = sel ? s.worlds.mapFeatures[s.worldSelected] != 0 : true;
            tArgs.bonusChest = sel && s.worlds.bonusChest[s.worldSelected] != 0;
            char rel[320];
            snprintf(rel, sizeof(rel), "saves/%s", sel ? s.worlds.names[s.worldSelected] : g_netClient ? ".guest" : "world");
            strncpy(tArgs.dir, savePath(rel), sizeof(tArgs.dir) - 1);
            tArgs.dir[sizeof(tArgs.dir) - 1] = '\0';
            strncpy(tArgs.name, sel ? s.worlds.displayNames[s.worldSelected] : "World", sizeof(tArgs.name) - 1);
            tArgs.name[sizeof(tArgs.name) - 1] = '\0';

            tArgs.findSeed = s.findSeedPending && sel && !g_dimHopEntry && !LevelStorage::hasSave(tArgs.dir);
            s.findSeedPending = false;
            tArgs.list = &s.worlds;
            tArgs.index = s.worldSelected;

            if (!g_dimHopEntry) dimensionApply(g_netClient ? netDimension() : DIM_OVERWORLD);
            LevelStorage::setActiveWorld(tArgs.dir, tArgs.seed, tArgs.gamemode, tArgs.name,
                                         tArgs.worldType, tArgs.mapFeatures, tArgs.bonusChest);

            s_optionsList = sel ? &s.worlds : 0;
            s_optionsIndex = sel ? s.worldSelected : -1;
            gameOptionsActivate(sel ? s.worlds.hostOptions[s.worldSelected] : g_netClient ? netOptions() : HOST_OPTIONS_DEFAULT,
                                sel ? s.worlds.gameRules[s.worldSelected] : g_netClient ? netRules() : GAME_RULES_DEFAULT,
                                sel ? persistGameOptions : 0);

            playerSpawnEnsure();
            g_loadedFromDisk = false;
            g_genPhase = 0;
            g_terrainProgress = 0;
            g_terrainThreadDone = false;
            profLoadMark(0);
            int thid = sysThreadCreate("terrain_gen", [](unsigned int args, void* argp) -> int {
                TerrainArgs* a = (TerrainArgs*)argp;
                if (g_netClient) {
                    if (!netLoad(a->w)) g_worldAllocFailed = true;
                    g_loadedFromDisk = true;
                } else if (g_dimHopEntry) {

                    if (!LevelStorage::loadDimension(a->w, a->dir)) g_worldAllocFailed = true;
                    else if (!g_dimHopRespawn && !g_dimHopExact) { dimensionSet(g_dimHopTo); portalForce(a->w, dimHopper()); }
                    g_loadedFromDisk = true;
                } else if (LevelStorage::hasSave(a->dir)) {
                    long long s2; int gt;

                    if (!LevelStorage::load(a->w, a->dir, &s2, &gt)) g_worldAllocFailed = true;
                    g_loadedFromDisk = true;
                } else {
                    if (a->findSeed) {
                        g_genPhase = 2;

                        a->seed = worldGenFindSeed([](int tries) { g_terrainProgress = tries % 100; });
                        worldListSetSeed(a->list, a->index, a->seed);
                        LevelStorage::setActiveWorld(a->dir, a->seed, a->gamemode, a->name,
                                                     a->worldType, a->mapFeatures, a->bonusChest);
                        g_terrainProgress = 0;
                        g_genPhase = 0;
                    }
                    if (!worldInitTerrain(a->w, a->seed, a->worldType)) {

                        g_worldAllocFailed = true;
                        g_terrainThreadDone = true;
                        sysThreadExitDelete();
                        return 0;
                    }

                    { int sx, sz, feetY; worldFindSpawn(a->w, &sx, &sz, &feetY);
                      g_level.player->setPos(sx + 0.5f, feetY + PLAYER_EYE, sz + 0.5f);
                      g_level.setSpawnPos(sx, feetY + 1, sz); }
                    g_genPhase = 1;
                    g_saveShowProgress = false;
                    LevelStorage::save(a->w, a->dir, a->seed, a->gamemode, a->name, true);
                    g_saveShowProgress = true;
                }
#if MAX_LOCAL_PLAYERS > 1
                if (dimAllUp() && !g_dimHopEntry && !g_netClient && !g_worldAllocFailed) {

                    g_dimOf[0] = g_dimension;
                    worldFree(a->w);
                    if (!LevelStorage::loadDimension(a->w, a->dir)) g_worldAllocFailed = true;
                    dimensionApply(g_dimOf[0]);
                }
#endif
                g_terrainThreadDone = true;

                sysThreadExitDelete();
                return 0;
            }, 0x22, 0x10000, 0);

            s_worldIsNew = !g_dimHopEntry && !g_netClient && !LevelStorage::hasSave(tArgs.dir);
            if (thid >= 0) {
                sysThreadStart(thid, sizeof(TerrainArgs), &tArgs);
                g_genStage = GS_TERRAIN_WAIT;
            } else {

                if (LevelStorage::hasSave(tArgs.dir)) {
                    long long s2; int gt;
                    if (!LevelStorage::load(&g_world, tArgs.dir, &s2, &gt)) g_worldAllocFailed = true;
                    g_loadedFromDisk = true;
                } else {
                    if (!worldInitTerrain(&g_world, seedVal, LevelStorage::getActiveWorldType()))
                        g_worldAllocFailed = true;

                    if (!g_worldAllocFailed) { int sx, sz, feetY; worldFindSpawn(&g_world, &sx, &sz, &feetY);
                      g_level.player->setPos(sx + 0.5f, feetY + PLAYER_EYE, sz + 0.5f);
                      g_level.setSpawnPos(sx, feetY + 1, sz); }
                    g_genPhase = 1;
                    g_saveShowProgress = false;
                    if (!g_worldAllocFailed) LevelStorage::save(&g_world, tArgs.dir, seedVal, tArgs.gamemode, tArgs.name, true);
                    g_saveShowProgress = true;
                }
                g_terrainThreadDone = true;
                g_genStage = GS_TERRAIN_WAIT;
            }
            drawGeneratingScreen(s, 0);
            return;
        }
        if (g_genStage == GS_TERRAIN_WAIT) {
#if defined(PLATFORM_3DS)
            {
                static bool s_read = false;
                if (!s_read) s_read = !texturePreloadDir("data/images/mob", 1) && !texturePreloadDir("data/images/armor", 1);
            }
#endif

            const char* status = !s_worldIsNew ? "Loading spawn area"
                               : g_genPhase == 2 ? "Finding Seed for the World Generator"
                               : (g_genPhase == 1 ? "Finalizing..." : "Generating spawn area");

            drawGeneratingScreen(s, g_genPhase == 2 ? g_terrainProgress : g_terrainProgress * 90 / 100, status,
                                 g_dimHopEntry ? hopTitle() : "Initializing server");
            if (g_terrainThreadDone && g_worldAllocFailed) {

                profLoadMark("FAILED: out of memory, back to the world list");
                g_worldAllocFailed = false;
                g_genStage = GS_IDLE;
                g_worldBuilt = false;
                s.screen = SCREEN_LCE;
                lceOpen(s, LCE_STARTGAME, false);
                return;
            }
            if (g_terrainThreadDone) {

                profLoadMark(g_loadedFromDisk ? "load from disk" : "generate + light + first save");
                nearPatchReserve();
                profLoadMark("near patch reserved");

                {
                    static bool s_mobFilesRead = false;
                    if (!s_mobFilesRead) {
                        s_mobFilesRead = true;
                        texturePreloadDir("data/images/mob");
                        texturePreloadDir("data/images/armor");
#if defined(PLATFORM_PS2)
                        texturePreloadDir("data/images/item");
                        texturePreloadDir("data/images/item/chest");
                        texturePreloadDir("data/images/mob/villager");
#endif
                        profLoadMark("mob textures read");
                    }
                }
                g_genStage = GS_MESHING;
            }
            return;
        }
        if (g_genStage == GS_MESHING) {

            const int total = g_world.slotN * g_world.slotN;
            int done = worldBuildMeshesStep(&g_world, MESH_CHUNKS_PER_FRAME);
            {

                static int s_lastQuarter = -1;
                const int q = done * 4 / total;
                if (done == 0 || q < s_lastQuarter) s_lastQuarter = -1;
                if (q != s_lastQuarter) {
                    s_lastQuarter = q;
                    char m[48]; snprintf(m, sizeof(m), "meshing %d/%d chunks", done, total);
                    profLoadMark(m);
                }
            }
            drawGeneratingScreen(s, 90 + (done * 10 / total), "Generating spawn area",
                                 g_dimHopEntry ? hopTitle() : "Initializing server");

            if (done >= total) {

                profLoadMark("meshing");
                worldGenWorkerStart(&g_world);
                g_worldBuilt = true; g_genStage = GS_IDLE;
                gameSettleBegin(g_dimHopEntry ? hopTitle() : "Initializing server");
                extern int g_autosaveTick; g_autosaveTick = 0;
                particlesReset();
#if defined(PLATFORM_GC)
                if (!g_dimHopEntry) hudChatMessage(gcNoSaveWhy());
#endif

                if (!g_level.hasStronghold) {
                    int sx, sz;
                    if (structuresStronghold(&sx, &sz)) {
                        g_level.xStronghold = sx;
                        g_level.zStronghold = sz;
                        g_level.hasStronghold = true;
                    }
                }

                if (g_dimHopEntry) {
                    dimensionHopArrive();
                    return;
                }
                if (g_dimSplit) dimensionLook(dimAtX((int)g_level.player->x));
                bool freshWorld = !(g_loadedFromDisk && LevelStorage::loadedValidPlayerPos());
                if (!freshWorld && LevelStorage::loadedMovedFromNether()) {

                    playerRespawnPlace();
                } else if (!freshWorld) {

                    playerSpawnAt(g_level.player->y);
                } else {

                    int sx, sz, feetY;
                    worldFindSpawn(&g_world, &sx, &sz, &feetY);

                    g_level.setSpawnPos(sx, feetY + 1, sz);
                    g_level.player->x = sx + 0.5f; g_level.player->z = sz + 0.5f;
                    playerSpawnAt(feetY + PLAYER_EYE);
                }

                {
                    const AABB& pb = g_level.player->bb;
                    bool known = g_level.hasChunksAt(Mth::floor(pb.x0), Mth::floor(pb.y0), Mth::floor(pb.z0),
                                                     Mth::floor(pb.x1), Mth::floor(pb.y1), Mth::floor(pb.z1));

                    if (freshWorld && known && !g_level.getCubes(g_level.player, pb).empty())
                        g_level.player->resetPos(true);
                }

                if (s_worldIsNew && LevelStorage::getActiveBonusChest())
                    generateBonusItemsNearSpawn(&g_level);

                int gamemode = (s.worldSelected >= 0 && s.worldSelected < s.worlds.count)
                             ? s.worlds.gameModes[s.worldSelected] : g_netClient ? netGameType() : 1;
                gameModeInit(gamemode);

                if (g_level.player && !g_netClient) {
                    Player::enableAllPlayerPrivileges(g_level.player->m_uiGamePrivileges, true);
                    g_level.player->setPlayerGamePrivilege(Player::ePlayerGamePrivilege_HOST, 1);
                }

                if (g_loadedFromDisk) LevelStorage::applyLoadedHotbar();

                if (!(g_loadedFromDisk && LevelStorage::loadedPlayerData()))
                    MapItem::giveNewPlayerMap(&g_level, g_level.player);

                if (tutorial::active() && !(g_loadedFromDisk && LevelStorage::loadedPlayerData())) {
                    LocalPlayer* p = g_level.player;
                    p->health = 12;
                    p->getFoodData()->setFoodLevel(12);
                    p->yRot = 81.59f;
                    ItemInstance steak(ITEM_BEEF_COOKED, 1, 0);
                    p->inventory->setItem(p->inventory->getLinkedSlot(0) + 10, &steak);
                }
                itemHandSnapEquip();
            }
            return;

        }
    }

    {
        extern bool g_endPoemOpen;
        if (g_endPoemOpen) return;
    }
    if ((g_craftOpen || g_furnaceOpen || LceContainerScreen::s_open || g_chestOpen) && !lceWorldBehindUp()) {

        if (g_worldBuilt && g_level.player)
            worldRebuildStep(&g_world, g_level.player->x, g_level.player->y,
                             g_level.player->z, g_viewDist);
        return;
    }

    { void playerLookLate(); playerLookLate(); }
    float a = g_timerAlpha;
    float ix = g_level.player->xo + (g_level.player->x - g_level.player->xo) * a;
    float iy = g_level.player->yo + (g_level.player->y - g_level.player->yo) * a;
    if (g_level.player->sneaking) iy -= 0.08f;
    float iz = g_level.player->zo + (g_level.player->z - g_level.player->zo) * a;
    float iyaw   = g_level.player->yRotO   + (g_level.player->yRot   - g_level.player->yRotO)   * a;
    float ipitch = g_level.player->xRotO + (g_level.player->xRot - g_level.player->xRotO) * a;

    {
        static float s_down = 0.0f;
        PLAYER_STATE(s_down)
        float tgt = g_level.player->isSleeping() ? 1.0f : 0.0f;
        if (!gameFrozen()) s_down += (tgt - s_down) * 0.15f;
        if (s_down > 0.002f)
            iy += (g_level.player->bedY + 1.0f - iy) * s_down;
        if (g_level.player->isSleeping()) {
            int sdir = worldData(&g_world, g_level.player->bedX,
                                 g_level.player->bedY, g_level.player->bedZ) & 3;
            iyaw = sdir * 90.0f - 180.0f;
            ipitch = 0.0f;
        }
    }

    if (g_photoPending && !g_photoIsIcon) {
        ix = g_photoX; iy = g_photoY; iz = g_photoZ;
        iyaw = g_photoYaw; ipitch = g_photoPitch;
    }

    float px0 = ix, py0 = iy, pz0 = iz;

    float bs = 0.0f, bc = 0.0f;

    float bobDx = 0.0f, bobDy = 0.0f, bobDz = 0.0f;
    if (g_viewBobbing && !skinNoViewBob()) {
        float wda = g_level.player->walkDist - g_level.player->walkDistO;
        float b = -(g_level.player->walkDistO + wda * a);
        float bobv  = g_level.player->oBob  + (g_level.player->bob  - g_level.player->oBob)  * a;
        float tiltv = g_level.player->oTilt + (g_level.player->tilt - g_level.player->oTilt) * a;
        const float PIF = 3.14159265f;
        bs = sinf(b * PIF) * bobv * 0.5f;
        bc = fabsf(cosf(b * PIF)) * bobv;

        float rgx = cosf(iyaw * DEG2RAD), rgz = sinf(iyaw * DEG2RAD);
        bobDx = -rgx * bs; bobDy = -bc; bobDz = -rgz * bs;
        ix -= rgx * bs; iz -= rgz * bs;
        iy -= bc;
        ipitch -= tiltv;

        if (ipitch >  89.0f) ipitch =  89.0f;
        if (ipitch < -89.0f) ipitch = -89.0f;
    }

    extern int g_thirdPerson;
    if (g_thirdPerson == 2 && !g_level.player->isSleeping() && !g_photoPending) {
        iyaw  += 180.0f;
        ipitch = -ipitch;
    }

    float cp = cosf(ipitch * DEG2RAD), sp = sinf(ipitch * DEG2RAD);
    float cy = cosf(iyaw * DEG2RAD),   sy = sinf(iyaw * DEG2RAD);
    float fx = -cp * sy, fy = sp, fz = cp * cy;
    float rx = cy,       rz = sy;
    float ux = fy * rz,  uy = fz * rx - fx * rz, uz = -fy * rx;

    bool thirdNow = g_thirdPerson && !g_level.player->isSleeping() && !g_photoPending;
    float camBack = 0.0f;
    if (thirdNow) {
        float best = 4.0f;
        for (int i = 0; i < 8; i++) {
            float xo = (float)((i & 1) * 2 - 1) * 0.1f;
            float yo = (float)(((i >> 1) & 1) * 2 - 1) * 0.1f;
            float zo = (float)(((i >> 2) & 1) * 2 - 1) * 0.1f;
            BlockHit ch = worldPick(&g_world, ix + xo, iy + yo, iz + zo, iyaw + 180.0f, -ipitch, 4.0f);
            if (ch.hit) {
                float hx = ch.x + ch.clickX - (ix + xo);
                float hy = ch.y + ch.clickY - (iy + yo);
                float hz = ch.z + ch.clickZ - (iz + zo);

                float dist = sqrtf(hx * hx + hy * hy + hz * hz) - 0.25f;
                if (dist < 0.0f) dist = 0.0f;
                if (dist < best) best = dist;
            }
        }
        camBack = best;
    }
    float nearOx = ix - fx * camBack, nearOy = iy - fy * camBack, nearOz = iz - fz * camBack;

    float dpCamX = 0.0f, dpCamY = 0.0f, dpCamZ = 0.0f;
    if (thirdNow) {
        const float baseCamX = nearOx, baseCamY = nearOy, baseCamZ = nearOz;

        const float CLEAR = 0.22f;
        for (int iter = 0; iter < 3; iter++) {
            bool moved = false;
            int cbx = (int)floorf(nearOx), cby = (int)floorf(nearOy), cbz = (int)floorf(nearOz);
            for (int ddx = -1; ddx <= 1; ddx++)
            for (int ddy = -1; ddy <= 1; ddy++)
            for (int ddz = -1; ddz <= 1; ddz++) {
                int bxx = cbx + ddx, byy = cby + ddy, bzz = cbz + ddz;
                unsigned char bid = worldBlock(&g_world, bxx, byy, bzz);
                if (!isSolidPhys(bid)) continue;

                float bx[TILE_MAX_BOXES][6];
                int nb = tileShapeBoxes(&g_world, bxx, byy, bzz, bid,
                                        worldData(&g_world, bxx, byy, bzz), bx);
                for (int b = 0; b < nb; b++) {
                    const float x0 = bx[b][0], y0 = bx[b][1], z0 = bx[b][2];
                    const float x1 = bx[b][3], y1 = bx[b][4], z1 = bx[b][5];

                    float cx = nearOx < x0 ? x0 : (nearOx > x1 ? x1 : nearOx);
                    float cy = nearOy < y0 ? y0 : (nearOy > y1 ? y1 : nearOy);
                    float cz = nearOz < z0 ? z0 : (nearOz > z1 ? z1 : nearOz);
                    float vx = nearOx - cx, vy = nearOy - cy, vz = nearOz - cz;
                    float d2 = vx * vx + vy * vy + vz * vz;
                    if (d2 >= CLEAR * CLEAR) continue;
                    if (d2 > 1e-8f) {
                        float d = sqrtf(d2), push = (CLEAR - d) / d;
                        nearOx += vx * push; nearOy += vy * push; nearOz += vz * push;
                    } else {
                        float ex0 = nearOx - x0, ex1 = x1 - nearOx;
                        float ey0 = nearOy - y0, ey1 = y1 - nearOy;
                        float ez0 = nearOz - z0, ez1 = z1 - nearOz;
                        float mx = ex0 < ex1 ? -(ex0 + CLEAR) : (ex1 + CLEAR);
                        float my = ey0 < ey1 ? -(ey0 + CLEAR) : (ey1 + CLEAR);
                        float mz = ez0 < ez1 ? -(ez0 + CLEAR) : (ez1 + CLEAR);
                        if (fabsf(mx) <= fabsf(my) && fabsf(mx) <= fabsf(mz)) nearOx += mx;
                        else if (fabsf(my) <= fabsf(mz)) nearOy += my;
                        else nearOz += mz;
                    }
                    moved = true;
                }
            }
            if (!moved) break;
        }
        dpCamX = nearOx - baseCamX; dpCamY = nearOy - baseCamY; dpCamZ = nearOz - baseCamZ;
    }

    float camEyeX = nearOx, camEyeY = nearOy, camEyeZ = nearOz;
    int   camBx = Mth::floor(camEyeX), camBy = Mth::floor(camEyeY), camBz = Mth::floor(camEyeZ);
    unsigned char eyeBlk = worldBlock(&g_world, camBx, camBy, camBz);

    if (isWaterId(eyeBlk) || isLavaId(eyeBlk)) {
        float hh = liquidTileHeight(worldData(&g_world, camBx, camBy, camBz)) - 1.0f / 9.0f;
        if (camEyeY >= (float)(camBy + 1) - hh)
            eyeBlk = worldBlock(&g_world, camBx, camBy + 1, camBz);
    }

    float fov = g_fovOverride > 0 ? g_fovOverride : 70.0f;
    {
        LocalPlayer* p = g_level.player;
        fov *= p->fovModO + (p->fovMod - p->fovModO) * a;
        if (p->health <= 0) {
            float duration = p->deathTime + a;
            fov /= (1.0f - 500.0f / (duration + 500.0f)) * 2.0f + 1.0f;
        }
    }
    if (isWaterId(eyeBlk)) fov = fov * 60.0f / 70.0f;
    if (g_renderer.ViewAspect() > 2.5f) fov *= 0.7f;
    g_worldFov = fov;

    s_eyeBlk = eyeBlk;

    profBegin(PROF_XNEARP);
    const bool nearPatchOk = nearPatchUpdate(&g_world,
                                             nearOx - bobDx, nearOy - bobDy, nearOz - bobDz, fov);
    profEnd(PROF_XNEARP);

    const float TH = 1.3f, TV = 0.75f;
    float nearSolid = 2.0f;

    if (!nearPatchOk) {
        for (float gridY = -1.0f; gridY <= 1.01f; gridY += 0.5f) {
            for (float gridX = -1.0f; gridX <= 1.01f; gridX += 0.5f) {
                float sxx = gridX * TH, syy = gridY * TV;
                float dx = fx + rx * sxx + ux * syy, dy = fy + uy * syy, dz = fz + rz * sxx + uz * syy;
                float len = sqrtf(dx * dx + dy * dy + dz * dz);
                dx /= len; dy /= len; dz /= len;

                for (float t = 0.1f; t <= 0.65f && t < nearSolid; t += 0.05f) {
                    if (nearBlocksView(worldBlock(&g_world, (int)floorf(nearOx + dx * t),
                                                            (int)floorf(nearOy + dy * t),
                                                            (int)floorf(nearOz + dz * t)))) {
                        nearSolid = t;
                        break;
                    }
                }
            }
        }
    }

    float targetNearZ = nearSolid * 0.4f;
    if (targetNearZ > 0.25f) targetNearZ = 0.25f;

    const float NEARZ_FLOOR_FOV70 = 0.14f;
    const float TAN35 = 0.70021f;
    float nearFloor = NEARZ_FLOOR_FOV70 * TAN35 / tanf(fov * 0.5f * 3.14159265f / 180.0f);
    if (targetNearZ < nearFloor) targetNearZ = nearFloor;

    if (nearPatchOk) targetNearZ = NEAR_PATCH_Z;

    static float s_targetNearZ = 0.25f;
    PLAYER_STATE(s_targetNearZ)

    if (fabsf(targetNearZ - s_targetNearZ) > 0.025f ||
        targetNearZ == nearFloor || targetNearZ == 0.25f || nearPatchOk) {
        s_targetNearZ = targetNearZ;
    }

    static float s_nearZ = 0.25f;
    PLAYER_STATE(s_nearZ)
    if (gameFrozen()) {

    } else if (s_targetNearZ < s_nearZ) {
        s_nearZ = s_targetNearZ;
    } else {
        s_nearZ += (s_targetNearZ - s_nearZ) * 0.05f;
    }
    float NEAR_Z = s_nearZ;

    g_nearZPlane = NEAR_Z;

    g_renderer.SetupPerspective(fov, NEAR_Z, g_viewDist * 2.0f);

    float roll = 0.0f;

    if (g_level.player->hurtTime > 0 && g_level.player->hurtDuration > 0) {
        float f = (g_level.player->hurtTime - a) / (float)g_level.player->hurtDuration;
        if (f > 0.0f) {
            f = sinf(f * f * f * f * 3.14159265f);
            roll -= f * 14.0f * cosf(g_level.player->hurtDir * DEG2RAD);
        }
    }

    float icp = cosf(ipitch * DEG2RAD), isp = sinf(ipitch * DEG2RAD);
    float icy = cosf(iyaw * DEG2RAD),   isy = sinf(iyaw * DEG2RAD);
    float ifx = -icp * isy, ify = isp, ifz = icp * icy;

    float ex = ix - ifx * camBack + dpCamX, ey = iy - ify * camBack + dpCamY, ez = iz - ifz * camBack + dpCamZ;
    float ctrX = ix + ifx, ctrY = iy + ify, ctrZ = iz + ifz;
    g_camX = ex; g_camY = ey; g_camZ = ez;

    extern float g_relBaseX, g_relBaseY, g_relBaseZ;
    g_relBaseX = floorf(ix); g_relBaseY = floorf(iy); g_relBaseZ = floorf(iz);

    portalWarpSetup(a);
    loadWorldView(ex, ey, ez, ctrX, ctrY, ctrZ, roll, 0.0f, 0.0f, 0.0f);

    worldSetFrustumCamera(ex, ey, ez, ifx, ify, ifz, iyaw, fov,
                          g_renderer.ViewAspect(), NEAR_Z, g_viewDist);

    if (g_cloudMode && dimIsNatural()) {
        g_renderer.MatrixMode(Renderer::MATRIX_MODE_PROJECTION);
        g_renderer.MatrixSetIdentity();
        g_renderer.MatrixPerspective(fov, g_renderer.ViewAspect(), NEAR_Z, CLOUD_FAR);
        g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    }

    g_camYawNow = iyaw; g_camPitchNow = ipitch;
    { ProfScope p(PROF_XDAYCOL); updateDayColors(a); }
    profEnd(PROF_XPRE);

    profBegin(PROF_SKY);
    {

        g_renderer.MatrixMode(Renderer::MATRIX_MODE_PROJECTION);
        g_renderer.MatrixPush();
        g_renderer.MatrixSetIdentity();
        g_renderer.MatrixPerspective(fov, g_renderer.ViewAspect(), 0.15f, 400.0f);
        g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
        g_renderer.MatrixSetIdentity();
        g_renderer.StateSetFogEnable(true);

        g_renderer.StateSetFog(0.0f, SKY_FOG_FAR, g_skyColorNow);

        float mN, mF; unsigned int mC;
        const bool eyeSubmerged = liquidEyeFog((int)floorf(px0), (int)floorf(py0),
                                               (int)floorf(pz0), &mN, &mF, &mC);
        skyBackdrop(eyeSubmerged ? mC : g_skyColorNow);

        if (dimIsEnd()) renderEndSky(px0, py0, pz0);
        if (dimIsNatural()) {
        if (!eyeSubmerged) renderSky(px0, py0, pz0);

        renderSunOrMoon(a, true,  px0, py0, pz0);
        renderSunOrMoon(a, false, px0, py0, pz0);
        renderStars(a, px0, py0, pz0);

        if (!eyeSubmerged) renderSkyVoid(px0, g_camY, pz0);
        }
        g_renderer.MatrixMode(Renderer::MATRIX_MODE_PROJECTION);
        g_renderer.MatrixPop();

        g_renderer.StateSetDepthTestEnable(true);

        g_renderer.StateSetDepthWrite(true);
    }
    profEnd(PROF_SKY);

    loadWorldView(ex, ey, ez, ctrX, ctrY, ctrZ, roll, g_relBaseX, g_relBaseY, g_relBaseZ);

    if (g_animateTextures)
        { ProfScope p(PROF_XANIM); animateWaterTexture(); }

    if (g_haveTerrain) {

        if (g_noMipmap) textureBindNoMip(&g_terrain);
        else            textureBind(&g_terrain);
    }
    else g_renderer.StateSetTextureEnable(false);

    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 25, 0xff);

    g_renderer.StateSetBlendEnable(false);

    extern float worldViewDistEffective(float slider);
    const float vdEff = worldViewDistEffective(g_viewDist);

    g_renderer.StateSetFogEnable(true);

    extern float g_fogCullDist;
    g_fogCullDist = 0.0f;

    #define SET_WORLD_FOG(n, f, c) do { \
        s_worldFogNear = (n); s_worldFogFar = (f); s_worldFogColor = (c); \
        g_clearColorNow = s_worldFogColor; \
        g_renderer.StateSetFog(s_worldFogNear, s_worldFogFar, s_worldFogColor); \
    } while (0)
    float lqNear, lqFar; unsigned int lqCol;
    if (liquidEyeFog((int)floorf(ix), (int)floorf(iy), (int)floorf(iz), &lqNear, &lqFar, &lqCol)) {

        SET_WORLD_FOG(lqNear, lqFar, lqCol);

        g_fogCullDist = lqFar + 24.0f;
    }
    else {

        float fogDist = vdEff;

        const float fa = g_fogAmount;
        const float NO_FOG = 4096.0f;
        if (!dimIsNatural() && fa < 0.0f) SET_WORLD_FOG(NO_FOG, NO_FOG * 2, g_skyColorNow);
        else if (!dimIsNatural()) {
            const float fogEnd = (vdEff < 192.0f ? vdEff : 192.0f) * (1.0f - 0.5f * fa);
            SET_WORLD_FOG(vdEff * (0.6f - 0.55f * fa), fogEnd, g_skyColorNow);
            if (fogEnd < vdEff) g_fogCullDist = fogEnd + 24.0f;
        } else {

        if (activeLevelSource().hasBedrockFog() && !g_level.player->inventory->isCreative()) {
            int sky = lightSkyGet(&g_world, (int)floorf(ix), (int)floorf(iy), (int)floorf(iz));
            float yy = (float)sky / 16.0f + (iy + 4.0f) / 32.0f;
            if (yy < 1.0f) {
                if (yy < 0.0f) yy = 0.0f;
                float d = 100.0f * yy * yy;
                if (d < 5.0f) d = 5.0f;
                if (fogDist > d) fogDist = d;
            }
        }

        if (fa < 0.0f && fogDist >= vdEff) SET_WORLD_FOG(NO_FOG, NO_FOG * 2, g_skyColorNow);
        else SET_WORLD_FOG(fogDist * (0.9f - 0.2f * (fa < 0.0f ? 0.0f : fa)), fogDist, g_skyColorNow);

        if (fogDist < vdEff) g_fogCullDist = fogDist + 24.0f;
        }
    }

    extern bool g_eyeInLava;
    g_eyeInLava = isLavaId(eyeBlk);

    g_renderer.StateSetFrontFaceCCW(true);
    profBegin(PROF_WORLD);
    worldDraw(&g_world, px0, py0, pz0, vdEff, g_haveTerrain ? &g_terrain : 0);
    profEnd(PROF_WORLD);

    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    profBegin(PROF_ENTITY);
    profBegin(PROF_XEMOB);
    EntityRenderDispatcher::getInstance()->renderAll(&g_level, a);
    profEnd(PROF_XEMOB);
    profBegin(PROF_XETILE);
    renderAllTileEntities(&g_level, a);
    profEnd(PROF_XETILE);
    profBegin(PROF_XEBODY);

    renderMiningCrack(px0, py0, pz0);

    extern int g_thirdPerson;

    if ((g_photoPending && !g_photoIsIcon) ||
        (g_thirdPerson && !g_photoPending && !(g_level.player && g_level.player->isSleeping())))
        playerModelRender(a);
    for (int me = g_level.currentPlayerIdx(), p = 0; p < g_level.playerCount; p++) {
        LocalPlayer* o = g_level.players[p];
        const AABB& b = o->bb;
        if (p == me || !boxInFrustum(b.x0 - 1, b.y0 - 1, b.z0 - 1, b.x1 + 1, b.y1 + 1, b.z1 + 1) ||
            !o->shouldRender(px0, py0, pz0)) continue;
        g_level.setCurrentPlayer(p);
        playerModelRender(a);
        g_level.setCurrentPlayer(me);
#if MAX_LOCAL_PLAYERS > 1
        const char* playerShownName(int slot);
        if (!g_photoPending && !o->hasInvisiblePrivilege() && !o->invisible) playerNameTagRender(o, playerShownName(p), g_netHost && p ? netBodyOf(o) : p, a);
#endif
    }
    for (int i = 0; i < NET_BODIES; i++) if (LocalPlayer* o = netBody(i)) {
        LocalPlayer* mine = g_level.player;
        if (boxInFrustum(o->bb.x0 - 1, o->bb.y0 - 1, o->bb.z0 - 1, o->bb.x1 + 1, o->bb.y1 + 1, o->bb.z1 + 1)) {
            g_level.player = o;
            g_netBodyDrawn = i + 1;
            playerModelRender(a);
            g_netBodyDrawn = 0;
            g_level.player = mine;
            if (!g_photoPending) playerNameTagRender(o, netBodyName(i), i, a);
        }
    }
    profEnd(PROF_XEBODY);

    g_renderer.ListSync();
    g_renderer.DebugCheckState(Renderer::PHASE_ENTITY);
    profEnd(PROF_ENTITY);

    if (g_haveTerrain) { if (g_noMipmap) textureBindNoMip(&g_terrain); else textureBind(&g_terrain); }
    g_renderer.StateSetDepthWrite(false);

    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);

    g_renderer.StateSetFaceCull(false);

    profBegin(PROF_WATER);
    worldDrawWater(&g_world, px0, py0, pz0, g_viewDist);
    profEnd(PROF_WATER);
    g_renderer.StateSetFaceCull(true);

    if (g_worldBuilt && g_cloudMode && dimIsNatural()) {
        loadWorldView(ex, ey, ez, ctrX, ctrY, ctrZ, roll, 0.0f, 0.0f, 0.0f);
        { ProfScope p(PROF_XCLOUD); renderCloudPass(a, px0, py0, pz0); }
        loadWorldView(ex, ey, ez, ctrX, ctrY, ctrZ, roll, g_relBaseX, g_relBaseY, g_relBaseZ);
    }
    g_renderer.StateSetDepthWrite(false);

    profBegin(PROF_PART);
    if (g_haveParticles)
        particlesRender(&g_world, iyaw, ipitch, a,
                        g_haveTerrain ? &g_terrain : 0, &g_particlesTex,
                        g_haveGuiBlocks ? &g_guiBlocks : 0,
                        g_haveExplosion ? &g_explosionTex : 0);
    profEnd(PROF_PART);

    profBegin(PROF_RAIN);
    if (g_worldBuilt)
        renderSnowAndRain(a, px0, py0, pz0, g_haveRain ? &g_rainTex : 0, g_haveSnow ? &g_snowTex : 0);
    profEnd(PROF_RAIN);

    g_renderer.StateSetDepthWrite(true);

    profBegin(PROF_XOUTLINE);
    renderSelectionOutline(px0, py0, pz0);
    profEnd(PROF_XOUTLINE);

    loadWorldView(ex, ey, ez, ctrX, ctrY, ctrZ, roll, 0.0f, 0.0f, 0.0f);

    extern int g_thirdPerson;

    if (!g_thirdPerson && g_level.player && g_level.player->health > 0 &&
        !g_level.player->isSleeping() && !g_photoPending && !g_hideGui && g_displayHand) {
        profBegin(PROF_XHAND);
        itemHandDraw(a, bs, bc);
        profEnd(PROF_XHAND);
    }

    profBegin(PROF_XFIRE);
    if (g_worldBuilt) fireScreenEffect();

    profBegin(PROF_HUD);

    g_renderer.ListSync();
    g_renderer.DebugCheckState(Renderer::PHASE_2D);

    g_renderer.SetupOrtho2D();
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);

    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);
    g_renderer.StateSetFogEnable(false);
    g_renderer.StateSetDepthTestEnable(false);

    g_renderer.StateSetFrontFaceCCW(false);
    g_renderer.StateSetScissor(0, 0, 480, 272);

    if (g_worldBuilt) drawInWallOverlay(camEyeX, camEyeY, camEyeZ);

    if (g_worldBuilt && g_level.player && g_level.player->isSleeping())
        inBedRenderFade(s);

    if (g_worldBuilt && !g_photoPending && !g_hideGui) {
        drawPumpkinOverlay();
        drawPortalOverlay(a);
        profEnd(PROF_XFIRE);
        profBegin(PROF_XHOTBAR);
        hotbarDraw(s);
        profEnd(PROF_XHOTBAR);
    }
}
