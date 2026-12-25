
#include "render/render_manager.h"
#include "client/renderer/entity/pig_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/mob.h"
#include "world/entity/animal/pig.h"
#include "gpu/texture.h"
#include <math.h>

static const float DEG2RAD = 3.14159265f / 180.0f;

enum { P_HEAD, P_SNOUT, P_BODY, P_LEG0, P_LEG1, P_LEG2, P_LEG3, P_COUNT };
static MobPart parts[P_COUNT], saddle[P_COUNT];
static bool    g_built = false;
static Texture g_tex, g_saddleTex;
static bool    g_have = false, g_haveSaddle = false;

static void buildModel(MobPart* p, float g) {
    mobBuildBox(p[P_HEAD].base, -4,-4,-8,  4,4,0,  0,0,  8,8,8, false, g);
    p[P_HEAD].px = 0; p[P_HEAD].py = 12; p[P_HEAD].pz = -6;
    mobBuildBox(p[P_SNOUT].base, -2,0,-9,  2,3,-8, 16,16, 4,3,1, false, g);
    p[P_SNOUT].px = 0; p[P_SNOUT].py = 12; p[P_SNOUT].pz = -6;
    p[P_HEAD].head = p[P_SNOUT].head = true;
    mobBuildBox(p[P_BODY].base, -5,-10,-7, 5,6,1, 28,8, 10,16,8, false, g);
    p[P_BODY].px = 0; p[P_BODY].py = 11; p[P_BODY].pz = 2;
    const float lp[4][3] = { {-3,18,7}, {3,18,7}, {-3,18,-5}, {3,18,-5} };
    for (int i = 0; i < 4; i++) {
        mobBuildBox(p[P_LEG0+i].base, -2,0,-2, 2,6,2, 0,16, 4,6,4, false, g);
        p[P_LEG0+i].px = lp[i][0]; p[P_LEG0+i].py = lp[i][1]; p[P_LEG0+i].pz = lp[i][2];
    }
}

static void build() {
    if (g_built) return;
    buildModel(parts, 0);
    buildModel(saddle, 0.5f);

    dcacheFlush(parts, sizeof(parts));
    dcacheFlush(saddle, sizeof(saddle));
    g_built = true;
}

static void setAnim(MobPart* p, float hx, float hy, float pend) {
    p[P_HEAD].xRot = hx; p[P_HEAD].yRot = hy; p[P_HEAD].zRot = 0;
    p[P_SNOUT].xRot = hx; p[P_SNOUT].yRot = hy; p[P_SNOUT].zRot = 0;
    p[P_BODY].xRot = 90.0f * DEG2RAD; p[P_BODY].yRot = p[P_BODY].zRot = 0;
    p[P_LEG0].xRot =  pend; p[P_LEG1].xRot = -pend; p[P_LEG2].xRot = -pend; p[P_LEG3].xRot = pend;
    for (int i = P_LEG0; i <= P_LEG3; i++) { p[i].yRot = p[i].zRot = 0; }
}

PigRenderer::PigRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void PigRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!g_have) { g_have = textureLoad16("data/images/mob/pig.png", &g_tex, TEX_FMT_5551); if (!g_have) return; }
    build();
    Mob* mob = (Mob*)e;

    MobAnim m = mobAnimSetup(mob, rot, a);
    float ibody = m.bodyRot, dHead = m.headYaw, ipitch = m.pitch;
    float ws = m.speed, wp = m.pos;
    float pend = cosf(wp * 0.6662f) * 1.4f * ws;

    setAnim(parts, -ipitch * DEG2RAD, dHead * DEG2RAD, pend);
    mobRenderParts(mob, parts, P_COUNT, &g_tex, x, y, z, ibody, a, 0xFFFFFFFFu, 4.0f, 4.0f);

    if (((Pig*)e)->hasSaddle()) {

        static bool s_tried = false;
        if (!g_haveSaddle && !s_tried) {
            g_haveSaddle = textureLoad16("data/images/mob/saddle.png", &g_saddleTex, TEX_FMT_5551);
            s_tried = true;
        }
        if (g_haveSaddle) {
            setAnim(saddle, -ipitch * DEG2RAD, dHead * DEG2RAD, pend);
            mobRenderParts(mob, saddle, P_COUNT, &g_saddleTex, x, y, z, ibody, a, 0xFFFFFFFFu, 4.0f, 4.0f);
        }
    }
}
