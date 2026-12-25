
#include "client/renderer/entity/ozelot_renderer.h"
#include "platform/dcache.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/animal/ozelot.h"
#include "gpu/texture.h"
#include <math.h>

static const float PI = 3.14159265f;
static const float DEG2RAD = PI / 180.0f;

static const float xo = 0, yo = 16, zo = -9;
static const float headWalkY = -1 + yo,    headWalkZ = 0 + zo;
static const float bodyWalkY = -4 + yo,    bodyWalkZ = -1 + zo;
static const float tail1WalkY = -1 + yo,   tail1WalkZ = 17 + zo;
static const float tail2WalkY = 4 + yo,    tail2WalkZ = 23 + zo;
static const float backLegY = 2.f + yo,    backLegZ = 14 + zo;
static const float frontLegY = -2.2f + yo, frontLegZ = 4.f + zo;

enum { P_HEAD, P_NOSE, P_EAR1, P_EAR2, P_BODY, P_TAIL1, P_TAIL2,
       P_BACKL, P_BACKR, P_FRONTL, P_FRONTR, P_COUNT };
static MobPart parts[P_COUNT];
static bool    g_built = false;

enum { SNEAK_STATE, WALK_STATE, SPRINT_STATE, SITTING_STATE };
static int state = WALK_STATE;

static void build() {
    if (g_built) return;
    mobBuildBox(parts[P_HEAD].base, -2.5f, -2, -3, 2.5f, 2, 2, 0, 0, 5, 4, 5, false, 0);
    mobBuildBox(parts[P_NOSE].base, -1.5f, 0, -4, 1.5f, 2, -2, 0, 24, 3, 2, 2, false, 0);
    mobBuildBox(parts[P_EAR1].base, -2, -3, 0, -1, -2, 2, 0, 10, 1, 1, 2, false, 0);
    mobBuildBox(parts[P_EAR2].base, 1, -3, 0, 2, -2, 2, 6, 10, 1, 1, 2, false, 0);
    for (int i = P_HEAD; i <= P_EAR2; i++) parts[i].head = true;
    mobBuildBox(parts[P_BODY].base, -2, 3, -8, 2, 19, -2, 20, 0, 4, 16, 6, false, 0);
    mobBuildBox(parts[P_TAIL1].base, -0.5f, 0, 0, 0.5f, 8, 1, 0, 15, 1, 8, 1, false, 0);
    mobBuildBox(parts[P_TAIL2].base, -0.5f, 0, 0, 0.5f, 8, 1, 4, 15, 1, 8, 1, false, 0);
    mobBuildBox(parts[P_BACKL].base, -1, 0, 1, 1, 6, 3, 8, 13, 2, 6, 2, false, 0);
    mobBuildBox(parts[P_BACKR].base, -1, 0, 1, 1, 6, 3, 8, 13, 2, 6, 2, false, 0);
    mobBuildBox(parts[P_FRONTL].base, -1, 0, 0, 1, 10, 2, 40, 0, 2, 10, 2, false, 0);
    mobBuildBox(parts[P_FRONTR].base, -1, 0, 0, 1, 10, 2, 40, 0, 2, 10, 2, false, 0);
    for (int i = P_HEAD; i <= P_EAR2; i++) parts[i].px = 0 + xo;
    parts[P_BODY].px = parts[P_TAIL1].px = parts[P_TAIL2].px = 0 + xo;
    parts[P_BACKL].px = 1.1f + xo;  parts[P_BACKR].px = -1.1f + xo;
    parts[P_FRONTL].px = 1.2f + xo; parts[P_FRONTR].px = -1.2f + xo;
    dcacheFlush(parts, sizeof(parts));
    g_built = true;
}

OzelotRenderer::OzelotRenderer() { shadowRadius = 0.4f; shadowStrength = 1.0f; }

void OzelotRenderer::render(Entity* e, float x, float y, float z, float rot, float a) {

    static Texture tex[4];
    static bool have[4], tried = false;
    if (!tried) {
        tried = true;
        static const char* PATHS[4] = {
            "data/images/mob/ozelot.png", "data/images/mob/cat_black.png",
            "data/images/mob/cat_red.png", "data/images/mob/cat_siamese.png",
        };
        for (int i = 0; i < 4; i++) have[i] = textureLoad16(PATHS[i], &tex[i], TEX_FMT_5551);
    }
    Ozelot* oz = (Ozelot*)e;
    int type = oz->getCatType();
    if (type < 0 || type > 3) type = 0;
    if (!have[type]) return;
    build();

    MobAnim m = mobAnimSetup(oz, rot, a);
    const float time = m.pos, r = m.speed;
    MobPart* p = parts;

    float headY = headWalkY, headZ = headWalkZ;
    p[P_BODY].py = bodyWalkY;   p[P_BODY].pz = bodyWalkZ;
    p[P_TAIL1].py = tail1WalkY; p[P_TAIL1].pz = tail1WalkZ;
    p[P_TAIL2].py = tail2WalkY; p[P_TAIL2].pz = tail2WalkZ;
    p[P_FRONTL].py = p[P_FRONTR].py = frontLegY;
    p[P_FRONTL].pz = p[P_FRONTR].pz = frontLegZ;
    p[P_BACKL].py = p[P_BACKR].py = backLegY;
    p[P_BACKL].pz = p[P_BACKR].pz = backLegZ;
    p[P_TAIL1].xRot = 0.9f;

    if (oz->isSneaking()) {
        p[P_BODY].py += 1;
        headY += 2;
        p[P_TAIL1].py += 1;
        p[P_TAIL2].py += -4;
        p[P_TAIL2].pz += 2;
        p[P_TAIL1].xRot = 0.5f * PI;
        p[P_TAIL2].xRot = 0.5f * PI;
        state = SNEAK_STATE;
    } else if (oz->isSprinting()) {
        p[P_TAIL2].py = p[P_TAIL1].py;
        p[P_TAIL2].pz += 2;
        p[P_TAIL1].xRot = 0.5f * PI;
        p[P_TAIL2].xRot = 0.5f * PI;
        state = SPRINT_STATE;
    } else if (oz->isSitting()) {
        p[P_BODY].xRot = 45 * DEG2RAD;
        p[P_BODY].py += -4;
        p[P_BODY].pz += 5;
        headY += -3.3f;
        headZ += 1;

        p[P_TAIL1].py += 8;
        p[P_TAIL1].pz += -2;
        p[P_TAIL2].py += 2;
        p[P_TAIL2].pz += -0.8f;
        p[P_TAIL1].xRot = PI * 0.55f;
        p[P_TAIL2].xRot = PI * 0.85f;

        p[P_FRONTL].xRot = p[P_FRONTR].xRot = -PI * 0.05f;
        p[P_FRONTL].py = p[P_FRONTR].py = frontLegY + 2;
        p[P_FRONTL].pz = p[P_FRONTR].pz = -7;

        p[P_BACKL].xRot = p[P_BACKR].xRot = -PI * 0.5f;
        p[P_BACKL].py = p[P_BACKR].py = backLegY + 3;
        p[P_BACKL].pz = p[P_BACKR].pz = backLegZ - 4;
        state = SITTING_STATE;
    } else {
        state = WALK_STATE;
    }
    for (int i = P_HEAD; i <= P_EAR2; i++) { p[i].py = headY; p[i].pz = headZ; }

    for (int i = P_HEAD; i <= P_EAR2; i++) {
        p[i].xRot = -m.pitch * DEG2RAD;
        p[i].yRot = m.headYaw * DEG2RAD;
    }
    if (state != SITTING_STATE) {
        p[P_BODY].xRot = 90 * DEG2RAD;
        if (state == SPRINT_STATE) {
            p[P_BACKL].xRot  = (cosf(time * 0.6662f) * 1.f) * r;
            p[P_BACKR].xRot  = (cosf(time * 0.6662f + 0.3f) * 1.f) * r;
            p[P_FRONTL].xRot = (cosf(time * 0.6662f + PI + 0.3f) * 1.f) * r;
            p[P_FRONTR].xRot = (cosf(time * 0.6662f + PI) * 1.f) * r;
            p[P_TAIL2].xRot = 0.55f * PI + 0.1f * PI * cosf(time) * r;
        } else {
            p[P_BACKL].xRot  = (cosf(time * 0.6662f) * 1.f) * r;
            p[P_BACKR].xRot  = (cosf(time * 0.6662f + PI) * 1.f) * r;
            p[P_FRONTL].xRot = (cosf(time * 0.6662f + PI) * 1.f) * r;
            p[P_FRONTR].xRot = (cosf(time * 0.6662f) * 1.f) * r;
            if (state == WALK_STATE) p[P_TAIL2].xRot = 0.55f * PI + 0.25f * PI * cosf(time) * r;
            else                     p[P_TAIL2].xRot = 0.55f * PI + 0.15f * PI * cosf(time) * r;
        }
    }

    mobRenderParts(oz, parts, P_COUNT, &tex[type], x, y, z, m.bodyRot, a, 0xFFFFFFFFu,
                   7.5f, 3.0f, oz->isTame() ? 0.8f : 1.0f, 0.0f, -1, -1.0f, 0, false,
                   0, 0, 0.75f);
}
