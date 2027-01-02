
#include "world/level/local_players.h"
#include "util/endian.h"
#include "render/render_manager.h"
#include "item_hand.h"
#include "platform/dcache.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include <math.h>
#include "world/level/chunk/chunk.h"
#include "world/level/world.h"
#include "client/player/player.h"
#include "client/player/player_state.h"
#include "world/item/item.h"
#include "world/item/bow_item.h"
#include "client/gui/hud.h"
#include "client/gui/screens/menu.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include <string.h>
#include "gpu/texture.h"
#include "client/renderer/item_model.h"
#include "client/renderer/entity/mob_model.h"
#include "gpu/item_icons.h"
#include "gpu/spawn_egg_colors.h"
#include "client/renderer/item_anim_icon.h"
#include "client/skin/skin_pack.h"
#include "client/renderer/entity/player_model.h"
#include "client/renderer/minimap.h"
#include "world/item/map_item.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "platform/path.h"

extern World g_world;
extern bool g_worldBuilt;
extern bool g_haveTerrain;
extern int g_noMipmap;
extern Texture g_terrain;
extern Texture g_guiBlocks;
extern bool g_haveGuiBlocks;

extern int   g_viewBobbing;

static const float PIF     = 3.14159265f;
static const float DEG2RAD = PIF / 180.0f;

bool  g_swinging    = false;
int   g_swingTime   = 0;
float g_attackAnim  = 0.0f;
float g_oAttackAnim = 0.0f;
PLAYER_STATE(g_swinging) PLAYER_STATE(g_swingTime) PLAYER_STATE(g_attackAnim) PLAYER_STATE(g_oAttackAnim)

static float s_equipHeight = 0.0f;
PLAYER_STATE(s_equipHeight)
static float s_oEquipHeight = 0.0f;
PLAYER_STATE(s_oEquipHeight)
static short s_equippedId = -1;
PLAYER_STATE(s_equippedId)
static short s_equippedData = -1;
PLAYER_STATE(s_equippedData)
static int   s_equippedColor = -1;
PLAYER_STATE(s_equippedColor)
static bool  s_equippedFoil = false;
PLAYER_STATE(s_equippedFoil)
static int s_equipSnapSlot = -999;
PLAYER_STATE(s_equipSnapSlot)

void playerSwing(void) {

    if (!g_swinging || g_swingTime >= 3 || g_swingTime < 0) {
        g_swingTime = -1;
        g_swinging  = true;
        if (g_level.player) g_level.player->swingOdd = !g_level.player->swingOdd;
    }
}

void itemHandTick(void) {

    g_oAttackAnim = g_attackAnim;
    if (g_swinging) {
        if (++g_swingTime >= SWING_DURATION) { g_swingTime = 0; g_swinging = false; }
    } else {
        g_swingTime = 0;
    }
    g_attackAnim = (float)g_swingTime / SWING_DURATION;
    if (LocalPlayer* p = g_level.player) { p->attackAnim = g_attackAnim; p->oAttackAnim = g_oAttackAnim; }

    s_oEquipHeight = s_equipHeight;

    short id = 0;
    short data = 0;
    int color = -1;
    bool foil = false;

    ItemInstance* held = g_level.player->inventory->getSelected();
    if (held) {
        id    = held->id;
        data  = held->data;
        color = held->customColor;
        foil  = held->isFoil();
    }

    int& s_equippedSlot = s_equipSnapSlot;
    int slot = g_level.player->inventory->selected;

    Item* itemCls = (id > 0 && id < 4096) ? Item::items[id] : 0;
    const bool dataIsDurability = itemCls && itemCls->maxDamage > 0;
    const bool sameData = (dataIsDurability || (data == s_equippedData)) && color == s_equippedColor &&
                          foil == s_equippedFoil;

    bool matches = (id == s_equippedId) && sameData && (slot == s_equippedSlot || id == 0);
    float tHeight = matches ? 1.0f : 0.0f;
    float dd = tHeight - s_equipHeight;
    float max_dd = 0.4f;
    if (dd < -max_dd) dd = -max_dd;
    if (dd > max_dd) dd = max_dd;
    s_equipHeight += dd;

    if (matches) {
        s_equippedData = data;
    } else if (s_equipHeight < 0.1f) {
        s_equippedSlot = slot;
        s_equippedId = id;
        s_equippedData = data;
        s_equippedColor = color;
        s_equippedFoil = foil;
    }
}

void itemHandItemUsed(void) {
    s_equipHeight = 0.0f;
}

void itemHandSnapEquip(void) {
    ItemInstance* held = g_level.player ? g_level.player->inventory->getSelected() : 0;
    s_equippedId   = held ? held->id : 0;
    s_equippedData = held ? held->data : 0;
    s_equippedColor = held ? held->customColor : -1;
    s_equippedFoil = held ? held->isFoil() : false;
    s_equipHeight = s_oEquipHeight = 1.0f;
    s_equipSnapSlot = g_level.player ? g_level.player->inventory->selected : -999;
}

static float getAttackAnim(float a) {
    float diff = g_attackAnim - g_oAttackAnim;
    if (diff < 0.0f) diff += 1.0f;
    return g_oAttackAnim + diff * a;
}

int emitRedstone(const World* w, int gx, int y, int gz, unsigned char id, unsigned char data,
                 ChunkVertex* out, int n, unsigned int bright);
int redstoneEmitPistonBase(const World* w, int x, int y, int z, unsigned char id, unsigned char data,
                           bool forceExtended, ChunkVertex* out, int n, unsigned int br);

static bool isFlat2DItem(short id) {
    if (id >= 256) return true;
    if (id <= 0)   return true;
    return !tileCanRenderAsBlock(Tile::tiles[id]->shape);
}

void loadCharIfNeeded(void) { skinTexture(); }

bool  g_rodTipValid = false;
float g_rodTipEye[3];

float handFov() { return g_renderer.ViewAspect() > 2.5f ? 70.0f * 0.7f : 70.0f; }
PLAYER_STATE(g_rodTipValid) PLAYER_STATE(g_rodTipEye)

static void handEyeToWorld(float camPitch, float camYaw, float out[16]) {
    const float cp = cosf(camPitch * DEG2RAD), sp = sinf(camPitch * DEG2RAD);
    const float cy = cosf(camYaw   * DEG2RAD), sy = sinf(camYaw   * DEG2RAD);
    const float fx = -cp * sy, fy = sp, fz = cp * cy;
    const float sx = -cy,      sy_ = 0.0f, sz = -sy;
    const float ux = sy * sp,  uy = cp,    uz = -cy * sp;
    const float m[16] = {
        sx,  sy_, sz,  0.0f,
        ux,  uy,  uz,  0.0f,
       -fx, -fy, -fz,  0.0f,
        0.0f, 0.0f, 0.0f, 1.0f,
    };
    for (int i = 0; i < 16; i++) out[i] = m[i];
}

struct ItemShadeOff {
    ItemShadeOff()  { meshUseFaceShade(false); }
    ~ItemShadeOff() { meshUseFaceShade(true); }
};

int itemBuildBlockMesh(short id, unsigned char data, ChunkVertex* out) {
    ItemShadeOff noWorldShade;
    if (id == BLOCK_AIR) return 0;
    if (isCrossShaped(id))
        return emitCross(out, 0, 0, 150, 0, id, data, 0xFFFFFFFFu, false);
    if (isSlab(id))
        return emitSlab(&g_world, 0, 150, 0, id, data, out, 0);
    if (isStairs(id))
        return emitStairs(&g_world, 0, 150, 0, id, 3 , out, 0);
    if (isPane(id))
        return emitPane(&g_world, 0, 150, 0, id, data, out, 0);
    if (isFence(id)) {
        int n = 0;

        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           6.0f/16.0f, 0.0f, 0.0f,  10.0f/16.0f, 1.0f, 4.0f/16.0f, 0, 0, out, n);

        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           6.0f/16.0f, 0.0f, 12.0f/16.0f, 10.0f/16.0f, 1.0f, 1.0f, 0, 0, out, n);

        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           7.0f/16.0f, 13.0f/16.0f, -2.0f/16.0f, 9.0f/16.0f, 15.0f/16.0f, 18.0f/16.0f, 0, 0, out, n);

        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           7.0f/16.0f, 5.0f/16.0f, -2.0f/16.0f, 9.0f/16.0f, 7.0f/16.0f, 18.0f/16.0f, 0, 0, out, n);
        return n;
    }
    if (isWall(id)) {

        const float POST_W = 4.0f/16.0f, WALL_W = 3.0f/16.0f, WALL_H = 13.0f/16.0f;
        int n = 0;
        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           0.0f, 0.0f, 0.5f - WALL_W, 1.0f, WALL_H, 0.5f + WALL_W, 0, 0, out, n);
        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           0.5f - POST_W, 0.0f, 0.5f - POST_W, 0.5f + POST_W, 1.0f, 0.5f + POST_W, 0, 0, out, n);
        return n;
    }

    if (id == BLOCK_BUTTON_STONE || id == BLOCK_BUTTON_WOOD)
        return emitPartialBox(&g_world, 0, 150, 0, id, data,
                              0.5f - 3/16.0f, 0.5f - 2/16.0f, 0.5f - 2/16.0f,
                              0.5f + 3/16.0f, 0.5f + 2/16.0f, 0.5f + 2/16.0f, 0, 0, out, 0);
    if (id == BLOCK_HOPPER)
        return emitRedstone(&g_world, 0, 150, 0, BLOCK_HOPPER, 0, out, 0, 0xFFFFFFFFu);
    if (id == BLOCK_BEACON)
        return emitRedstone(&g_world, 0, 150, 0, BLOCK_BEACON, 0, out, 0, 0xFFFFFFFFu);
    if (id == BLOCK_DAYLIGHT_SENSOR)
        return emitPartialBox(&g_world, 0, 150, 0, id, data, 0.0f, 0.0f, 0.0f, 1.0f, 6/16.0f, 1.0f, 0, 0, out, 0);
    if (isPressurePlate((unsigned char)id))
        return emitPartialBox(&g_world, 0, 150, 0, id, data,
                              0.0f, 0.5f - 2/16.0f, 0.0f, 1.0f, 0.5f + 2/16.0f, 1.0f, 0, 0, out, 0);

    if (id == BLOCK_PISTON || id == BLOCK_PISTON_STICKY)
        return redstoneEmitPistonBase(&g_world, 0, 150, 0, (unsigned char)id, 1, false, out, 0, 0xFFFFFFFFu);
    if (isTrapdoor(id))
        return emitPartialBox(&g_world, 0, 150, 0, id, data,
                              0.0f, (8.0f - 1.5f)/16.0f, 0.0f, 1.0f, (8.0f + 1.5f)/16.0f, 1.0f, 0, 0, out, 0);
    if (isFenceGate(id)) {

        const float w = 1.0f / 16.0f;
        int n = 0;
        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           0.5f - w, 0.3f, 0.0f,         0.5f + w, 1.0f,     w * 2.0f, 0, 0, out, n);
        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           0.5f - w, 0.3f, 1.0f - w * 2, 0.5f + w, 1.0f,     1.0f,     0, 0, out, n);
        n = emitPartialBox(&g_world, 0, 150, 0, id, data,
                           0.5f - w, 0.5f, 0.0f,         0.5f + w, 1.0f - w, 1.0f,     0, 0, out, n);
        return n;
    }

    if (id == BLOCK_CHEST || id == BLOCK_TRAPPED_CHEST || id == BLOCK_ENDER_CHEST) return chestBuildHeldMesh(out);
    if (id == BLOCK_ENCHANTMENT_TABLE) return emitEnchantTable(&g_world, 0, 150, 0, (unsigned char)id, data, out, 0, false);
    if (id == BLOCK_ANVIL) return emitAnvil(&g_world, 0, 150, 0, (unsigned char)id, data, out, 0, false);
    if (id == BLOCK_END_PORTAL_FRAME) return emitPortalFrame(&g_world, 0, 150, 0, (unsigned char)id, data, out, 0, false);
    if (id == BLOCK_DRAGON_EGG) return emitEgg(&g_world, 0, 150, 0, (unsigned char)id, data, out, 0);

    float ix = (id == BLOCK_CACTUS) ? 0.0625f : 0.0f;
    float iz = (id == BLOCK_CACTUS) ? 0.0625f : 0.0f;

    float th = (id == BLOCK_TOPSNOW)  ? 0.125f
             : (isCarpet(id))         ? 0.0625f
             : (id == BLOCK_FARMLAND) ? 0.9375f
             : 1.0f;
    return emitPartialBox(&g_world, 0, 150, 0, id, data,
                          ix, 0.0f, iz, 1.0f - ix, th, 1.0f - iz,
                          0, 0, out, 0);
}

static bool isTransparent(const Texture* tex, int tx, int ty) {
    if (!tex || !tex->data) return true;
    if (tx < 0 || tx >= tex->texW || ty < 0 || ty >= tex->texH) return true;

    if (tex->psm != TEX_FMT_8888) {
        unsigned short px = ((const unsigned short*)tex->data)[ty * tex->texW + tx];
        if (tex->psm == TEX_FMT_4444) return (px >> 12) < 8;
        if (tex->psm == TEX_FMT_5551) return (px & 0x8000u) == 0;
        return false;
    }

    const unsigned int* pixels = (const unsigned int*)tex->data;
    if (tex->swizzled) {
        int wBlocks = tex->texW / 4;
        int blockIdx = (ty / 8) * wBlocks + (tx / 4);
        return (leTexel(pixels[blockIdx * 32 + (ty % 8) * 4 + (tx % 4)]) >> 24) < 128;
    }
    return (leTexel(pixels[ty * tex->texW + tx]) >> 24) < 128;
}

int bowStageIcon(float ticks) {
    const float MAX = 20.0f;
    if (ticks >= MAX - 2.0f)          return II_BOW_PULL_2;
    if (ticks > (2.0f * MAX) / 3.0f)  return II_BOW_PULL_1;
    if (ticks > 0.0f)                 return II_BOW_PULL_0;
    return -1;
}

int itemBuildFlatMesh(short id, short data, ChunkVertex* out, int bowStage, int cap, int color) {
    if (id == BLOCK_AIR) return 0;

    float tex_w, tex_h;
    float sx, sy;
    unsigned int tileTint = 0xFFFFFFFFu;

    int animX, animY;
    const Texture* animTex = itemAnimIcon(id, bowStage >= 0 ? bowStage : 0, &animX, &animY);
    if (animTex) {
        sx = (float)animX; sy = (float)animY;
        tex_w = (float)animTex->texW; tex_h = (float)animTex->texH;
    } else if (id >= 256) {

        int icon = itemFlatIcon(id, data);
        if (bowStage >= 0) icon = bowStage;
        if (icon < 0) return 0;
        flatIconCell(icon, &sx, &sy);
        tex_w = 512.0f; tex_h = 512.0f;
    } else {
        int i = getGuiBlockIcon(id, data);
        if (i >= 128) {
            int iconIdx = i - 128;
            flatIconCell(iconIdx, &sx, &sy);
            tex_w = 512.0f; tex_h = 512.0f;
        } else {
            int col, row; unsigned int t;
            tileForBlock(id, data, 0, &col, &row, &t);
            sx = col * 16.0f;
            sy = row * 16.0f;
            tex_w = 256.0f; tex_h = 256.0f;

            tileTint = t;
        }
    }

    const float z0 = 0.0f, z1 = -1.0f/16.0f;
    const float T  = 1.0f/16.0f;

    const unsigned int colFB = eggMul(0xFFFFFFFFu, tileTint);
    const unsigned int colLR = colFB;
    const unsigned int colTB = colFB;

    const Texture* texPtr = animTex ? animTex : itemFlatTexture(id, data);
    const int basex = (int)sx, basey = (int)sy;

    ItemLayers layers;
    const bool layered = (id >= 256) && bowStage < 0 && !animTex && itemLayers(id, data, &layers, color);
    int lx[2] = { 0, 0 }, ly[2] = { 0, 0 };
    if (layered) {
        for (int k = 0; k < 2; k++) {
            float fx, fy; flatIconCell(layers.icon[k], &fx, &fy);
            lx[k] = (int)fx; ly[k] = (int)fy;
        }
    }

    #define LOCAL_SOLID(u, v) \
        (((u) >= 0 && (u) < 16 && (v) >= 0 && (v) < 16) && \
         (layered ? (!isTransparent(texPtr, lx[0] + (u), ly[0] + (v)) || \
                     !isTransparent(texPtr, lx[1] + (u), ly[1] + (v))) \
                  : !isTransparent(texPtr, basex + (u), basey + (v))))

    int n = 0;
    #define FACE(c, ax,ay,az, bx,by,bz, cx,cy,cz, dx,dy,dz)   \
        do { if (n + 6 > cap) return n;                        \
             out[n++] = {uu, vv, c, ax, ay, az};               \
             out[n++] = {uu, vv, c, bx, by, bz};               \
             out[n++] = {uu, vv, c, cx, cy, cz};               \
             out[n++] = {uu, vv, c, cx, cy, cz};               \
             out[n++] = {uu, vv, c, dx, dy, dz};               \
             out[n++] = {uu, vv, c, ax, ay, az}; } while (0)

    for (int y = 0; y < 16; y++) {
        for (int x = 0; x < 16; x++) {

            const int u = 15 - x, v = 15 - y;
            if (!LOCAL_SOLID(u, v)) continue;

            int tx = basex + u, ty = basey + v;
            unsigned int ec = 0xFFFFFFFFu;
            if (layered) {
                const int top = !isTransparent(texPtr, lx[1] + u, ly[1] + v) ? 1 : 0;
                tx = lx[top] + u; ty = ly[top] + v;
                ec = layers.abgr[top];
            }
            const float uu = (tx + 0.5f) / tex_w;
            const float vv = (ty + 0.5f) / tex_h;

            const float x0 = x * T,       x1 = x0 + T;
            const float y0 = y * T,       y1 = y0 + T;

            unsigned int cFB = colFB, cLR = colLR, cTB = colTB;
            if (layered) { cFB = eggMul(colFB, ec); cLR = eggMul(colLR, ec); cTB = eggMul(colTB, ec); }

            FACE(cFB, x0,y0,z0,  x1,y0,z0,  x1,y1,z0,  x0,y1,z0);
            FACE(cFB, x0,y1,z1,  x1,y1,z1,  x1,y0,z1,  x0,y0,z1);

            if (!LOCAL_SOLID(u + 1, v))
                FACE(cLR, x0,y0,z1,  x0,y0,z0,  x0,y1,z0,  x0,y1,z1);
            if (!LOCAL_SOLID(u - 1, v))
                FACE(cLR, x1,y1,z1,  x1,y1,z0,  x1,y0,z0,  x1,y0,z1);
            if (!LOCAL_SOLID(u, v + 1))
                FACE(cTB, x1,y0,z0,  x0,y0,z0,  x0,y0,z1,  x1,y0,z1);
            if (!LOCAL_SOLID(u, v - 1))
                FACE(cTB, x0,y1,z0,  x1,y1,z0,  x1,y1,z1,  x0,y1,z1);
        }
    }
    #undef LOCAL_SOLID
    #undef FACE

    return n;
}

const Texture* itemFlatTexture(short id, short data) {
    int ax, ay;
    const Texture* anim = itemAnimIcon(id, 0, &ax, &ay);
    if (anim) return anim;
    if (id >= 256) return g_haveGuiBlocks ? &g_guiBlocks : 0;
    int i = getGuiBlockIcon(id, data);
    if (i >= 128) return g_haveGuiBlocks ? &g_guiBlocks : 0;
    return g_haveTerrain ? &g_terrain : 0;
}

const Texture* itemFlatIconUV(short id, short data,
                            float* u0, float* v0, float* u1, float* v1,
                            unsigned int* tint) {
    if (tint) *tint = 0xFFFFFFFFu;

    {
        int ax, ay;
        const Texture* anim = itemAnimIcon(id, 0, &ax, &ay);
        if (anim) {
            *u0 = (ax + 0.5f)  / (float)anim->texW;
            *v0 = (ay + 0.5f)  / (float)anim->texH;
            *u1 = (ax + 15.5f) / (float)anim->texW;
            *v1 = (ay + 15.5f) / (float)anim->texH;
            return anim;
        }
    }
    if (id >= 256) {
        if (!g_haveGuiBlocks) return 0;
        int icon = itemFlatIcon(id, data);
        if (icon < 0) return 0;
        float sx, sy; flatIconCell(icon, &sx, &sy);

        *u0 = (sx + 0.5f) / 512.0f; *v0 = (sy + 0.5f) / 512.0f;
        *u1 = (sx + 15.5f) / 512.0f; *v1 = (sy + 15.5f) / 512.0f;
        return &g_guiBlocks;
    }
    int i = getGuiBlockIcon(id, data);
    if (i >= 128) {
        if (!g_haveGuiBlocks) return 0;
        int iconIdx = i - 128;
        float sx, sy; flatIconCell(iconIdx, &sx, &sy);
        *u0 = (sx + 0.5f) / 512.0f; *v0 = (sy + 0.5f) / 512.0f;
        *u1 = (sx + 15.5f) / 512.0f; *v1 = (sy + 15.5f) / 512.0f;
        return &g_guiBlocks;
    }
    if (!g_haveTerrain) return 0;

    int col, row; unsigned int t;
    tileForBlock(id, data, 0, &col, &row, &t);
    if (tint) *tint = t;

    *u0 = (col * 16.0f + 0.5f) / 256.0f;  *v0 = (row * 16.0f + 0.5f) / 256.0f;
    *u1 = (col * 16.0f + 15.5f) / 256.0f; *v1 = (row * 16.0f + 15.5f) / 256.0f;
    return &g_terrain;
}

bool itemIsFlat2D(short id) { return isFlat2DItem(id); }

static MobVertex s_armMeshBase[36];
static bool      s_armBuilt = false;

static MobVertex s_armMesh64[36], s_sleeveMesh64[36];

static MobVertex s_armSlim[36], s_sleeveSlim[36];
static void buildArm(void) {
    if (s_armBuilt) return;
    const float P = 1.0f / 16.0f, g = 0.25f * P;
    mobBuildBox(s_armMeshBase, -3*P, -2*P, -2*P, 1*P, 10*P, 2*P, 40, 16, 4, 12, 4,
                false, 0.0f, 64.0f, 32.0f, true);
    mobBuildBox(s_armMesh64, -3*P, -2*P, -2*P, 1*P, 10*P, 2*P, 40, 16, 4, 12, 4,
                false, 0.0f, 64.0f, 64.0f, true);
    mobBuildBox(s_sleeveMesh64, -3*P - g, -2*P - g, -2*P - g, 1*P + g, 10*P + g, 2*P + g,
                40, 32, 4, 12, 4, false, 0.0f, 64.0f, 64.0f, true);
    const float o = 0.5f * P;
    mobBuildBox(s_armSlim, -2*P, -2*P + o, -2*P, 1*P, 10*P + o, 2*P, 40, 16, 3, 12, 4,
                false, 0.0f, 64.0f, 64.0f, true);
    mobBuildBox(s_sleeveSlim, -2*P - g, -2*P + o - g, -2*P - g, 1*P + g, 10*P + o + g, 2*P + g,
                40, 32, 3, 12, 4, false, 0.0f, 64.0f, 64.0f, true);
    dcacheFlush(s_armSlim, sizeof(s_armSlim));
    dcacheFlush(s_sleeveSlim, sizeof(s_sleeveSlim));
    dcacheFlush(s_armMeshBase, sizeof(s_armMeshBase));
    dcacheFlush(s_armMesh64, sizeof(s_armMesh64));
    dcacheFlush(s_sleeveMesh64, sizeof(s_sleeveMesh64));
    s_armBuilt = true;
}

static void drawArm0(unsigned int brCol, const float* handToWorld) {
    Texture* skin = skinTexture();
    if (!skin) return;
    textureBind(skin);

    if (!(skinAnim() & (1u << SKIN_ANIM_DISABLE_ARM0))) {
        g_renderer.StateSetTextureWrap(false);
        if (skin->realW == 64 && skin->realH == 64 && (skinAnim() & (1u << SKIN_ANIM_SLIM))) {
            mobDrawPartLit(s_armSlim, brCol, handToWorld);
            mobDrawPartLit(s_sleeveSlim, brCol, handToWorld);
        } else if (skin->realW == 64 && skin->realH == 64) {
            mobDrawPartLit(s_armMesh64, brCol, handToWorld);
            mobDrawPartLit(s_sleeveMesh64, brCol, handToWorld);
        } else {
            mobDrawPartLit(s_armMeshBase, brCol, handToWorld);
        }

        g_renderer.MatrixPush();
        RenderVec3 px = { 1.0f/16.0f, 1.0f/16.0f, 1.0f/16.0f };
        g_renderer.MatrixScaleV(&px);
        playerModelDrawSkinBoxes(2 , brCol, handToWorld);
        g_renderer.MatrixPop();
        g_renderer.StateSetTextureWrap(true);
    }
    g_renderer.StateSetColour(0xFFFFFFFFu);
}

static unsigned int litForNormal(const float n[3], unsigned int brCol, const float* handToWorld) {
    RenderMatrix m;
    g_renderer.MatrixGet(m.m);
    float c[16];
    const float* b = (const float*)&m;
    for (int i = 0; i < 16; i++) c[i] = b[i];
    if (handToWorld) {
        const float* a = handToWorld;
        for (int col = 0; col < 3; col++)
            for (int row = 0; row < 3; row++)
                c[col * 4 + row] = a[row] * b[col * 4]
                                 + a[4 + row] * b[col * 4 + 1]
                                 + a[8 + row] * b[col * 4 + 2];
    }
    return mobDirLitColor(c, n, brCol);
}

static Minimap* s_minimap = 0;
static Texture  s_mapBg;
static bool     s_mapBgTried = false, s_mapBgOk = false;

void itemHandLoadMapAssets(void) {
    if (!s_minimap) s_minimap = new Minimap(true);
    if (!s_mapBgTried) {
        s_mapBgTried = true;

        s_mapBgOk = textureLoad(assetPath("data/images/misc/mapbg.png"), &s_mapBg)
                 || textureLoad("data/images/misc/mapbg.png", &s_mapBg);
    }
    Minimap::loadAssets();
}

const Texture* itemHandMapBg(void) { return s_mapBgOk ? &s_mapBg : 0; }

static void drawHeldMap(float a, float h, float xr, ItemInstance* item,
                        unsigned int brCol, const float* handToWorld) {
    static const float PI = PIF;
    itemHandLoadMapAssets();

    Player* player = g_level.player;
    g_renderer.MatrixPush();
    float d = 0.8f;
    {
        float swing = getAttackAnim(a);
        float swing1 = sinf(swing * PI);
        float swing2 = sinf(sqrtf(swing) * PI);
        RenderVec3 t = { -swing2 * 0.4f, sinf(sqrtf(swing) * PI * 2) * 0.2f, -swing1 * 0.2f };
        g_renderer.MatrixTranslateV(&t);
    }

    float tilt = 1 - xr / 45.0f + 0.1f;
    if (tilt < 0) tilt = 0;
    if (tilt > 1) tilt = 1;
    tilt = -cosf(tilt * PI) * 0.5f + 0.5f;

    RenderVec3 t0 = { 0.0f, 0.0f * d - (1 - h) * 1.2f - tilt * 0.5f + 0.04f, -0.9f * d };
    g_renderer.MatrixTranslateV(&t0);

    g_renderer.MatrixRotateY(90 * DEG2RAD);
    g_renderer.MatrixRotateZ((tilt) * -85 * DEG2RAD);

    for (int i = 0; i < 2; i++) {
        int flip = i * 2 - 1;
        g_renderer.MatrixPush();

        RenderVec3 th = { -0.0f, -0.6f, 1.1f * flip };
        g_renderer.MatrixTranslateV(&th);
        g_renderer.MatrixRotateX((float)(-45 * flip) * DEG2RAD);
        g_renderer.MatrixRotateZ(-90 * DEG2RAD);
        g_renderer.MatrixRotateZ(59 * DEG2RAD);
        g_renderer.MatrixRotateY((float)(-65 * flip) * DEG2RAD);

        RenderVec3 pivot = { -5.0f / 16.0f, 2.0f / 16.0f, 0.0f };
        g_renderer.MatrixTranslateV(&pivot);
        g_renderer.MatrixRotateZ(0.1f);

        drawArm0(brCol, handToWorld);

        g_renderer.MatrixPop();
    }

    {
        float swing = getAttackAnim(a);
        float swing3 = sinf(swing * swing * PI);
        float swing2 = sinf(sqrtf(swing) * PI);
        g_renderer.MatrixRotateY(-swing3 * 20 * DEG2RAD);
        g_renderer.MatrixRotateZ(-swing2 * 20 * DEG2RAD);
        g_renderer.MatrixRotateX(-swing2 * 80 * DEG2RAD);
    }

    float ss = 0.38f;
    RenderVec3 s0 = { ss, ss, ss };
    g_renderer.MatrixScaleV(&s0);

    g_renderer.MatrixRotateY(90 * DEG2RAD);
    g_renderer.MatrixRotateZ(180 * DEG2RAD);

    RenderVec3 t1 = { -1, -1, +0 };
    g_renderer.MatrixTranslateV(&t1);

    float s = 2 / 128.0f;
    RenderVec3 s1 = { s, s, s };
    g_renderer.MatrixScaleV(&s1);

    static const float N[3] = { 0.0f, 0.0f, -1.0f };
    unsigned int col = litForNormal(N, brCol, handToWorld);

    g_renderer.StateSetDepthWrite(false);

    if (s_mapBgOk) {
        textureBind(&s_mapBg);
        struct V { float u, v; unsigned int c; float x, y, z; };
        const float vo = 7;
        V q[6] = {
            { 0, 1, col, 0 - vo,   128 + vo, 0 }, { 1, 1, col, 128 + vo, 128 + vo, 0 },
            { 1, 0, col, 128 + vo, 0 - vo,   0 },
            { 0, 1, col, 0 - vo,   128 + vo, 0 }, { 1, 0, col, 128 + vo, 0 - vo,   0 },
            { 0, 0, col, 0 - vo,   0 - vo,   0 },
        };
        if (void* p = g_renderer.FrameCopy(q, sizeof(q)))
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, p, Renderer::VERTEX_TYPE_PCT);
    }

    MapItemSavedData* data = ((MapItem*)Item::items[ITEM_MAP])->getSavedData(item, &g_level);
    if (data) s_minimap->render(player, data, player->entityId, col);

    g_renderer.StateSetDepthWrite(true);
    g_renderer.MatrixPop();
}

void itemHandDraw(float a, float bs, float bc) {

    int id = s_equippedId;
    int data = s_equippedData;

    bool hasItem = (id != BLOCK_AIR);
    bool isFlat  = hasItem && isFlat2DItem(id);

    LocalPlayer* pl = g_level.player;
    Item* useItem   = pl->isUsingItem() ? pl->getUseItem()->getItem() : 0;
    const int useAnim = useItem ? useItem->getUseAnimation() : 0;

    const float bowPull  = (useAnim == 4)
                         ? ((BowItem*)useItem)->_getLaunchPower(pl->getUseItemDuration())
                         : 0.0f;
    const float bowTicks = (float)pl->getTicksUsingItem();

    int px = (int)g_level.player->x, py = (int)g_level.player->y, pz = (int)g_level.player->z;
    if (g_level.player->x < 0 && px != g_level.player->x) px--;
    if (g_level.player->y < 0 && py != g_level.player->y) py--;
    if (g_level.player->z < 0 && pz != g_level.player->z) pz--;

    unsigned int brCol = lightColorAt(&g_world, px, py, pz);

    static ItemModelRenderer s_model;

    const bool isMap = hasItem && id == ITEM_MAP;
    if (hasItem && !isMap) {
        int bowStage = (useAnim == 4) ? bowStageIcon(bowTicks)
                                      : itemAnimStage(id, g_level.player);

        if (!s_model.build((short)id, (short)data, bowStage, s_equippedColor, s_equippedFoil)) {
            hasItem = false;
            isFlat  = false;
        }
    }
    if (!hasItem || isMap) {
        loadCharIfNeeded();
        buildArm();
    }

    g_renderer.SetupPerspective(handFov(), 0.02f, 4.0f);

    g_rodTipValid = false;
    g_renderer.StateSetClearDepth(0);
    g_renderer.Clear(Renderer::CLEAR_DEPTH);
    g_renderer.StateSetDepthTestEnable(true);

    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);

    if (hasItem && !isFlat && !isCrossShaped(id)) {
        g_renderer.StateSetFaceCull(true);
        g_renderer.StateSetFrontFaceCCW(true);
    } else {
        g_renderer.StateSetFaceCull(false);
    }

    float swing     = getAttackAnim(a);
    if (hasItem && useAnim == 4) {
        swing = 0.0f;
    }

    const bool eating = hasItem && (useAnim == 1 || useAnim == 2);
    if (eating) swing = 0.0f;
    const float sqrtSwing = sqrtf(swing);
    const float swing1    = sinf(swing * PIF);
    const float swing2    = sinf(sqrtSwing * PIF);
    const float swing3    = sinf(swing * swing * PIF);

    const float d = 0.8f;
    const float h = s_oEquipHeight + (s_equipHeight - s_oEquipHeight) * a;

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixSetIdentity();
#if MAX_LOCAL_PLAYERS > 1
    if (g_level.localCount() > 1) {
        const float aspect = g_renderer.ViewAspect();
        const bool wide = aspect > 1.0f;

        const float in = -0.18f - 0.504f * fmaxf(0.0f, 8.0f / 9.0f - aspect);
        const RenderVec3 fudge = { wide || isMap ? 0.0f : in, wide && !isMap ? 0.08f : 0.0f, wide && isMap ? -0.3f : 0.0f };
        g_renderer.MatrixTranslateV(&fudge);
    }
#endif

    if (g_viewBobbing && !skinNoViewBob()) {
        float wda = g_level.player->walkDist - g_level.player->walkDistO;
        float b = -(g_level.player->walkDist + wda * a);
        float bobv  = g_level.player->oBob  + (g_level.player->bob  - g_level.player->oBob)  * a;
        float tiltv = g_level.player->oTilt + (g_level.player->tilt - g_level.player->oTilt) * a;
        const float sinB = sinf(b * PIF);
        RenderVec3 bob = { sinB * bobv * 0.5f, -fabsf(cosf(b * PIF) * bobv), 0.0f };
        g_renderer.MatrixTranslateV(&bob);
        g_renderer.MatrixRotateZ(sinB * bobv * 3.0f * DEG2RAD);
        g_renderer.MatrixRotateX(fabsf(cosf(b * PIF - 0.2f) * bobv) * 5.0f * DEG2RAD);

        g_renderer.MatrixRotateX(tiltv * DEG2RAD);
    }

    float camPitch = 0.0f, camYaw = 0.0f;
    {
        const Player* p = g_level.player;
        float xr  = p->xRotO + (p->xRot - p->xRotO) * a;
        float yr  = p->yRotO + (p->yRot - p->yRotO) * a;
        float xrr = p->xBobO + (p->xBob - p->xBobO) * a;
        float yrr = p->yBobO + (p->yBob - p->yBobO) * a;
        camPitch = xr; camYaw = yr;
        g_renderer.MatrixRotateX((xr - xrr) * 0.1f * DEG2RAD);
        g_renderer.MatrixRotateY((yr - yrr) * 0.1f * DEG2RAD);
    }

    float handToWorld[16];
    handEyeToWorld(camPitch, camYaw, handToWorld);

    if (isMap) {

        ItemInstance held(ITEM_MAP, 1, (short)data);

        drawHeldMap(a, h, -camPitch, &held, brCol, handToWorld);
    } else if (hasItem) {

        if (eating) {

            float t   = (float)pl->getUseItemDuration();
            float progress = 1.0f - t / (float)useItem->getMaxUseDuration();
            float is  = 1.0f - progress; is = is*is*is; is = is*is*is; is = is*is*is;
            float iss = 1.0f - is;
            RenderVec3 e0 = { 0.0f, fabsf(cosf(t / 4.0f * PIF) * 0.1f) * (progress > 0.2f ? 1.0f : 0.0f), 0.0f };
            g_renderer.MatrixTranslateV(&e0);
            RenderVec3 e1 = { iss * 0.6f, -iss * 0.5f, 0.0f };
            g_renderer.MatrixTranslateV(&e1);
            g_renderer.MatrixRotateY(iss * 90.0f * DEG2RAD);
            g_renderer.MatrixRotateX(iss * 10.0f * DEG2RAD);
            g_renderer.MatrixRotateZ(iss * 30.0f * DEG2RAD);
        } else {

            RenderVec3 sw = { -swing2 * 0.4f,
                                   sinf(sqrtSwing * PIF * 2.0f) * 0.2f,
                                  -swing1 * 0.2f };
            g_renderer.MatrixTranslateV(&sw);
        }

        RenderVec3 base = { 0.7f * d, -0.65f * d - (1.0f - h) * 0.6f, -0.9f * d };
        g_renderer.MatrixTranslateV(&base);

        g_renderer.MatrixRotateY(45.0f * DEG2RAD);
        g_renderer.MatrixRotateY(-swing3 * 20.0f * DEG2RAD);
        g_renderer.MatrixRotateZ(-swing2 * 20.0f * DEG2RAD);
        g_renderer.MatrixRotateX(-swing2 * 80.0f * DEG2RAD);

        RenderVec3 sc = { 0.4f, 0.4f, 0.4f };
        g_renderer.MatrixScaleV(&sc);

        if (useAnim == 3) {
            RenderVec3 bl = { -0.5f, 0.2f, 0.0f };
            g_renderer.MatrixTranslateV(&bl);
            g_renderer.MatrixRotateY( 30.0f * DEG2RAD);
            g_renderer.MatrixRotateX(-80.0f * DEG2RAD);
            g_renderer.MatrixRotateY( 60.0f * DEG2RAD);
        }
        if (useAnim == 4) {
            float pow = bowPull;
            float timeHeld = bowTicks;
            g_renderer.MatrixRotateZ(-18.0f * DEG2RAD);
            g_renderer.MatrixRotateY(-12.0f * DEG2RAD);
            g_renderer.MatrixRotateX( -8.0f * DEG2RAD);
            RenderVec3 b1 = { -0.9f, 0.2f, 0.0f };
            g_renderer.MatrixTranslateV(&b1);
            if (pow > 0.1f) {
                RenderVec3 jit = { 0.0f, sinf((timeHeld - 0.1f) * 1.3f) * 0.01f * (pow - 0.1f), 0.0f };
                g_renderer.MatrixTranslateV(&jit);
            }
            RenderVec3 b2 = { 0.0f, 0.0f, pow * 0.1f };
            g_renderer.MatrixTranslateV(&b2);
            g_renderer.MatrixRotateZ(-335.0f * DEG2RAD);
            g_renderer.MatrixRotateY( -50.0f * DEG2RAD);
            RenderVec3 b3 = { 0.0f, 0.5f, 0.0f };
            g_renderer.MatrixTranslateV(&b3);
            RenderVec3 ys = { 1.0f, 1.0f, 1.0f + pow * 0.2f };
            g_renderer.MatrixScaleV(&ys);
            RenderVec3 b4 = { 0.0f, -0.5f, 0.0f };
            g_renderer.MatrixTranslateV(&b4);
            g_renderer.MatrixRotateY(  50.0f * DEG2RAD);
            g_renderer.MatrixRotateZ( 335.0f * DEG2RAD);
        }

        if (Item::items[id] && Item::items[id]->isMirroredArt()) {
            g_renderer.MatrixRotateY(180.0f * DEG2RAD);
        }

        if (!isFlat) {

            RenderVec3 center = { -0.5f, -150.5f, -0.5f };
            g_renderer.MatrixTranslateV(&center);

            const bool iceBlend = (id == BLOCK_ICE);
            if (iceBlend) { g_renderer.StateSetBlendEnable(true); g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA); g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true); }
            s_model.draw(brCol, true, true, handToWorld);
            if (iceBlend) g_renderer.StateSetBlendEnable(false);
        } else {

            ItemModelRenderer::applyFlatPreTransform();

            if (id == ITEM_FISHING_ROD) {
                RenderMatrix m;
                g_renderer.MatrixGet(m.m);
                const float px = 1.5f / 16.0f, py = 14.5f / 16.0f, pz = -0.5f / 16.0f;
                g_rodTipEye[0] = m.m[0] * px + m.m[4] * py + m.m[8] * pz + m.m[12];
                g_rodTipEye[1] = m.m[1] * px + m.m[5] * py + m.m[9] * pz + m.m[13];
                g_rodTipEye[2] = m.m[2] * px + m.m[6] * py + m.m[10] * pz + m.m[14];
                g_rodTipValid = true;
            }

            g_renderer.StateSetFaceCull(true);
            g_renderer.StateSetFrontFaceCCW(true);
            s_model.draw(brCol, true, true, handToWorld);
        }
    } else if (!g_level.player->invisible) {

        RenderVec3 sw = { -swing2 * 0.3f,
                               sinf(sqrtSwing * PIF * 2.0f) * 0.4f,
                              -swing1 * 0.4f };
        g_renderer.MatrixTranslateV(&sw);

        RenderVec3 base = { 0.8f * d, -0.75f * d - (1.0f - h) * 0.6f, -0.9f * d };
        g_renderer.MatrixTranslateV(&base);

        g_renderer.MatrixRotateY(45.0f * DEG2RAD);
        g_renderer.MatrixRotateY(swing2 * 70.0f * DEG2RAD);
        g_renderer.MatrixRotateZ(-swing3 * 20.0f * DEG2RAD);

        RenderVec3 fistPos = { -1.0f, 3.6f, 3.5f };
        g_renderer.MatrixTranslateV(&fistPos);
        g_renderer.MatrixRotateZ(120.0f * DEG2RAD);
        g_renderer.MatrixRotateX(200.0f * DEG2RAD);
        g_renderer.MatrixRotateY(-135.0f * DEG2RAD);
        float armScale = 1.5f / 24.0f * 16.0f;
        RenderVec3 scArm = { armScale, armScale, armScale };
        g_renderer.MatrixScaleV(&scArm);
        RenderVec3 armOff = { 5.6f, 0.0f, 0.0f };
        g_renderer.MatrixTranslateV(&armOff);

        RenderVec3 armPivot = { -5.0f/16.0f, 2.0f/16.0f, 0.0f };
        g_renderer.MatrixTranslateV(&armPivot);

        drawArm0(brCol, handToWorld);
    }

    g_renderer.StateSetFaceCull(true);
}
