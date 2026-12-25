
#include "render/render_manager.h"
#include "client/renderer/entity/cow_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/mob.h"
#include "gpu/texture.h"
#include "client/renderer/item_model.h"
#include "world/level/chunk/chunk.h"
#include <math.h>

static const float DEG2RAD = 3.14159265f / 180.0f;

enum { P_HEAD, P_HORN0, P_HORN1, P_BODY, P_UDDER, P_LEG0, P_LEG1, P_LEG2, P_LEG3, P_COUNT };
static MobPart parts[P_COUNT];
static bool    g_built = false;

static void build() {
    if (g_built) return;

    mobBuildBox(parts[P_HEAD].base, -4,-4,-6, 4,4,0, 0,0, 8,8,6, false, 0);
    parts[P_HEAD].px = 0; parts[P_HEAD].py = 4; parts[P_HEAD].pz = -8;

    mobBuildBox(parts[P_HORN0].base, -5,-5,-4, -4,-2,-3, 22,0, 1,3,1, false, 0);
    parts[P_HORN0].px = 0; parts[P_HORN0].py = 4; parts[P_HORN0].pz = -8;
    mobBuildBox(parts[P_HORN1].base,  4,-5,-4,  5,-2,-3, 22,0, 1,3,1, false, 0);
    parts[P_HORN1].px = 0; parts[P_HORN1].py = 4; parts[P_HORN1].pz = -8;
    parts[P_HEAD].head = parts[P_HORN0].head = parts[P_HORN1].head = true;

    mobBuildBox(parts[P_BODY].base, -6,-10,-7, 6,8,3, 18,4, 12,18,10, false, 0);
    parts[P_BODY].px = 0; parts[P_BODY].py = 5; parts[P_BODY].pz = 2;

    mobBuildBox(parts[P_UDDER].base, -2,2,-8, 2,8,-7, 52,0, 4,6,1, false, 0);
    parts[P_UDDER].px = 0; parts[P_UDDER].py = 5; parts[P_UDDER].pz = 2;

    const float lp[4][3] = { {-4,12,7}, {4,12,7}, {-4,12,-6}, {4,12,-6} };
    for (int i = 0; i < 4; i++) {
        mobBuildBox(parts[P_LEG0+i].base, -2,0,-2, 2,12,2, 0,16, 4,12,4, false, 0);
        parts[P_LEG0+i].px = lp[i][0]; parts[P_LEG0+i].py = lp[i][1]; parts[P_LEG0+i].pz = lp[i][2];
    }

    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

static void renderMushroomTile(unsigned int light) {
    extern Texture g_terrain;
    extern bool    g_haveTerrain;
    if (!g_haveTerrain) return;
    int col, row; unsigned int tint;
    tileForBlock(BLOCK_MUSHROOM_RED, 0, 0, &col, &row, &tint);
    const float HT = TILE_UV / 32.0f;
    const float u0 = col * TILE_UV + HT, v0 = row * TILE_UV + HT;
    const float u1 = (col + 1) * TILE_UV - HT, v1 = (row + 1) * TILE_UV - HT;
    const float width = 0.45f, x0 = -width, x1 = width, z0 = -width, z1 = width;
    const float yb = -0.5f, yt = 0.5f;
    const unsigned int c = mulColor(light, tint);
    const float Q[4][4][5] = {
        { {x0, yt, z0, u0, v0}, {x0, yb, z0, u0, v1}, {x1, yb, z1, u1, v1}, {x1, yt, z1, u1, v0} },
        { {x1, yt, z1, u0, v0}, {x1, yb, z1, u0, v1}, {x0, yb, z0, u1, v1}, {x0, yt, z0, u1, v0} },
        { {x0, yt, z1, u0, v0}, {x0, yb, z1, u0, v1}, {x1, yb, z0, u1, v1}, {x1, yt, z0, u1, v0} },
        { {x1, yt, z0, u0, v0}, {x1, yb, z0, u0, v1}, {x0, yb, z1, u1, v1}, {x0, yt, z1, u1, v0} },
    };
    static const int tri[6] = { 0, 1, 2, 2, 3, 0 };
    ChunkVertex v[24];
    for (int q = 0; q < 4; q++)
        for (int t = 0; t < 6; t++) {
            const float* p = Q[q][tri[t]];
            v[q * 6 + t] = (ChunkVertex){ p[3], p[4], c, p[0], p[1], p[2] };
        }
    ItemModelRenderer::drawMesh(v, 24, 0xFFFFFFFFu, &g_terrain, true);
}

static void mushroomCowExtras(Mob* mob, MobPart* p, float , unsigned int light) {
    if (mob->isBaby()) return;

    RenderVec3 s16 = { 16.0f, 16.0f, 16.0f }; g_renderer.MatrixScaleV(&s16);
    const float DEG = 3.14159265f / 180.0f;

    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetFrontFaceCCW(true);

    g_renderer.MatrixPush();
    { RenderVec3 f = { 1, -1, 1 }; g_renderer.MatrixScaleV(&f); }
    { RenderVec3 t = { 0.2f, 0.4f, 0.5f }; g_renderer.MatrixTranslateV(&t); }
    g_renderer.MatrixRotateY(42 * DEG);
    renderMushroomTile(light);
    { RenderVec3 t = { 0.1f, 0, -0.6f }; g_renderer.MatrixTranslateV(&t); }
    g_renderer.MatrixRotateY(42 * DEG);
    renderMushroomTile(light);
    g_renderer.MatrixPop();

    g_renderer.MatrixPush();

    const MobPart& h = p[P_HEAD];
    { RenderVec3 t = { h.px / 16.0f, h.py / 16.0f, h.pz / 16.0f }; g_renderer.MatrixTranslateV(&t); }
    if (h.zRot != 0.0f) g_renderer.MatrixRotateZ(h.zRot);
    if (h.yRot != 0.0f) g_renderer.MatrixRotateY(h.yRot);
    if (h.xRot != 0.0f) g_renderer.MatrixRotateX(h.xRot);
    { RenderVec3 f = { 1, -1, 1 }; g_renderer.MatrixScaleV(&f); }
    { RenderVec3 t = { 0, 0.75f, -0.2f }; g_renderer.MatrixTranslateV(&t); }
    g_renderer.MatrixRotateY(12 * DEG);
    renderMushroomTile(light);
    g_renderer.MatrixPop();

    g_renderer.StateSetFaceCull(false);
}

CowRenderer::CowRenderer(const char* texPath, bool mushrooms)
    : texPath(texPath), mushrooms(mushrooms), haveTex(false) { shadowRadius = 0.7f; shadowStrength = 1.0f; }

void CowRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!haveTex) { haveTex = textureLoad16(texPath, &tex, TEX_FMT_5551); if (!haveTex) return; }
    build();
    Mob* mob = (Mob*)e;

    MobAnim m = mobAnimSetup(mob, rot, a);
    float ibody = m.bodyRot, dHead = m.headYaw, ipitch = m.pitch;
    float ws = m.speed, wp = m.pos;
    float pend = cosf(wp * 0.6662f) * 1.4f * ws;

    float hx = -ipitch * DEG2RAD, hy = dHead * DEG2RAD;
    parts[P_HEAD].xRot = hx; parts[P_HEAD].yRot = hy; parts[P_HEAD].zRot = 0;
    parts[P_HORN0].xRot = hx; parts[P_HORN0].yRot = hy; parts[P_HORN0].zRot = 0;
    parts[P_HORN1].xRot = hx; parts[P_HORN1].yRot = hy; parts[P_HORN1].zRot = 0;
    parts[P_BODY].xRot = 90.0f * DEG2RAD; parts[P_BODY].yRot = parts[P_BODY].zRot = 0;
    parts[P_UDDER].xRot = 90.0f * DEG2RAD; parts[P_UDDER].yRot = parts[P_UDDER].zRot = 0;
    parts[P_LEG0].xRot =  pend; parts[P_LEG1].xRot = -pend; parts[P_LEG2].xRot = -pend; parts[P_LEG3].xRot = pend;
    for (int i = P_LEG0; i <= P_LEG3; i++) { parts[i].yRot = parts[i].zRot = 0; }

    mobRenderParts(mob, parts, P_COUNT, &tex, x, y, z, ibody, a, 0xFFFFFFFFu, 8.0f, 4.0f,
                   1.0f, 0.0f, -1, -1.0f, 0, false, mushrooms ? mushroomCowExtras : 0);
}
