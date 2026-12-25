
#include "render/render_manager.h"
#include "client/renderer/entity/ender_crystal_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/boss/ender_crystal.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "platform/dcache.h"
#include "util/mth.h"
#include <math.h>

extern World g_world;

void gumRotateAxis(float deg, float ax, float ay, float az) {
    const float len = sqrtf(ax * ax + ay * ay + az * az);
    if (len < 1e-6f || deg == 0) return;
    ax /= len; ay /= len; az /= len;
    const float r = deg * 3.14159265f / 180.0f, c = cosf(r), s = sinf(r), t = 1 - c;
    RenderMatrix m;
    m.m[0] = t * ax * ax + c;      m.m[1] = t * ax * ay + s * az; m.m[2] = t * ax * az - s * ay; m.m[3] = 0;
    m.m[4] = t * ax * ay - s * az; m.m[5] = t * ay * ay + c;      m.m[6] = t * ay * az + s * ax; m.m[7] = 0;
    m.m[8] = t * ax * az + s * ay; m.m[9] = t * ay * az - s * ax; m.m[10] = t * az * az + c;      m.m[11] = 0;
    m.m[12] = 0; m.m[13] = 0; m.m[14] = 0; m.m[15] = 1;
    g_renderer.MatrixMult(m.m);
}

static MobVertex s_glass[36], s_cube[36], s_base[36];
static bool s_built = false;
static Texture s_tex;
static int s_texState = 0;

void enderCrystalRendererFree() { textureFree(&s_tex); s_texState = 0; }

static void build() {
    if (s_built) return;
    mobBuildBox(s_glass, -4, -4, -4, 4, 4, 4, 0, 0, 8, 8, 8, false, 0, 64, 32);
    mobBuildBox(s_cube, -4, -4, -4, 4, 4, 4, 32, 0, 8, 8, 8, false, 0, 64, 32);
    mobBuildBox(s_base, -6, 0, -6, 6, 4, 6, 0, 16, 12, 4, 12, false, 0, 64, 32);
    dcacheFlush(s_glass, sizeof(s_glass));
    dcacheFlush(s_cube, sizeof(s_cube));
    dcacheFlush(s_base, sizeof(s_base));
    s_built = true;
}

static void drawPart(const MobVertex* box, unsigned int col) {
    g_renderer.MatrixPush();
    RenderVec3 sc = { 1 / 16.0f, 1 / 16.0f, 1 / 16.0f };
    g_renderer.MatrixScaleV(&sc);
    mobDrawPartLit(box, col);
    g_renderer.MatrixPop();
}

void EnderCrystalRenderer::render(Entity* e, float x, float y, float z, float, float a) {
    if (s_texState == 0)
        s_texState = textureLoad16("data/images/mob/enderdragon/crystal.png", &s_tex, TEX_FMT_8888) ? 1 : -1;
    if (s_texState < 0) return;
    build();
    EnderCrystal* crystal = (EnderCrystal*)e;
    const unsigned int col = lightColorAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z));

    const float tt = crystal->time + a;
    float hh = sinf(tt * 0.2f) / 2 + 0.5f;
    hh = hh * hh + hh;
    const float r = tt * 3, bob = hh * 0.2f;

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    textureBind(&s_tex);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);

    RenderVec3 s2 = { 2, 2, 2 };
    g_renderer.MatrixScaleV(&s2);
    RenderVec3 down = { 0, -0.5f, 0 };
    g_renderer.MatrixTranslateV(&down);
    drawPart(s_base, col);
    g_renderer.MatrixRotateY(r * 3.14159265f / 180.0f);
    RenderVec3 up = { 0, 0.8f + bob, 0 };
    g_renderer.MatrixTranslateV(&up);
    gumRotateAxis(60, 0.7071f, 0, 0.7071f);
    drawPart(s_glass, col);
    const float ss = 14 / 16.0f;
    RenderVec3 sss = { ss, ss, ss };
    g_renderer.MatrixScaleV(&sss);
    gumRotateAxis(60, 0.7071f, 0, 0.7071f);
    g_renderer.MatrixRotateY(r * 3.14159265f / 180.0f);
    drawPart(s_glass, col);
    g_renderer.MatrixScaleV(&sss);
    gumRotateAxis(60, 0.7071f, 0, 0.7071f);
    g_renderer.MatrixRotateY(r * 3.14159265f / 180.0f);
    drawPart(s_cube, col);

    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}
