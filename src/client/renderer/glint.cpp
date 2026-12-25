
#include "util/endian.h"
#include "client/renderer/entity/mob_model.h"
#include "render/render_manager.h"
#include <cstdint>
#include "platform/sys.h"
#include "client/renderer/glint.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "gpu/ui_alpha.h"
#include <cmath>

static const float PI = 3.14159265f;

static Texture s_gui, s_item;
static signed char s_state = 0;
static bool ready() {
    if (s_state == 0)
        s_state = (textureLoad("data/images/misc/glint_gui.png", &s_gui) &&
                   textureLoad("data/images/misc/glint_item.png", &s_item)) ? 1 : -1;
    return s_state > 0;
}

static unsigned int nowMs() { return (unsigned int)(sysTimeUs64() / 1000ULL); }

static void bindGlint(Texture* t) {
    textureBind(t);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_REPLACE, false);
    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_LINEAR, Renderer::TEXFILTER_LINEAR);
    g_renderer.StateSetTextureWrap(false);
    g_renderer.StateSetBlendEnable(true);

    const unsigned int a = g_uiAlpha;
    g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, (a << 16) | (a << 8) | a, 0xFFFFFF);
}

static void unbindGlint() {
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST, Renderer::TEXFILTER_NEAREST);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetDepthFunc(Renderer::CMP_GEQUAL);
    g_renderer.StateSetDepthWrite(true);
}

static unsigned short s_mask[16];
static bool s_capturing = false;

void glintGuiBegin() {
    for (int i = 0; i < 16; i++) s_mask[i] = 0;
    s_capturing = ready();
}

struct MaskCell { const void* data; short sx, sy; unsigned short m[16]; };
static MaskCell s_cells[32];
static int s_cellNext = 0;

static void readCell(const Texture* t, int sx, int sy, unsigned short* m) {
    for (int y = 0; y < 16; y++) {
        const int ty = sy + y;
        unsigned short row = 0;
        if (ty >= 0 && ty < t->texH)
            for (int x = 0; x < 16; x++) {
                const int tx = sx + x;
                if (tx < 0 || tx >= t->texW) continue;
                const int i = ty * t->texW + tx;
                bool on;
                switch (t->psm) {
                    case TEX_FMT_5551: on = (((const unsigned short*)t->data)[i] & 0x8000) != 0; break;
                    case TEX_FMT_4444: on = (((const unsigned short*)t->data)[i] & 0xF000) != 0; break;
                    case TEX_FMT_5650: on = true; break;
                    default:          on = (leTexel(((const unsigned int*)t->data)[i]) >> 24) != 0; break;
                }
                if (on) row |= (unsigned short)(1u << x);
            }
        m[y] = row;
    }
}

void glintGuiCapture(const Texture* t, int sx, int sy) {
    if (!s_capturing || !t || !t->data || t->swizzled) return;
    MaskCell* c = 0;
    for (int i = 0; i < 32 && !c; i++)
        if (s_cells[i].data == t->data && s_cells[i].sx == sx && s_cells[i].sy == sy) c = &s_cells[i];
    if (!c) {
        c = &s_cells[s_cellNext];
        s_cellNext = (s_cellNext + 1) & 31;
        c->data = t->data; c->sx = (short)sx; c->sy = (short)sy;
        readCell(t, sx, sy, c->m);
    }
    for (int y = 0; y < 16; y++) s_mask[y] |= c->m[y];
}

struct GuiVert { float u, v; unsigned int c; float x, y, z; };

void glintGuiEnd(float x, float y, float w, float h) {
    if (!s_capturing) return;
    s_capturing = false;
    bool any = false;
    for (int i = 0; i < 16; i++) any |= s_mask[i] != 0;
    if (!any) return;

    static unsigned int s_full[256];
    static unsigned int s_fullFrame = 0, s_fullAlpha = 0x100;
    const unsigned int ua = g_uiAlpha;
    if (s_fullFrame != g_renderer.FrameId() || s_fullAlpha != ua) {
        s_fullFrame = g_renderer.FrameId(); s_fullAlpha = ua;

        const unsigned int* g = (const unsigned int*)s_gui.data;
        const int gw = s_gui.texW;
        const unsigned int t = nowMs();
        int ox[2];
        for (int i = 0; i < 2; i++)
            ox[i] = (int)((float)(t % (3000 + i * 1873)) / (3000.0f + i * 1873) * 256);
        for (int j = 0; j < 16; j++) {
            const int Y = j + 2, v = (Y / 4) & 63;
            for (int i = 0; i < 16; i++) {
                const int X = i + 2;
                const unsigned int a = leTexel(g[v * gw + (((ox[0] + X + Y * 4) / 4) & 63)]);
                const unsigned int b = leTexel(g[v * gw + (((ox[1] + X - Y + 1024) / 4) & 63)]);

                unsigned int out = 0xFF000000u;
                for (int sh = 0; sh < 24; sh += 8) {
                    unsigned int ca = (a >> sh) & 255, cb = (b >> sh) & 255;
                    unsigned int c = (ca + cb + ca * cb / 255) * ua / 255;
                    out |= (c > 255 ? 255 : c) << sh;
                }
                s_full[j * 16 + i] = leTexel(out);
            }
        }
    }
    unsigned int* px = (unsigned int*)g_renderer.FrameAlloc(16 * 16 * 4 + 16);
    if (!px) return;
    px = (unsigned int*)(((uintptr_t)px + 15) & ~(uintptr_t)15);
    for (int j = 0; j < 16; j++) {
        const unsigned int row = s_mask[j];
        const unsigned int* src = s_full + j * 16;
        unsigned int* dst = px + j * 16;
        for (int i = 0; i < 16; i++) dst[i] = (row >> i) & 1 ? src[i] : 0;
    }

    static Texture comp;
    comp.realW = comp.realH = comp.texW = comp.texH = 16;
    comp.data = px; comp.mipCount = 0; comp.swizzled = false; comp.vram = false;
    comp.psm = TEX_FMT_8888;
    textureBind(&comp);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_REPLACE, false);
    const int blendWas = g_renderer.StateGetBlendEnable();
    g_renderer.StateSetBlendEnable(true);

    g_renderer.StateSetBlendFunc(Renderer::BLEND_OTHER_COLOUR, Renderer::BLEND_FIX, 0, 0xFFFFFF);
    GuiVert* q = (GuiVert*)g_renderer.FrameAllocPriority(2 * sizeof(GuiVert));
    if (q) {
        q[0].u = 0;  q[0].v = 0;  q[0].c = 0xFFFFFFFFu; q[0].x = x;     q[0].y = y;     q[0].z = 0;
        q[1].u = 16; q[1].v = 16; q[1].c = 0xFFFFFFFFu; q[1].x = x + w; q[1].y = y + h; q[1].z = 0;
        g_renderer.DrawVerticesScreen(Renderer::PRIMITIVE_TYPE_SPRITES, 2, q, Renderer::VERTEX_TYPE_PCT_2D);
    }
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    if (!blendWas) g_renderer.StateSetBlendEnable(false);
}

void glintDraw3D(const ChunkVertex* src, int n, float ou, float ov) {
    if (!ready() || !src || n <= 0) return;

    const ChunkVertex* v = src;
    const int blendWas = g_renderer.StateGetBlendEnable();
    g_renderer.StateSetDepthFunc(Renderer::CMP_EQUAL);
    g_renderer.StateSetDepthWrite(false);
    bindGlint(&s_item);
    g_renderer.StateSetTextureScale(1.0f, 1.0f);
    g_renderer.StateSetTextureOffset(0.0f, 0.0f);
    g_renderer.StateSetTextureProjection(Renderer::TEXPROJ_POSITION);
    const unsigned int t = nowMs();
    for (int i = 0; i < 2; i++) {

        float sx = (float)(t % (3000 + i * 1873)) / (3000.0f + i * 1873) * 8;
        if (i == 1) sx = -sx;
        const float a = (i == 0 ? -50.0f : 10.0f) * PI / 180.0f, c = cosf(a), s = sinf(a);
        RenderMatrix m;
        m.m[0] = c / 8;  m.m[1] = s / 8;  m.m[2] = 0; m.m[3] = 0;
        m.m[4] = -s / 8; m.m[5] = c / 8;  m.m[6] = 0; m.m[7] = 0;
        m.m[8] = 0;      m.m[9] = 0;      m.m[10] = 0; m.m[11] = 0;
        m.m[12] = (sx + c * ou - s * ov) / 8; m.m[13] = (s * ou + c * ov) / 8; m.m[14] = 1; m.m[15] = 1;
        g_renderer.StateSetTextureMatrix(m.m);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PCT);
    }
    g_renderer.StateSetTextureProjection(Renderer::TEXPROJ_NONE);
    unbindGlint();
    if (!blendWas) g_renderer.StateSetBlendEnable(false);
}

void glintDrawModel(const void* verts, int n, float time) {
    if (!ready() || !verts || n <= 0) return;
    const int blendWas = g_renderer.StateGetBlendEnable();
    g_renderer.StateSetDepthFunc(Renderer::CMP_EQUAL);
    g_renderer.StateSetDepthWrite(false);
    bindGlint(&s_item);
    g_renderer.StateSetTextureScale(1.0f, 1.0f);
    g_renderer.StateSetTextureOffset(0.0f, 0.0f);
    g_renderer.StateSetTextureProjection(Renderer::TEXPROJ_UV);
    for (int j = 0; j < 2; j++) {
        const float uo = time * (0.001f + j * 0.003f) * 20;
        const float a = (30 - j * 60.0f) * PI / 180.0f, c = cosf(a), s = sinf(a);
        const float k = 1 / 3.0f;

        RenderMatrix m;
        m.m[0] = c * k;  m.m[1] = s * k;  m.m[2] = 0; m.m[3] = 0;
        m.m[4] = -s * k; m.m[5] = c * k;  m.m[6] = 0; m.m[7] = 0;
        m.m[8] = 0;      m.m[9] = 0;      m.m[10] = 0; m.m[11] = 0;
        const float mu = -s * uo * k, mv = c * uo * k;
        m.m[12] = mu - floorf(mu); m.m[13] = mv - floorf(mv);
        m.m[14] = 1; m.m[15] = 1;
        g_renderer.StateSetTextureMatrix(m.m);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, verts, MOB_FMT);
    }
    g_renderer.StateSetTextureProjection(Renderer::TEXPROJ_NONE);
    unbindGlint();
    if (!blendWas) g_renderer.StateSetBlendEnable(false);
}
