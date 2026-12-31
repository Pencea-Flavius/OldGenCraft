
#include "render/render_manager.h"
#include "client/renderer/entity/fishing_hook_renderer.h"
#include "world/entity/fishing_hook.h"
#include "world/level/level.h"
#include "world/entity/player.h"
#include "client/renderer/item_model.h"
#include "client/renderer/render.h"
#include "client/player/player.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/item_hand.h"
#include "gpu/texture.h"
#include "util/mth.h"
#include <math.h>
#include "client/renderer/entity/entity_renderer.h"
extern Level g_level;

extern World   g_world;
extern Texture g_particlesTex;
extern bool    g_haveParticles;

static const float PI_F = 3.14159265f;

static void vecXRot(float& x, float& y, float& z, float a) {
    float c = cosf(a), s = sinf(a);
    float yy = y * c + z * s, zz = z * c - y * s;
    y = yy; z = zz; (void)x;
}
static void vecYRot(float& x, float& y, float& z, float a) {
    float c = cosf(a), s = sinf(a);
    float xx = x * c + z * s, zz = z * c - x * s;
    x = xx; z = zz; (void)y;
}

struct LineVtx { unsigned int color; float x, y, z; };

void FishingHookRenderer::render(Entity* entity, float x, float y, float z, float , float a) {
    FishingHook* hook = (FishingHook*)entity;

    if (g_haveParticles) {
        const Texture* tex = &g_particlesTex;
        int xi = 1;
        int yi = 2;

        float u0 = ((xi) * 8 + 0.5f) / (float)tex->texW;
        float u1 = ((xi) * 8 + 7.5f) / (float)tex->texW;
        float v0 = ((yi) * 8 + 0.5f) / (float)tex->texH;
        float v1 = ((yi) * 8 + 7.5f) / (float)tex->texH;
        float r = 1.0f;
        float xo = 0.5f;
        float yo = 0.5f;

        unsigned int c = lightColorAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z));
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
        RenderVec3 sc = { 1 / 2.0f, 1 / 2.0f, 1 / 2.0f };
        g_renderer.MatrixScaleV(&sc);

        billboardFaceCamera();
        ItemModelRenderer::drawMesh(q, 6, 0xFFFFFFFFu, tex, true);
        g_renderer.MatrixPop();
        g_renderer.StateSetFaceCull(true);
    }

    Player* owner = hook->owner;
    if (owner != 0) {
        float swing = owner->getAttackAnim(a);
        float swing2 = sinf(sqrtf(swing) * PI_F);

        float vx = -0.5f, vy = 0.03f, vz = 0.8f;
        vecXRot(vx, vy, vz, -(owner->xRotO + (owner->xRot - owner->xRotO) * a) * PI_F / 180);
        vecYRot(vx, vy, vz, -(owner->yRotO + (owner->yRot - owner->yRotO) * a) * PI_F / 180);
        vecYRot(vx, vy, vz, swing2 * 0.5f);
        vecXRot(vx, vy, vz, -swing2 * 0.7f);

        float xp = owner->xo + (owner->x - owner->xo) * a + vx;
        float yp = owner->yo + (owner->y - owner->yo) * a + vy;
        float zp = owner->zo + (owner->z - owner->zo) * a + vz;
        float yOffset = 0;

        const bool seen = g_thirdPerson > 0 || owner != (Player*)g_level.player;
        if (!seen && g_rodTipValid) {
            const float DEG = PI_F / 180.0f;
            float k = tanf(g_worldFov * 0.5f * DEG) / tanf(handFov() * 0.5f * DEG);
            float ex = g_rodTipEye[0] * k, ey = g_rodTipEye[1] * k, ez = g_rodTipEye[2];
            float pitch = owner->xRotO + (owner->xRot - owner->xRotO) * a;
            float yaw   = owner->yRotO + (owner->yRot - owner->yRotO) * a;
            float cp = cosf(pitch * DEG), sp = sinf(pitch * DEG);
            float cy = cosf(yaw * DEG),   sy = sinf(yaw * DEG);
            float fx = -cp * sy, fy = sp, fz = cp * cy;
            float rx = -cy,      ry = 0,  rz = -sy;
            float ux = sy * sp,  uy = cp, uz = -cy * sp;
            xp = g_camX + ex * rx + ey * ux - ez * fx;
            yp = g_camY + ex * ry + ey * uy - ez * fy;
            zp = g_camZ + ex * rz + ey * uz - ez * fz;
        }

        if (seen) {
            float rr = (owner->yBodyRotO + (owner->yBodyRot - owner->yBodyRotO) * a) * PI_F / 180;
            float ss = sinf(rr);
            float cc = cosf(rr);
            xp = owner->xo + (owner->x - owner->xo) * a - cc * 0.35f - ss * 0.85f;
            yp = owner->yo + yOffset + (owner->y - owner->yo) * a - 0.45f;
            zp = owner->zo + (owner->z - owner->zo) * a - ss * 0.35f + cc * 0.85f;
        }

        float xh = hook->xOld + (hook->x - hook->xOld) * a;
        float yh = hook->yOld + (hook->y - hook->yOld) * a + 4 / 16.0f;
        float zh = hook->zOld + (hook->z - hook->zOld) * a;

        float xa = xp - xh;
        float ya = yp - yh;
        float za = zp - zh;

        const int steps = 16;
        LineVtx* v = (LineVtx*)g_renderer.FrameAlloc((steps + 1) * sizeof(LineVtx));
        if (!v) return;
        for (int i = 0; i <= steps; i++) {
            float aa = i / (float)steps;
            v[i].color = 0xFF000000u;
            v[i].x = x + xa * aa;
            v[i].y = y + ya * (aa * aa + aa) * 0.5f + 4 / 16.0f;
            v[i].z = z + za * aa;
        }
        g_renderer.StateSetTextureEnable(false);
        g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
        g_renderer.MatrixPush();
        g_renderer.MatrixSetIdentity();
        RenderVec3 b = { -g_relBaseX, -g_relBaseY, -g_relBaseZ };
        g_renderer.MatrixTranslateV(&b);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_LINE_STRIP, steps + 1, v, Renderer::VERTEX_TYPE_PC);
        g_renderer.MatrixPop();
        g_renderer.StateSetTextureEnable(true);
    }
}
