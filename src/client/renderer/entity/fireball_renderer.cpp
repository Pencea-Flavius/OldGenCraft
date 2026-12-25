
#include "render/render_manager.h"
#include "client/renderer/entity/fireball_renderer.h"
#include "world/entity/entity.h"
#include "world/item/item.h"
#include "world/entity/entity_types.h"
#include "client/renderer/item_hand.h"
#include "client/renderer/item_model.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/render.h"
#include "gpu/texture.h"
#include <math.h>
#include "client/renderer/entity/entity_renderer.h"

static void faceCamera(float x, float y, float z) {
    billboardFaceCamera();
}

void FireballRenderer::render(Entity* e, float x, float y, float z, float , float ) {
    float u0, v0, u1, v1;

    const short aux = e->getEntityTypeId() == EntityTypes::IdDragonFireball ? 1 : 0;
    const Texture* tex = itemFlatIconUV(ITEM_FIRE_CHARGE, aux, &u0, &v0, &u1, &v1);
    if (!tex) return;

    const unsigned int c = 0xFFFFFFFFu;
    const float r = 1.0f, xo = 0.5f, yo = 0.25f;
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
    RenderVec3 sc = { scale, scale, scale };
    g_renderer.MatrixScaleV(&sc);
    faceCamera(x, y, z);
    ItemModelRenderer::drawMesh(q, 6, 0xFFFFFFFFu, tex, true);
    g_renderer.MatrixPop();
    g_renderer.StateSetFaceCull(true);
}

void FireballRenderer::renderFlame(Entity* e, float x, float y, float z, float ) {
    extern bool g_haveTerrain;
    extern Texture g_terrain;
    if (!g_haveTerrain) return;

    const float s = e->bbWidth * 1.4f;
    const float yo = e->y - e->bb.y0;
    const float r = 1.0f, xo = 0.5f;

    const float T = 1.0f / 16.0f, HT = T / 32.0f;
    const float u0 = 16.0f * T - HT, u1 = 15.0f * T + HT;
    const float v0 = 1 * T + HT, v1 = 2 * T - HT;
    const unsigned int c = 0xFFFFFFFFu;
    ChunkVertex q[6] = {
        { u1, v1, c, 0 - xo, 0 - yo,    0.0f },
        { u0, v1, c, r - xo, 0 - yo,    0.0f },
        { u0, v0, c, r - xo, 1.4f - yo, 0.0f },
        { u0, v0, c, r - xo, 1.4f - yo, 0.0f },
        { u1, v0, c, 0 - xo, 1.4f - yo, 0.0f },
        { u1, v1, c, 0 - xo, 0 - yo,    0.0f },
    };

    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    RenderVec3 sc = { s, s, s };
    g_renderer.MatrixScaleV(&sc);
    faceCamera(x, y, z);
    RenderVec3 fwd = { 0.0f, 0.0f, 0.1f };
    g_renderer.MatrixTranslateV(&fwd);

    ItemModelRenderer::drawMesh(q, 6, 0xFFFFFFFFu, &g_terrain, true);
    g_renderer.MatrixPop();
    g_renderer.StateSetFaceCull(true);
}
