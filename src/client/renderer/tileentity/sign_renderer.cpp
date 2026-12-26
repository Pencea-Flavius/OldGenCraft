
#include "render/render_manager.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/level/near_patch_cut.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/world.h"

extern World g_world;
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "gpu/texture.h"
#include "gpu/font.h"
#include "platform/dcache.h"
#include "client/renderer/level/frustum.h"
#include <malloc.h>
#include "platform/path.h"
#include "client/player/player_state.h"
#include <cmath>
#include <cstdio>
#include <cstring>

struct PVert { float u, v; unsigned int color; float x, y, z; };

static Texture s_signTex; static bool s_signLoaded = false, s_signOk = false;

static void ensureAssets() {
    if (!s_signLoaded) {
        s_signLoaded = true;
        s_signOk = textureLoad(assetPath("data/images/item/sign.png"), &s_signTex)
                || textureLoad("data/images/item/sign.png", &s_signTex);
    }
}

Texture* signBoardTexture() {
    ensureAssets();
    return s_signOk ? &s_signTex : 0;
}

static inline int quad(PVert* m, int n, unsigned int col,
                       float ax,float ay,float az,float au,float av,
                       float bx,float by,float bz,float bu,float bv,
                       float cx,float cy,float cz,float cu,float cv,
                       float dx,float dy,float dz,float du,float dv) {
    m[n++] = (PVert){au,av,col,ax,ay,az};
    m[n++] = (PVert){bu,bv,col,bx,by,bz};
    m[n++] = (PVert){cu,cv,col,cx,cy,cz};
    m[n++] = (PVert){au,av,col,ax,ay,az};
    m[n++] = (PVert){cu,cv,col,cx,cy,cz};
    m[n++] = (PVert){du,dv,col,dx,dy,dz};
    return n;
}

static int box(PVert* m, int n, const unsigned int* col6,
               float x, float y, float z, float w, float h, float d,
               float tu, float tv) {
    const float TW = 64.0f, TH = 32.0f;
    float x0=x, x1=x+w, y0=y, y1=y+h, z0=z, z1=z+d;
    #define U(a) ((tu+(a))/TW)
    #define V(a) ((tv+(a))/TH)

    n = quad(m,n,col6[0], x0,y0,z0,U(d),V(d+h),  x1,y0,z0,U(d+w),V(d+h),  x1,y1,z0,U(d+w),V(d),  x0,y1,z0,U(d),V(d));

    n = quad(m,n,col6[1], x1,y0,z1,U(d+w+d),V(d+h), x0,y0,z1,U(d+w+d+w),V(d+h), x0,y1,z1,U(d+w+d+w),V(d), x1,y1,z1,U(d+w+d),V(d));

    n = quad(m,n,col6[2], x0,y0,z1,U(0),V(d+h), x0,y0,z0,U(d),V(d+h), x0,y1,z0,U(d),V(d), x0,y1,z1,U(0),V(d));

    n = quad(m,n,col6[3], x1,y0,z0,U(d+w),V(d+h), x1,y0,z1,U(d+w+d),V(d+h), x1,y1,z1,U(d+w+d),V(d), x1,y1,z0,U(d+w),V(d));

    n = quad(m,n,col6[4], x0,y0,z1,U(d),V(d), x1,y0,z1,U(d+w),V(d), x1,y0,z0,U(d+w),V(0), x0,y0,z0,U(d),V(0));

    n = quad(m,n,col6[5], x0,y1,z0,U(d+w),V(d), x1,y1,z0,U(d+w+w),V(d), x1,y1,z1,U(d+w+w),V(0), x0,y1,z1,U(d+w),V(0));
    #undef U
    #undef V
    return n;
}

static PVert s_model[144];

static PVert s_text[512];

unsigned int tileEntityLightColor(Level* level, int x, int y, int z) {

    return level ? lightColorAt(level->w, x, y, z, TILE_ENTITY_LIGHT_FLOOR)
                 : brightColorFloored(15, TILE_ENTITY_LIGHT_FLOOR);
}

namespace {
const int TEXT_LINE = 40;
struct SignTextEntry {
    char lines[SignTileEntity::NUM_LINES][TEXT_LINE];
    const void* font;
    PVert* verts;
    int n;
    unsigned int used, frame;
};
const int TEXT_CACHE_N = 48;
const unsigned int TEXT_CACHE_BYTES = 128 * 1024;
SignTextEntry s_textCache[TEXT_CACHE_N];
int s_textCacheN = 0;
unsigned int s_textCacheBytes = 0, s_textClock = 0;

SignTextEntry* textCacheFind(const char lines[][TEXT_LINE], const void* font) {
    for (int i = 0; i < s_textCacheN; i++)
        if (s_textCache[i].font == font && !memcmp(s_textCache[i].lines, lines, sizeof(s_textCache[i].lines))) {
            s_textCache[i].used = ++s_textClock;
            s_textCache[i].frame = g_renderer.FrameId();
            return &s_textCache[i];
        }
    return 0;
}
bool textCacheEvict() {
    int old = -1;
    for (int i = 0; i < s_textCacheN; i++)
        if (s_textCache[i].frame != g_renderer.FrameId() && (old < 0 || s_textCache[i].used < s_textCache[old].used)) old = i;
    if (old < 0) return false;
    s_textCacheBytes -= (unsigned int)s_textCache[old].n * sizeof(PVert);
    g_renderer.DeferFree(s_textCache[old].verts);
    s_textCache[old] = s_textCache[--s_textCacheN];
    return true;
}
SignTextEntry* textCacheAdd(const char lines[][TEXT_LINE], const void* font, const PVert* v, int n) {
    const unsigned int bytes = (unsigned int)n * sizeof(PVert);
    while (s_textCacheN == TEXT_CACHE_N || s_textCacheBytes + bytes > TEXT_CACHE_BYTES)
        if (!textCacheEvict()) return 0;

    const unsigned int alloc = (bytes + 63) & ~63u;
    PVert* copy = (PVert*)memalign(64, alloc);
    if (!copy) return 0;
    memcpy(copy, v, bytes);
    dcacheFlush(copy, alloc);
    SignTextEntry& e = s_textCache[s_textCacheN++];
    memcpy(e.lines, lines, sizeof(e.lines));
    e.font = font;
    e.verts = copy; e.n = n;
    e.used = ++s_textClock; e.frame = g_renderer.FrameId();
    s_textCacheBytes += bytes;
    return &e;
}
}

void signRendererFree() {
    while (s_textCacheN) g_renderer.DeferFree(s_textCache[--s_textCacheN].verts);
    s_textCacheBytes = 0;
}

void renderSign(SignTileEntity* sign, float a) {
    ensureAssets();
    if (!s_signOk) return;

    int data = sign->getData();
    bool standing = (sign->getTile() == BLOCK_SIGN);

    unsigned int col = tileEntityLightColor(sign->level, sign->x, sign->y, sign->z);

    int n = 0;
    const float size = 16.0f / 24.0f;
    float rot;
    if (standing) {
        rot = data * 360.0f / 16.0f;
    } else {

        rot = (data == 2) ? 180.0f : (data == 3) ? 0.0f : (data == 4) ? 90.0f : -90.0f;
    }

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 t = { sign->x + 0.5f - g_relBaseX, sign->y + 0.75f * size - g_relBaseY, sign->z + 0.5f - g_relBaseZ };
    g_renderer.MatrixTranslateV(&t);
    g_renderer.MatrixRotateY(-rot * 3.14159265f / 180.0f);
    if (!standing) {
        RenderVec3 off = { 0.0f, -5.0f/16.0f, -7.0f/16.0f };
        g_renderer.MatrixTranslateV(&off);
    }

    g_renderer.MatrixPush();
    RenderVec3 ms = { size/16.0f, -size/16.0f, -size/16.0f };
    g_renderer.MatrixScaleV(&ms);
    g_renderer.StateSetFaceCull(false);
    textureBind(&s_signTex);

    RenderMatrix lm;
    g_renderer.MatrixGet(lm.m);
    static const float FN[6][3] = {
        { 0,0,-1 }, { 0,0,1 }, { -1,0,0 }, { 1,0,0 }, { 0,-1,0 }, { 0,1,0 },
    };
    unsigned int col6[6];
    for (int f = 0; f < 6; f++) col6[f] = mobDirLitColor((const float*)&lm, FN[f], col);
    n = box(s_model, 0, col6, -12, -14, -1, 24, 12, 2, 0, 0);
    if (standing) n = box(s_model, n, col6, -1, -2, -1, 2, 14, 2, 0, 14);

    const Renderer::eVertexType SIGN_FMT = Renderer::VERTEX_TYPE_PCT;
    void* mv = g_renderer.FrameCopy(s_model, n * sizeof(PVert));

    float vm[16], minEdge = 0.0f, safePerEdge = 0.0f;
    mobNearMatrix(vm, &minEdge, &safePerEdge);
    if (mv && !boxPartNear(vm, s_model, n, safePerEdge)) {
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, mv, SIGN_FMT);
    } else if (mv) {
        for (int f = 0; f + 6 <= n; f += 6) {
            const int depth = boxFaceDepth(vm, s_model + f, minEdge, safePerEdge);
            PVert* cut = depth > 0 ? (PVert*)g_renderer.FrameAlloc(boxFaceVerts(depth) * (int)sizeof(PVert)) : 0;
            if (cut) {
                boxFaceEmit(cut, s_model + f, depth);
                g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, boxFaceVerts(depth), cut, SIGN_FMT);
            } else {

                g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, (PVert*)mv + f, SIGN_FMT);
            }
        }
    }
    g_renderer.MatrixPop();

    if (g_uiFont) {
        const float s = (1.0f / 60.0f) * size;
        RenderVec3 tt = { 0.0f, 0.5f * size, 0.07f * size };
        g_renderer.MatrixTranslateV(&tt);
        RenderVec3 ts = { s, -s, s };
        g_renderer.MatrixScaleV(&ts);

        char lines[SignTileEntity::NUM_LINES][TEXT_LINE];
        memset(lines, 0, sizeof(lines));
        for (int li = 0; li < SignTileEntity::NUM_LINES; li++) {
            const std::string& msg = sign->messages[li];
            if (li == sign->selectedLine) snprintf(lines[li], TEXT_LINE, "> %s <", msg.c_str());
            else { strncpy(lines[li], msg.c_str(), TEXT_LINE - 1); lines[li][TEXT_LINE - 1] = 0; }
        }

        const PVert* tv = 0;
        int tn = 0;
        if (const SignTextEntry* e = textCacheFind(lines, g_uiFont)) {
            tv = e->verts; tn = e->n;
        } else {
            const int CELL = 8;
            const float FW = (float)g_uiFont->tex.texW, FH = (float)g_uiFont->tex.texH;
            float yy = (float)(SignTileEntity::NUM_LINES * -5);
            for (int li = 0; li < SignTileEntity::NUM_LINES; li++) {
                const char* buf = lines[li];
                float cursorX = -fontTextWidth(g_uiFont, buf) / 2.0f;
                for (const unsigned char* p = (const unsigned char*)buf; *p; p++) {
                    unsigned char ch = *p;
                    int cx = (ch % 16) * CELL, cy = (ch / 16) * CELL;
                    float u0 = cx / FW, v0 = cy / FH, u1 = (cx + CELL) / FW, v1 = (cy + CELL) / FH;
                    float gx0 = cursorX, gx1 = cursorX + CELL, gy0 = yy, gy1 = yy + CELL;
                    if (tn + 6 <= (int)(sizeof(s_text)/sizeof(s_text[0]))) {
                        tn = quad(s_text, tn, 0xFF000000u,
                                  gx0,gy0,0, u0,v0,  gx1,gy0,0, u1,v0,
                                  gx1,gy1,0, u1,v1,  gx0,gy1,0, u0,v1);
                    }
                    cursorX += g_uiFont->charWidth[ch];
                }
                yy += 10.0f;
            }
            if (tn > 0) {
                const SignTextEntry* e = textCacheAdd(lines, g_uiFont, s_text, tn);
                tv = e ? e->verts : (const PVert*)g_renderer.FrameCopy(s_text, tn * sizeof(PVert));
            }
        }

        if (tn > 0 && tv) {
            g_renderer.StateSetDepthWrite(false);
            textureBind(&g_uiFont->tex);
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, tn, tv, Renderer::VERTEX_TYPE_PCT);
            g_renderer.StateSetDepthWrite(true);
        }
    }

    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}
