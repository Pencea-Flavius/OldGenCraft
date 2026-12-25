
#include "render/render_manager.h"
#include "client/renderer/entity/experience_orb_renderer.h"
#include "world/entity/experience_orb.h"
#include "client/renderer/item_model.h"
#include "client/renderer/render.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "util/mth.h"
#include <math.h>
#include "client/renderer/entity/entity_renderer.h"

extern World   g_world;
extern Texture g_xpOrbTex;
extern bool    g_haveXpOrb;

void ExperienceOrbRenderer::render(Entity* entity, float x, float y, float z, float , float a) {
    if (!g_haveXpOrb) return;
    ExperienceOrb* orb = (ExperienceOrb*)entity;
    const Texture* tex = &g_xpOrbTex;

    int icon = orb->getIcon();
    float u0 = ((icon % 4) * 16 + 0) / 64.0f;
    float u1 = ((icon % 4) * 16 + 16) / 64.0f;
    float v0 = ((icon / 4) * 16 + 0) / 64.0f;
    float v1 = ((icon / 4) * 16 + 16) / 64.0f;
    float r = 1.0f, xo = 0.5f, yo = 0.25f;

    const int bx = Mth::floor(orb->x), by = Mth::floor(orb->y), bz = Mth::floor(orb->z);

    int key = lightKeyAt(&g_world, bx, by, bz);
    if (key != LIGHT_KEY_LIT) {
        int bl = (key & 15) + 7;
        key = (key & 0xF0) | (bl > 15 ? 15 : bl);
    }
    const float lb = lightRGBLuma(lightKeyRGB(key, 0.0f)) / 255.0f;

    float rr = (orb->tickCount + a) / 2;
    int rc = (int)((sinf(rr + 0 * Mth::PI * 2 / 3) + 1) * 0.5f * 255.0f * lb);
    int gc = (int)(255.0f * lb);
    int bc = (int)((sinf(rr + 2 * Mth::PI * 2 / 3) + 1) * 0.1f * 255.0f * lb);
    unsigned int c = (128u << 24) | ((unsigned)bc << 16) | ((unsigned)gc << 8) | (unsigned)rc;

    ChunkVertex q[6] = {
        { u0, v1, c, 0 - xo, 0 - yo, 0.0f },
        { u1, v1, c, r - xo, 0 - yo, 0.0f },
        { u1, v0, c, r - xo, 1 - yo, 0.0f },
        { u1, v0, c, r - xo, 1 - yo, 0.0f },
        { u0, v0, c, 0 - xo, 1 - yo, 0.0f },
        { u0, v1, c, 0 - xo, 0 - yo, 0.0f },
    };

    g_renderer.StateSetFaceCull(false);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);

    billboardFaceCamera();
    RenderVec3 sc = { 0.3f, 0.3f, 0.3f };
    g_renderer.MatrixScaleV(&sc);
    ItemModelRenderer::drawMesh(q, 6, 0xFFFFFFFFu, tex, true);
    g_renderer.MatrixPop();
    g_renderer.StateSetFaceCull(true);
}
