
#include "client/renderer/entity/ghast_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/monster/ghast.h"
#include "world/level/levelgen/gen_random.h"
#include "gpu/texture.h"
#include <math.h>

enum { P_BODY, P_TENTACLE0, P_COUNT = P_TENTACLE0 + 9 };
static MobPart parts[P_COUNT];
static bool    g_built = false;
static Texture g_tex, g_texFire;
static bool    g_have = false;

static const float MODEL_DROP = 0.6f * 16.0f;

static void build() {
    if (g_built) return;
    const int yoffs = -16;

    mobBuildBox(parts[P_BODY].base, -8, -8, -8, 8, 8, 8, 0, 0, 16, 16, 16, false, 0);
    parts[P_BODY].px = 0; parts[P_BODY].py = (8 + 16) + yoffs + MODEL_DROP; parts[P_BODY].pz = 0;
    parts[P_BODY].xRot = parts[P_BODY].yRot = parts[P_BODY].zRot = 0;

    gen::Random random(1660);
    for (int i = 0; i < 9; i++) {
        MobPart& t = parts[P_TENTACLE0 + i];
        float xo = (((i % 3 - (i / 3 % 2) * 0.5f + 0.25f) / 2.0f * 2 - 1) * 5);
        float yo = (((i / 3) / 2.0f * 2 - 1) * 5);
        int len = random.nextInt(7) + 8;

        mobBuildBox(t.base, -1, 0, -1, 1, (float)len, 1, 0, 0, 2, len, 2, false, 0);
        t.px = xo;
        t.pz = yo;
        t.py = (float)(31 + yoffs) + MODEL_DROP;
        t.xRot = t.yRot = t.zRot = 0;
    }

    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

GhastRenderer::GhastRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

void GhastRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {
    if (!g_have) {
        g_have = textureLoad16("data/images/mob/ghast.png", &g_tex, TEX_FMT_5551) &&
                 textureLoad16("data/images/mob/ghast_fire.png", &g_texFire, TEX_FMT_5551);
        if (!g_have) return;
    }
    build();
    Mob*   mob   = (Mob*)e;
    Ghast* ghast = (Ghast*)e;

    MobAnim m = mobAnimSetup(mob, rot, a);

    float bob = (float)mob->tickCount + a;
    for (int i = 0; i < 9; i++)
        parts[P_TENTACLE0 + i].xRot = 0.2f * sinf(bob * 0.3f + i) + 0.4f;

    float ss = (ghast->oCharge + (ghast->charge - ghast->oCharge) * a) / 20.0f;
    if (ss < 0) ss = 0;
    ss = 1 / (ss * ss * ss * ss * ss * 2 + 1);
    float s  = (8 + ss) / 2;
    float hs = (8 + 1 / ss) / 2;

    mobRenderParts(mob, parts, P_COUNT, ghast->isCharging() ? &g_texFire : &g_tex, x, y, z,
                   m.bodyRot, a, 0xFFFFFFFFu, 8.0f, 4.0f, hs, 0.0f, -1, s);
}
