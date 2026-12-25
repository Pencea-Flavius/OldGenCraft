
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "render/render_manager.h"
#include "gpu/texture.h"
#include "world/level/tile/entity/beacon_tile_entity.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/local_player.h"
#include <cmath>

namespace {
struct UvVertex { float u, v; float x, y, z; };
const float HEIGHT = 256.0f;

int cutBeam(float top, float eye, bool close, float* out, int max) {
    int n = 0;
    float y = 0.0f;
    while (y < top && n < max - 1) {
        out[n++] = y;
        const float d = fabsf(y - eye);
        y += close && d < 8.0f ? 2.0f : close && d < 24.0f ? 6.0f : 32.0f;
    }
    out[n++] = top;
    return n;
}

void column(const float c[4][2], const float* cut, int n, float v0, float vPerBlock) {
    UvVertex* s = (UvVertex*)g_renderer.FrameAlloc((n - 1) * 24 * sizeof(UvVertex));
    if (!s) return;
    int k = 0;
    for (int side = 0; side < 4; side++) {
        const float* p = c[side];
        const float* q = c[(side + 1) & 3];
        for (int i = 0; i + 1 < n; i++) {
            const float y0 = cut[i], y1 = cut[i + 1], v1 = v0 + (y1 - y0) * vPerBlock;
            const UvVertex a = { 1.0f, v0, p[0], y0, p[1] }, b = { 0.0f, v0, q[0], y0, q[1] },
                           d = { 1.0f, v1, p[0], y1, p[1] }, e = { 0.0f, v1, q[0], y1, q[1] };
            s[k++] = a; s[k++] = b; s[k++] = d;
            s[k++] = d; s[k++] = b; s[k++] = e;
        }
    }
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, k, s, Renderer::VERTEX_TYPE_PT);
}
}

void renderBeacon(BeaconTileEntity* te, float a) {
    const float grown = te->beam();
    if (grown <= 0.0f) return;
    static Texture tex;
    static signed char state = 0;
    if (!state) state = textureLoad16("data/images/misc/beam.png", &tex, TEX_FMT_8888) ? 1 : -1;
    if (state < 0) return;

    const float t = (float)(te->level->w->time % 100000) + a;
    const float up = -t * 0.2f - floorf(-t * 0.2f) - 1.0f;
    const float turn = -t * 0.0375f;
    float inner[4][2];
    for (int i = 0; i < 4; i++) {
        const float ang = turn + 3.14159265f * (0.25f + 0.5f * i);
        inner[i][0] = 0.5f + cosf(ang) * 0.2f;
        inner[i][1] = 0.5f + sinf(ang) * 0.2f;
    }
    static const float outer[4][2] = { { 0.2f, 0.2f }, { 0.8f, 0.2f }, { 0.8f, 0.8f }, { 0.2f, 0.8f } };

    const LocalPlayer* p = g_level.player;
    const float dx = te->x + 0.5f - p->x, dz = te->z + 0.5f - p->z;
    float cut[48];
    const int n = cutBeam(HEIGHT * grown, p->y - te->y, dx * dx + dz * dz < 32.0f * 32.0f, cut, 48);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 at = { te->x - g_relBaseX, te->y - g_relBaseY, te->z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&at);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetAlphaTestEnable(false);
    textureBind(&tex);
    g_renderer.StateSetTextureWrap(false);

    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetColour(0xFFFFFFFFu);
    column(inner, cut, n, up, 2.5f);

    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA, 0, 0);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.StateSetColour(0x20FFFFFFu);
    column(outer, cut, n, up, 1.0f);

    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}
