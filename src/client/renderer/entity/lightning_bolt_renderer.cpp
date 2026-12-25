
#include "render/render_manager.h"
#include "client/renderer/entity/lightning_bolt_renderer.h"
#include "world/entity/lightning_bolt.h"

namespace {
struct BoltVertex { unsigned int color; float x, y, z; };
const int MAX_STRIPS = 4 * (8 + 3 + 3);
BoltVertex s_verts[MAX_STRIPS * 8 * 3];
}

void LightningBoltRenderer::render(Entity* entity, float x, float y, float z, float, float) {
    LightningBolt* bolt = (LightningBolt*)entity;
    x -= g_relBaseX; y -= g_relBaseY; z -= g_relBaseZ;

    float xOffs[8], zOffs[8];
    float xOff = 0, zOff = 0;
    {
        Random random(bolt->seed);
        for (int h = 7; h >= 0; h--) {
            xOffs[h] = xOff;
            zOffs[h] = zOff;
            xOff += random.nextInt(11) - 5;
            zOff += random.nextInt(11) - 5;
        }
    }

    const unsigned int col = (77u << 24) | (128u << 16) | (115u << 8) | 115u;
    int n = 0;
    for (int r = 0; r < 4; r++) {
        Random random(bolt->seed);
        for (int p = 0; p < 3; p++) {
            int hs = 7, ht = 0;
            if (p > 0) hs = 7 - p;
            if (p > 0) ht = hs - 2;
            float xo0 = xOffs[hs] - xOff;
            float zo0 = zOffs[hs] - zOff;
            for (int h = hs; h >= ht; h--) {
                float xo1 = xo0, zo1 = zo0;
                if (p == 0) {
                    xo0 += random.nextInt(11) - 5;
                    zo0 += random.nextInt(11) - 5;
                } else {
                    xo0 += random.nextInt(31) - 15;
                    zo0 += random.nextInt(31) - 15;
                }
                float rr1 = 0.1f + r * 0.2f;
                if (p == 0) rr1 *= h * 0.1f + 1;
                float rr2 = 0.1f + r * 0.2f;
                if (p == 0) rr2 *= (h - 1) * 0.1f + 1;
                BoltVertex strip[10];
                for (int i = 0; i < 5; i++) {
                    float xx1 = x + 0.5f - rr1, zz1 = z + 0.5f - rr1;
                    if (i == 1 || i == 2) xx1 += rr1 * 2;
                    if (i == 2 || i == 3) zz1 += rr1 * 2;
                    float xx2 = x + 0.5f - rr2, zz2 = z + 0.5f - rr2;
                    if (i == 1 || i == 2) xx2 += rr2 * 2;
                    if (i == 2 || i == 3) zz2 += rr2 * 2;
                    strip[i * 2]     = (BoltVertex){ col, xx2 + xo0, y + h * 16.0f,       zz2 + zo0 };
                    strip[i * 2 + 1] = (BoltVertex){ col, xx1 + xo1, y + (h + 1) * 16.0f, zz1 + zo1 };
                }

                for (int k = 0; k < 8 && n + 3 <= (int)(sizeof(s_verts) / sizeof(s_verts[0])); k++) {
                    s_verts[n++] = strip[k];
                    s_verts[n++] = strip[k + 1];
                    s_verts[n++] = strip[k + 2];
                }
            }
        }
    }

    void* v = g_renderer.FrameCopy(s_verts, n * (int)sizeof(BoltVertex));
    if (!v) return;
    g_renderer.StateSetTextureEnable(false);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_FIX, 0, 0xFFFFFFFF);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PC);
    g_renderer.MatrixPop();
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetTextureEnable(true);
}
