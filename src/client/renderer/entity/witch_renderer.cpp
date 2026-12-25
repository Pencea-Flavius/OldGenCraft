
#include "client/renderer/entity/witch_renderer.h"
#include "render/render_manager.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/item_model.h"
#include "platform/dcache.h"
#include "world/entity/monster/witch.h"
#include "world/item/item.h"
#include "gpu/texture.h"

static const float PI = 3.14159265f, DEG2RAD = PI / 180.0f;

enum { P_HEAD, P_NOSE, P_MOLE, P_BRIM, P_HAT1, P_HAT2, P_HAT3, P_BODY, P_ROBE, P_ARM0, P_ARM1, P_HANDS, P_LEG0, P_LEG1, P_COUNT };
static MobPart parts[P_COUNT];
static MobPart s_hold;

static void build() {
    static bool built = false;
    if (built) return;
    built = true;
    #define BOX(p, tx, ty, x, y, z, w, h, d, m, g) mobBuildBox(parts[p].base, x, y, z, (x) + (w), (y) + (h), (z) + (d), tx, ty, w, h, d, m, g, 64.0f, 128.0f)
    BOX(P_HEAD,   0,  0, -4, -10, -4,  8, 10, 8, false, 0.0f);
    BOX(P_NOSE,  24,  0, -1,  -1, -6,  2,  4, 2, false, 0.0f);
    BOX(P_MOLE,   0,  0,  0, 3, -6.75f, 1, 1, 1, false, -0.25f);
    BOX(P_BRIM,   0, 64,  0,   0,  0, 10,  2, 10, false, 0.0f);
    BOX(P_HAT1,   0, 76,  0,   0,  0,  7,  4, 7, false, 0.0f);
    BOX(P_HAT2,   0, 87,  0,   0,  0,  4,  4, 4, false, 0.0f);
    BOX(P_HAT3,   0, 95,  0,   0,  0,  1,  2, 1, false, 0.25f);
    BOX(P_BODY,  16, 20, -4,   0, -3,  8, 12, 6, false, 0.0f);
    BOX(P_ROBE,   0, 38, -4,   0, -3,  8, 18, 6, false, 0.5f);
    BOX(P_ARM0,  44, 22, -8,  -2, -2,  4,  8, 4, false, 0.0f);
    BOX(P_ARM1,  44, 22,  4,  -2, -2,  4,  8, 4, false, 0.0f);
    BOX(P_HANDS, 40, 38, -4,   2, -2,  8,  4, 4, false, 0.0f);
    BOX(P_LEG0,   0, 22, -2,   0, -2,  4, 12, 4, false, 0.0f);
    BOX(P_LEG1,   0, 22, -2,   0, -2,  4, 12, 4, true,  0.0f);
    #undef BOX
    for (int i = P_ARM0; i <= P_HANDS; i++) { parts[i].py = 3; parts[i].pz = -1; parts[i].xRot = -0.75f; }
    parts[P_LEG0].px = -2; parts[P_LEG0].py = 12;
    parts[P_LEG1].px =  2; parts[P_LEG1].py = 12;
    dcacheFlush(parts, sizeof(parts));
}

static void heldPotion(Mob* mob, MobPart* , float , unsigned int light) {
    const int potion = ((Witch*)mob)->drinking;
    if (!potion) return;
    static ItemModelRenderer model;
    if (!model.buildShared(ITEM_POTION, (short)potion, light)) return;
    const MobPart& nose = s_hold;
    #define MOVE(x, y, z)  { RenderVec3 v = { x, y, z }; g_renderer.MatrixTranslateV(&v); }
    #define SCALE(s)       { RenderVec3 v = { s, s, s }; g_renderer.MatrixScaleV(&v); }
    g_renderer.MatrixPush();
    MOVE(nose.px, nose.py, nose.pz);
    g_renderer.MatrixRotateZ(nose.zRot);
    g_renderer.MatrixRotateY(nose.yRot);
    g_renderer.MatrixRotateX(nose.xRot);
    SCALE(16.0f);
    MOVE(-0.0625f + 0.25f, 0.53125f + 0.1875f, 0.21875f - 0.1875f);
    SCALE(0.375f);
    g_renderer.MatrixRotateZ(60.0f * DEG2RAD);
    g_renderer.MatrixRotateX(-90.0f * DEG2RAD);
    g_renderer.MatrixRotateZ(20.0f * DEG2RAD);
    g_renderer.MatrixRotateX(-15.0f * DEG2RAD);
    g_renderer.MatrixRotateZ(40.0f * DEG2RAD);
    ItemModelRenderer::applyFlatPreTransform();
    model.drawShared(true);
    g_renderer.MatrixPop();
    #undef MOVE
    #undef SCALE
}

WitchRenderer::WitchRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void WitchRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    static Texture tex;
    static bool tried = false, have = false;
    if (!tried) { tried = true; have = textureLoad16("data/images/mob/villager/witch.png", &tex, TEX_FMT_5551); }
    if (!have) return;
    build();
    Witch* w = (Witch*)e;
    const MobAnim m = mobAnimSetup(w, rot, a);

    MobPart& head = parts[P_HEAD];
    head.yRot = m.headYaw * DEG2RAD;
    head.xRot = -m.pitch * DEG2RAD;
    parts[P_LEG0].xRot = cosf(m.pos * 0.6662f) * 1.4f * m.speed * 0.5f;
    parts[P_LEG1].xRot = cosf(m.pos * 0.6662f + PI) * 1.4f * m.speed * 0.5f;

    const float pace = 0.01f * (w->entityId % 10);
    float nx = sinf(w->tickCount * pace) * 4.5f * DEG2RAD, ny = -2.0f, nz = 0.0f;
    const float nr = cosf(w->tickCount * pace) * 2.5f * DEG2RAD;
    if (w->drinking) { nx = -0.9f; ny += 0.1875f * 16.0f; nz = -0.09375f * 16.0f; }
    mobPartAttach(parts[P_NOSE], head, 0, ny, nz, nx, 0, nr);
    mobPartAttach(s_hold, head, 0, -2.0f, 0, nx, 0, nr);
    mobPartAttach(parts[P_MOLE], parts[P_NOSE], 0, -2, 0, 0, 0, 0);
    mobPartAttach(parts[P_BRIM], head, -5, -10.03125f, -5, 0, 0, 0);
    mobPartAttach(parts[P_HAT1], parts[P_BRIM], 1.75f, -4, 2, -0.05235988f, 0, 0.02617994f);
    mobPartAttach(parts[P_HAT2], parts[P_HAT1], 1.75f, -4, 2, -0.10471976f, 0, 0.05235988f);
    mobPartAttach(parts[P_HAT3], parts[P_HAT2], 1.75f, -2, 2, -PI / 15.0f, 0, 0.10471976f);

    mobRenderParts(w, parts, P_COUNT, &tex, x, y, z, m.bodyRot, a, 0xFFFFFFFFu, 0.0f, 0.0f, 15 / 16.0f,
                   0.0f, -1, -1.0f, 0, false, heldPotion);
}
