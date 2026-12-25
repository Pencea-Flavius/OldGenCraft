#include "client/renderer/entity/wither_renderer.h"
#include "render/render_manager.h"
#include "client/renderer/entity/mob_model.h"
#include "platform/dcache.h"
#include "world/entity/boss/wither_boss.h"
#include "world/entity/boss/wither_skull.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"

static const float PI = 3.14159265f, DEG2RAD = PI / 180.0f;

enum { P_HEAD0, P_HEAD1, P_HEAD2, P_SHOULDERS, P_SPINE, P_RIB0, P_RIB1, P_RIB2, P_TAIL, P_COUNT };
static MobPart parts[P_COUNT];
static MobPart aura[P_COUNT];

enum { SKIN, SKIN_INVUL, SHIELD };
static Texture* witherTex(int k) {
    static const char* const FILE_OF[3] = { "data/images/mob/wither.png", "data/images/mob/wither_invul.png", "data/images/armor/witherarmor.png" };
    static Texture tex[3];
    static signed char state[3];
    if (!state[k]) state[k] = textureLoad16(FILE_OF[k], &tex[k], TEX_FMT_5551) ? 1 : -1;
    return state[k] > 0 ? &tex[k] : 0;
}

static void build() {
    static bool built = false;
    if (built) return;
    built = true;
    #define BOX(p, tx, ty, x, y, z, w, h, d) mobBuildBox(parts[p].base, x, y, z, (x) + (w), (y) + (h), (z) + (d), tx, ty, w, h, d, false, 0.0f, 64.0f, 64.0f)
    BOX(P_HEAD0,  0,  0,  -4,   -4,   -4,    8, 8, 8);
    BOX(P_HEAD1, 32,  0,  -4,   -4,   -4,    6, 6, 6);
    BOX(P_HEAD2, 32,  0,  -4,   -4,   -4,    6, 6, 6);
    BOX(P_SHOULDERS, 0, 16, -10, 3.9f, -0.5f, 20, 3, 3);
    BOX(P_SPINE,  0, 22,   0,    0,    0,    3, 10, 3);
    BOX(P_RIB0,  24, 22,  -4, 1.5f, 0.5f,   11, 2, 2);
    BOX(P_RIB1,  24, 22,  -4, 4.0f, 0.5f,   11, 2, 2);
    BOX(P_RIB2,  24, 22,  -4, 6.5f, 0.5f,   11, 2, 2);
    BOX(P_TAIL,  12, 22,   0,    0,    0,    3, 6, 3);
    #undef BOX
    parts[P_HEAD1].px = -8; parts[P_HEAD1].py = 4;
    parts[P_HEAD2].px = 10; parts[P_HEAD2].py = 4;
    for (int i = P_SPINE; i <= P_RIB2; i++) { parts[i].px = -2; parts[i].py = 6.9f; parts[i].pz = -0.5f; }
    for (int i = 0; i < P_COUNT; i++) {
        aura[i] = parts[i];
        for (int v = 0; v < 36; v++) { aura[i].base[v].x *= 1.1f; aura[i].base[v].y *= 1.1f; aura[i].base[v].z *= 1.1f; }
    }
    dcacheFlush(parts, sizeof(parts));
    dcacheFlush(aura, sizeof(aura));
}

WitherRenderer::WitherRenderer() { shadowRadius = 1.0f; shadowStrength = 1.0f; }

void WitherRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    WitherBoss* w = (WitherBoss*)e;
    const int inv = w->invulnerableTicks;
    Texture* tex = witherTex(inv > 0 && (inv > 80 || inv / 5 % 2 != 1) ? SKIN_INVUL : SKIN);
    if (!tex) return;
    build();
    const MobAnim m = mobAnimSetup(w, rot, a);
    const float age = w->tickCount + a, c = cosf(age * 0.1f);

    parts[P_HEAD0].yRot = m.headYaw * DEG2RAD;
    parts[P_HEAD0].xRot = -m.pitch * DEG2RAD;
    for (int i = 0; i < 2; i++) {
        parts[P_HEAD1 + i].yRot = (w->headYaw[i] - w->yBodyRot) * DEG2RAD;
        parts[P_HEAD1 + i].xRot = w->headPitch[i] * DEG2RAD;
    }
    const float spine = (0.065f + 0.05f * c) * PI;
    for (int i = P_SPINE; i <= P_RIB2; i++) parts[i].xRot = spine;
    parts[P_TAIL].px = -2.0f;
    parts[P_TAIL].py = 6.9f + cosf(spine) * 10.0f;
    parts[P_TAIL].pz = -0.5f + sinf(spine) * 10.0f;
    parts[P_TAIL].xRot = (0.265f + 0.1f * c) * PI;

    MobArmorPass pass = { w->isPowered() ? witherTex(SHIELD) : 0, aura, P_COUNT, 0xFF808080u, true, cosf(age * 0.02f) * 3.0f, age * 0.01f, false, true };
    const bool armored = pass.tex != 0;
    if (armored) for (int i = 0; i < P_COUNT; i++) {
        aura[i].px = parts[i].px * 1.1f; aura[i].py = parts[i].py * 1.1f - 0.16f; aura[i].pz = parts[i].pz * 1.1f;
        aura[i].xRot = parts[i].xRot; aura[i].yRot = parts[i].yRot; aura[i].zRot = parts[i].zRot;
    }
    const float scale = inv > 0 ? 2.0f - (inv - a) / 220.0f * 0.5f : 2.0f;
    mobRenderParts(w, parts, P_COUNT, tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 0.0f, 0.0f, scale,
                   0.0f, -1, -1.0f, 0, false, 0, armored ? &pass : 0);
}

void WitherSkullRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static MobVertex head[36];
    static bool built = false;
    Texture* tex = witherTex(((WitherSkull*)e)->dangerous ? SKIN_INVUL : SKIN);
    if (!tex) return;
    if (!built) {
        built = true;
        mobBuildBox(head, -4, -8, -4, 4, 0, 4, 0, 35, 8, 8, 8, false, 0.0f, 64.0f, 64.0f);
        dcacheFlush(head, sizeof(head));
    }
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 at = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&at);
    RenderVec3 sc = { -1 / 16.0f, -1 / 16.0f, 1 / 16.0f };
    g_renderer.MatrixScaleV(&sc);
    g_renderer.MatrixRotateY((180.0f - rot) * DEG2RAD);
    g_renderer.MatrixRotateX(-(e->xRotO + (e->xRot - e->xRotO) * a) * DEG2RAD);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetAlphaTestEnable(true);
    textureBind(tex);
    mobDrawPartLit(head, 0xFFFFFFFFu);
    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}
