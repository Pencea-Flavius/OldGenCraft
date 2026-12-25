
#include "render/render_manager.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/ender_chest_tile_entity.h"
#include "gpu/texture.h"
#include "platform/dcache.h"
#include "platform/path.h"
#include "client/player/player_state.h"
#include <math.h>

static Texture s_single, s_double;
static bool    s_loaded = false, s_singleOk = false, s_doubleOk = false;

static void ensureAssets() {
    if (s_loaded) return;
    s_loaded = true;
    s_singleOk = textureLoad16(assetPath("data/images/item/chest/normal.png"), &s_single, TEX_FMT_5551)
              || textureLoad16("data/images/item/chest/normal.png", &s_single, TEX_FMT_5551);
    s_doubleOk = textureLoad16(assetPath("data/images/item/chest/double_normal.png"), &s_double, TEX_FMT_5551)
              || textureLoad16("data/images/item/chest/double_normal.png", &s_double, TEX_FMT_5551);
}

const Texture* chestModelTexture() {
    ensureAssets();
    return s_singleOk ? &s_single : 0;
}

const Texture* trappedChestModelTexture(bool dbl) {
    static Texture tex[2];
    static int state[2] = { 0, 0 };
    static const char* const PATH[2] = { "data/images/item/chest/trapped.png", "data/images/item/chest/double_trapped.png" };
    if (state[dbl] == 0)
        state[dbl] = (textureLoad16(assetPath(PATH[dbl]), &tex[dbl], TEX_FMT_5551) ||
                      textureLoad16(PATH[dbl], &tex[dbl], TEX_FMT_5551)) ? 1 : -1;
    return state[dbl] > 0 ? &tex[dbl] : 0;
}

static Texture s_ender;
static int s_enderState = 0;
const Texture* enderChestModelTexture() {
    if (s_enderState == 0)
        s_enderState = (textureLoad16(assetPath("data/images/item/chest/ender.png"), &s_ender, TEX_FMT_5551) ||
                        textureLoad16("data/images/item/chest/ender.png", &s_ender, TEX_FMT_5551)) ? 1 : -1;
    return s_enderState > 0 ? &s_ender : 0;
}

static const float S = 1.0f / 16.0f;

enum { CP_LID, CP_LOCK, CP_BODY, CP_COUNT };
static MobVertex s_parts[2][CP_COUNT][36] __attribute__((aligned(64)));
static bool s_partsBuilt = false;

static void buildParts() {
    if (s_partsBuilt) return;
    for (int d = 0; d < 2; d++) {
        const float W  = d ? 30.0f : 14.0f;
        const int   Wi = d ? 30    : 14;
        const float tw = d ? 128.0f : 64.0f, th = 64.0f;

        mobBuildBox(s_parts[d][CP_LID],   0*S, -5*S, -14*S,  W*S,  0*S,   0*S, 0,  0, Wi,  5, 14, false, 0.0f, tw, th);
        mobBuildBox(s_parts[d][CP_LOCK], -1*S, -2*S, -15*S,  1*S,  2*S, -14*S, 0,  0,  2,  4,  1, false, 0.0f, tw, th);
        mobBuildBox(s_parts[d][CP_BODY],  0*S,  0*S,   0*S,  W*S, 10*S,  14*S, 0, 19, Wi, 10, 14, false, 0.0f, tw, th);
    }
    dcacheFlush(s_parts, sizeof(s_parts));
    s_partsBuilt = true;
}

static void drawPart(const MobVertex* mesh, float px, float py, float pz, float xRot,
                     unsigned int col) {
    g_renderer.MatrixPush();
    RenderVec3 to = { px, py, pz };
    g_renderer.MatrixTranslateV(&to);
    if (xRot != 0.0f) g_renderer.MatrixRotateX(xRot);

    mobDrawPartLit(mesh, col);
    g_renderer.MatrixPop();
}

int chestBuildHeldMesh(ChunkVertex* out) {
    MobVertex box[108];

    mobBuildBox(box +  0,  1*S, 2*S,  1*S, 15*S,  7*S, 15*S,  0,  0, 14,  5, 14, false, 0.0f, 64.0f, 64.0f);
    mobBuildBox(box + 36,  7*S, 5*S,  0*S,  9*S,  9*S,  1*S,  0,  0,  2,  4,  1, false, 0.0f, 64.0f, 64.0f);
    mobBuildBox(box + 72,  1*S, 6*S,  1*S, 15*S, 16*S, 15*S,  0, 19, 14, 10, 14, false, 0.0f, 64.0f, 64.0f);

    mobBoxToColoured((SkinVertex*)out, box, 108, 0xFFFFFFFFu);
    SkinVertex* v = (SkinVertex*)out;
    for (int i = 0; i < 108; i++) {
        v[i].y = 1.0f - v[i].y;
        v[i].z = 1.0f - v[i].z;

        v[i].y += 150.0f;
    }
    return 108;
}

static void renderChestModel(const Texture* tex, int x, int y, int z, int face, float open,
                             bool dbl, float modelOffsetX, unsigned int col) {
    const float xo = dbl ? -7.0f : 1.0f;
    buildParts();
    const MobVertex (*part)[36] = s_parts[dbl ? 1 : 0];

    float t = 1.0f - open;
    float xRot = -(1.0f - t * t * t) * (3.14159265f / 2.0f);

    int data = faceFromMcpe(face);
    float rot = (data == F_FORWARD) ? 0.0f
              : (data == F_LEFT)    ? 90.0f
              : (data == F_BACK)    ? 180.0f
              : 270.0f;

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();

    RenderVec3 tr = { x - g_relBaseX, y + 1.0f - g_relBaseY, z + 1.0f - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    RenderVec3 flip = { 1.0f, -1.0f, -1.0f };
    g_renderer.MatrixScaleV(&flip);
    RenderVec3 c1 = { 0.5f, 0.5f, 0.5f };
    g_renderer.MatrixTranslateV(&c1);
    g_renderer.MatrixRotateY(rot * 3.14159265f / 180.0f);
    RenderVec3 c2 = { -0.5f, -0.5f, -0.5f };
    g_renderer.MatrixTranslateV(&c2);

    if (dbl) {

        float sign = (data == F_BACK || data == F_RIGHT) ? -1.0f : 1.0f;
        RenderVec3 off = { modelOffsetX * sign, 0.0f, 0.0f };
        g_renderer.MatrixTranslateV(&off);
    }

    g_renderer.StateSetFaceCull(false);
    textureBind(tex);

    drawPart(part[CP_BODY], xo*S, 6*S,  1*S, 0.0f, col);
    drawPart(part[CP_LID],  xo*S, 7*S, 15*S, xRot, col);
    drawPart(part[CP_LOCK],  8*S, 7*S, 15*S, xRot, col);

    g_renderer.StateSetColour(0xFFFFFFFFu);

    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}

void renderChestTile(ChestTileEntity* chest, float a) {
    ensureAssets();
    if (!s_singleOk) return;

    chest->resolvePendingPair();

    const bool dbl = (chest->pair != 0);
    if (dbl && !chest->isMaster()) return;
    if (dbl && !s_doubleOk) return;

    const unsigned int col = tileEntityLightColor(chest->level, chest->x, chest->y, chest->z);
    const float open = chest->oOpenness + (chest->openness - chest->oOpenness) * a;
    const Texture* tex = dbl ? &s_double : &s_single;
    if (chest->getTile() == BLOCK_TRAPPED_CHEST)
        if (const Texture* t = trappedChestModelTexture(dbl)) tex = t;
    renderChestModel(tex, chest->x, chest->y, chest->z, chest->getData(), open,
                     dbl, dbl ? chest->getModelOffsetX() : 0.0f, col);
}

void renderEnderChestTile(EnderChestTileEntity* chest, float a) {
    const Texture* tex = enderChestModelTexture();
    if (!tex) return;
    const unsigned int col = tileEntityLightColor(chest->level, chest->x, chest->y, chest->z);
    const float open = chest->oOpenness + (chest->openness - chest->oOpenness) * a;
    renderChestModel(tex, chest->x, chest->y, chest->z, chest->getData(), open, false, 0.0f, col);
}
