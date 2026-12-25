
#include "render/render_manager.h"
#include "client/renderer/entity/minecart_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/item_model.h"
#include "world/entity/minecart.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "platform/path.h"
#include "platform/dcache.h"
#include "util/mth.h"
#include <cmath>

extern World g_world;

static Texture s_tex;
static bool s_have = false, s_tried = false;

static const float DEG2RAD = 3.14159265f / 180.0f;
static const float PIF = 3.14159265f;

#define MC_PARTS 5
static MobVertex s_part[MC_PARTS][36];
static bool s_built = false;

struct PartDef { float px, py, pz; float xRot, yRot; };
static PartDef s_def[MC_PARTS];

static void buildModel() {
    if (s_built) return;

    mobBuildBox(s_part[0], -10.0f, -8.0f, -1.0f, 10.0f, 8.0f, 1.0f, 0, 10, 20, 16, 2, false, 0.0f);
    s_def[0] = { 0.0f, 4.0f, 0.0f, PIF * 0.5f, 0.0f };

    for (int i = 1; i <= 4; i++)
        mobBuildBox(s_part[i], -8.0f, -9.0f, -1.0f, 8.0f, -1.0f, 1.0f, 0, 0, 16, 8, 2, false, 0.0f);
    s_def[1] = { -9.0f, 4.0f, 0.0f,  0.0f, PIF * 0.5f * 3.0f };
    s_def[2] = {  9.0f, 4.0f, 0.0f,  0.0f, PIF * 0.5f };
    s_def[3] = {  0.0f, 4.0f, -7.0f, 0.0f, PIF };
    s_def[4] = {  0.0f, 4.0f,  7.0f, 0.0f, 0.0f };
    dcacheFlush(s_part, sizeof(s_part));
    s_built = true;
}

static void flashCube(float alpha) {
    struct PosVertex { float x, y, z; };
    static const unsigned char CORNER[6] = { 0, 1, 2, 2, 1, 3 };
    static PosVertex cube[36];
    static bool built = false;
    if (!built) {
        for (int i = 0; i < 36; i++) {
            const int face = i / 6, axis = face / 2, c = CORNER[i % 6];
            float p[3];
            p[axis] = (float)(face & 1);
            p[(axis + 1) % 3] = (float)(c & 1);
            p[(axis + 2) % 3] = (float)(c >> 1);
            cube[i] = { p[0], p[1] + 150.0f, p[2] };
        }
        dcacheFlush(cube, sizeof(cube));
        built = true;
    }
    g_renderer.StateSetTextureEnable(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetColour(((unsigned int)(alpha * 255.0f) << 24) | 0x00FFFFFFu);
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, cube, Renderer::VERTEX_TYPE_P);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetTextureEnable(true);
}

void MinecartRenderer::render(Entity* entity, float x, float y, float z, float rot, float a) {
    Minecart* cart = (Minecart*)entity;
    if (!s_tried) {
        s_have = textureLoad16(assetPath("data/images/item/minecart.png"), &s_tex, TEX_FMT_5551)
              || textureLoad16("data/images/item/minecart.png", &s_tex, TEX_FMT_5551);
        s_tried = true;
    }
    buildModel();

    float yaw = rot;
    float pitch = cart->xRot;

    float here[3];
    if (cart->railPos(x, y, z, here)) {
        float ahead[3], behind[3];
        if (!cart->railPosOffs(x, y, z,  0.3f, ahead))  { ahead[0] = here[0];  ahead[1] = here[1];  ahead[2] = here[2]; }
        if (!cart->railPosOffs(x, y, z, -0.3f, behind)) { behind[0] = here[0]; behind[1] = here[1]; behind[2] = here[2]; }

        x += here[0] - x;
        y += (ahead[1] + behind[1]) * 0.5f - y;
        z += here[2] - z;

        float dx = behind[0] - ahead[0];
        float dy = behind[1] - ahead[1];
        float dz = behind[2] - ahead[2];
        float len = sqrtf(dx * dx + dy * dy + dz * dz);
        if (len >= 0.0001f) {
            dx /= len; dy /= len; dz /= len;
            yaw   = atan2f(dz, dx) * 180.0f / PIF;

            pitch = atanf(dy) * 73.0f;
        }
    }

    unsigned int col = lightColorAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z));

    if (s_have) textureBindNoMip(&s_tex);
    else        g_renderer.StateSetTextureEnable(false);

    g_renderer.StateSetBlendEnable(false);

    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);

    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetColour(col);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    g_renderer.MatrixRotateY((180.0f - yaw) * DEG2RAD);
    g_renderer.MatrixRotateZ(-pitch * DEG2RAD);

    float ht = (float)cart->hurtTime - a;
    float dmg = cart->damage - a;
    if (dmg < 0.0f) dmg = 0.0f;
    if (ht > 0.0f)
        g_renderer.MatrixRotateX(sinf(ht) * ht * dmg / 10.0f * (float)cart->hurtDir * DEG2RAD);

    if (cart->type != Minecart::RIDEABLE) {

        static ItemModelRenderer s_models[6];

        static const struct { unsigned char block, up; } CARGO[6] = {
            { 0, 0 }, { BLOCK_CHEST, 8 }, { BLOCK_FURNACE, 6 }, { BLOCK_TNT, 6 }, { 0, 0 }, { BLOCK_HOPPER, 1 } };
        const int kind = cart->type >= 0 && cart->type < 6 ? cart->type : 0;
        ItemModelRenderer& model = s_models[kind];
        if (CARGO[kind].block && model.build(CARGO[kind].block, 0, ItemModelRenderer::AS_BLOCK) && !model.isFlat()) {
            g_renderer.MatrixPush();
            const float ss = 12 / 16.0f;
            RenderVec3 sc = { ss, ss, ss };
            g_renderer.MatrixScaleV(&sc);
            RenderVec3 up = { 0.0f, CARGO[kind].up / 16.0f, 0.0f };
            g_renderer.MatrixTranslateV(&up);
            const float left = kind == Minecart::TNT && cart->fuse >= 0 ? cart->fuse - a + 1.0f : 1000.0f;
            if (left < 10.0f) {
                float g = 1.0f - left / 10.0f;
                g = g < 0.0f ? 0.0f : g > 1.0f ? 1.0f : g;
                const float grow = 1.0f + g * g * g * g * 0.3f;
                RenderVec3 gv = { grow, grow, grow };
                g_renderer.MatrixScaleV(&gv);
            }
            g_renderer.MatrixRotateY(90.0f * DEG2RAD);
            RenderVec3 un = { -0.5f, -150.5f, -0.5f }; g_renderer.MatrixTranslateV(&un);
            g_renderer.StateSetColour(0xFFFFFFFFu);
            model.draw(col, true);
            if (left < 1000.0f && cart->fuse / 5 % 2 == 0) flashCube((1.0f - left / 100.0f) * 0.8f);
            g_renderer.MatrixPop();

            if (s_have) textureBindNoMip(&s_tex);
            g_renderer.StateSetColour(col);
        }
    }

    RenderVec3 flip = { -1.0f / 16.0f, -1.0f / 16.0f, 1.0f / 16.0f };
    g_renderer.MatrixScaleV(&flip);

    for (int i = 0; i < MC_PARTS; i++) {
        g_renderer.MatrixPush();
        RenderVec3 p = { s_def[i].px, s_def[i].py, s_def[i].pz };
        g_renderer.MatrixTranslateV(&p);
        if (s_def[i].yRot != 0.0f) g_renderer.MatrixRotateY(s_def[i].yRot);
        if (s_def[i].xRot != 0.0f) g_renderer.MatrixRotateX(s_def[i].xRot);

        mobDrawPartLit(s_part[i], col);
        g_renderer.MatrixPop();
    }

    g_renderer.MatrixPop();

    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    if (!s_have) g_renderer.StateSetTextureEnable(true);
}
