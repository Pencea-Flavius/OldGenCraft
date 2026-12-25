
#include "render/render_manager.h"
#include "client/renderer/entity/boat_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/boat.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "platform/path.h"
#include "platform/dcache.h"
#include "util/mth.h"
#include <cmath>

extern World g_world;

static Texture s_tex;
static bool s_have = false, s_tried = false;

static const float DEG2RAD = 3.14159265f / 180.0f;
static const float PIF = 3.14159265f;

#define BOAT_PARTS 5
static MobVertex s_part[BOAT_PARTS][36];
static bool s_built = false;

struct PartDef { float px, py, pz; float xRot, yRot; };
static PartDef s_def[BOAT_PARTS];

static void buildModel() {
    if (s_built) return;
    const float w = 24, d = 6, h = 20, yOff = 4;

    mobBuildBox(s_part[0], -w / 2, -h / 2 + 2, -3, w / 2, h / 2 - 2, 1, 0, 8, 24, 16, 4, false, 0.0f);
    s_def[0] = { 0, 0 + yOff, 0, PIF / 2, 0 };

    for (int i = 1; i <= 4; i++)
        mobBuildBox(s_part[i], -w / 2 + 2, -d - 1, -1, w / 2 - 2, -1, 1, 0, 0, 20, 6, 2, false, 0.0f);
    s_def[1] = { -w / 2 + 1, 0 + yOff, 0,          0, PIF / 2 * 3 };
    s_def[2] = { +w / 2 - 1, 0 + yOff, 0,          0, PIF / 2 * 1 };
    s_def[3] = { 0,          0 + yOff, -h / 2 + 1, 0, PIF / 2 * 2 };
    s_def[4] = { 0,          0 + yOff, +h / 2 - 1, 0, 0 };
    dcacheFlush(s_part, sizeof(s_part));
    s_built = true;
}

void BoatRenderer::render(Entity* entity, float x, float y, float z, float rot, float a) {
    Boat* boat = (Boat*)entity;
    if (!s_tried) {
        s_have = textureLoad16(assetPath("data/images/item/boat.png"), &s_tex, TEX_FMT_5551)
              || textureLoad16("data/images/item/boat.png", &s_tex, TEX_FMT_5551);
        s_tried = true;
    }
    buildModel();

    unsigned int col = lightColorAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z));

    if (s_have) textureBindNoMip(&s_tex);
    else        g_renderer.StateSetTextureEnable(false);

    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetColour(col);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    g_renderer.MatrixRotateY((180.0f - rot) * DEG2RAD);

    float hurt = (float)boat->hurtTime - a;
    float dmg = (float)boat->damage - a;
    if (dmg < 0) dmg = 0;
    if (hurt > 0)
        g_renderer.MatrixRotateX(sinf(hurt) * hurt * dmg / 10 * (float)boat->hurtDir * DEG2RAD);

    RenderVec3 flip = { -1.0f / 16.0f, -1.0f / 16.0f, 1.0f / 16.0f };
    g_renderer.MatrixScaleV(&flip);

    for (int i = 0; i < BOAT_PARTS; i++) {
        g_renderer.MatrixPush();
        RenderVec3 p = { s_def[i].px, s_def[i].py, s_def[i].pz };
        g_renderer.MatrixTranslateV(&p);
        if (s_def[i].yRot != 0.0f) g_renderer.MatrixRotateY(s_def[i].yRot);
        if (s_def[i].xRot != 0.0f) g_renderer.MatrixRotateX(s_def[i].xRot);

        mobDrawPartLit(s_part[i], col);
        g_renderer.MatrixPop();
    }

    g_renderer.MatrixPop();
    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    if (!s_have) g_renderer.StateSetTextureEnable(true);
}
