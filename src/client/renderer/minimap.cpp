
#include "render/render_manager.h"
#include "client/renderer/minimap.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "world/item/map_item.h"
#include "world/entity/player.h"
#include "gpu/texture.h"
#include "gpu/font.h"
#include "platform/dcache.h"
#include "platform/path.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <malloc.h>
#include <cstring>

namespace {

struct PVert { float u, v; unsigned int color; float x, y, z; };
const Renderer::eVertexType FMT = Renderer::VERTEX_TYPE_PCT;

const int CLUT_ENTRIES = 64;
unsigned int s_clut[CLUT_ENTRIES] __attribute__((aligned(64)));
bool s_clutBuilt = false;

Texture s_icons;  bool s_iconsTried = false, s_iconsOk = false;

bool loadIcons() {
    if (!s_iconsTried) {
        s_iconsTried = true;

        s_iconsOk = textureLoad(assetPath("data/images/misc/mapicons.png"), &s_icons)
                 || textureLoad("data/images/misc/mapicons.png", &s_icons);
    }
    return s_iconsOk;
}

bool loadFont() {
    return g_uiFont != 0;
}

int quad(PVert* o, int n, unsigned int c,
         float x0, float y0, float z0, float u0, float v0,
         float x1, float y1, float z1, float u1, float v1,
         float x2, float y2, float z2, float u2, float v2,
         float x3, float y3, float z3, float u3, float v3) {
    PVert a = { u0, v0, c, x0, y0, z0 }, b = { u1, v1, c, x1, y1, z1 };
    PVert cc = { u2, v2, c, x2, y2, z2 }, d = { u3, v3, c, x3, y3, z3 };
    o[n++] = a; o[n++] = b; o[n++] = cc;
    o[n++] = a; o[n++] = cc; o[n++] = d;
    return n;
}

void drawVerts(const PVert* v, int n) {
    void* p = g_renderer.FrameAllocPriority(n * (int)sizeof(PVert));
    if (!p) return;
    memcpy(p, v, n * sizeof(PVert));
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, p, FMT);
}

}

void Minimap::reloadColours() {
    for (int i = 0; i < CLUT_ENTRIES; i++) s_clut[i] = minimapLutEntry(i);
    dcacheFlush(s_clut, sizeof(s_clut));
    s_clutBuilt = true;
}

void Minimap::loadAssets() {
    loadIcons();
    loadFont();
    if (!s_clutBuilt) reloadColours();
}

Minimap::Minimap(bool optimised) : renderCount(0), m_optimised(optimised) {

    pixels = (unsigned char*)memalign(64, MapItem::IMAGE_WIDTH * MapItem::IMAGE_HEIGHT);
    if (pixels) memset(pixels, 0, MapItem::IMAGE_WIDTH * MapItem::IMAGE_HEIGHT);
}

Minimap::~Minimap() {
    if (!pixels) return;
    g_renderer.TextureForget(pixels);
    g_renderer.DeferFree(pixels);
}

void Minimap::render(Player* player, MapItemSavedData* data, int entityId, unsigned int color) {
    const int w = MapItem::IMAGE_WIDTH;
    const int h = MapItem::IMAGE_HEIGHT;
    if (!pixels || !data) return;
    if (!s_clutBuilt) reloadColours();

    const bool copy = m_optimised
        ? (renderCount & 7) == 0
        : (data != m_copiedData || data->colorsVersion != m_copiedVersion);
    if (copy) {
        memcpy(pixels, data->colors, w * h);
        dcacheFlush(pixels, w * h);
        m_copiedData = data;
        m_copiedVersion = data->colorsVersion;
    }
    renderCount++;

    const float x = 0, y = 0;
    const float vo = 0;

    textureBindLastBoundReset();
    g_renderer.StateSetTextureEnable(true);
    g_renderer.TextureSetPalette(s_clut, CLUT_ENTRIES);
    g_renderer.TextureSetFormat(TEX_FMT_T8, 0, false);
    g_renderer.TextureSetLevel(0, w, h, w, pixels);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST, Renderer::TEXFILTER_NEAREST);
    g_renderer.StateSetTextureLodConst(0.0f);
    g_renderer.StateSetTextureWrap(true);
    g_renderer.TextureFlush();

    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_ONE_MINUS_SRC_ALPHA, 0xFFFFFFFF, 0);
    g_renderer.StateSetAlphaTestEnable(false);
    {

        const float Offset = -0.02f;
        PVert v[6];
        quad(v, 0, color,
             x + 0 + vo, y + h - vo, Offset, 0, 1,
             x + w - vo, y + h - vo, Offset, 1, 1,
             x + w - vo, y + 0 + vo, Offset, 1, 0,
             x + 0 + vo, y + 0 + vo, Offset, 0, 0);
        drawVerts(v, 6);
    }

    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetBlendEnable(false);

    if (loadIcons()) {
        textureBind(&s_icons);
        const float FW = (float)s_icons.texW, FH = (float)s_icons.texH;
        const float SW = (float)s_icons.realW, SH = (float)s_icons.realH;

        float fIconZ = -0.04f;

        const std::vector<MapItemSavedData::MapDecoration>* lists[2] = {
            &data->decorations, &data->getNonPlayerDecorations()
        };
        for (int li = 0; li < 2; li++) {
            const std::vector<MapItemSavedData::MapDecoration>& decs = *lists[li];
            for (size_t k = 0; k < decs.size(); k++) {
                const MapItemSavedData::MapDecoration& dec = decs[k];
                if (!dec.visible) continue;

                int imgIndex = dec.img;

                if (player == 0 && imgIndex != 12) continue;
                else if (player != 0 && imgIndex == 12) continue;
                else if (imgIndex == 12 && dec.entityId != entityId) continue;

                g_renderer.MatrixPush();
                RenderVec3 t0 = { x + dec.x / 2.0f + w / 2, y + dec.y / 2.0f + h / 2, fIconZ };
                g_renderer.MatrixTranslateV(&t0);
                g_renderer.MatrixRotateZ(dec.rot * 360 / 16.0f * (3.14159265f / 180.0f));
                RenderVec3 s0 = { 4, 4, 3 };
                g_renderer.MatrixScaleV(&s0);
                RenderVec3 t1 = { -1.0f / 8.0f, +1.0f / 8.0f, 0 };
                g_renderer.MatrixTranslateV(&t1);

                float u0 = (imgIndex % 4 + 0) / 4.0f * SW / FW;
                float v0 = (imgIndex / 4 + 0) / 4.0f * SH / FH;
                float u1 = (imgIndex % 4 + 1) / 4.0f * SW / FW;
                float v1 = (imgIndex / 4 + 1) / 4.0f * SH / FH;

                PVert v[6];
                quad(v, 0, color,
                     -1, +1, 0, u0, v0,
                     +1, +1, 0, u1, v0,
                     +1, -1, 0, u1, v1,
                     -1, -1, 0, u0, v1);
                drawVerts(v, 6);
                g_renderer.MatrixPop();
                fIconZ -= 0.01f;
            }
        }
    }

    if (player && loadFont()) {
        g_renderer.MatrixPush();
        RenderVec3 tz = { 0, 0, -0.06f };
        g_renderer.MatrixTranslateV(&tz);

        char playerPosText[32];
        int posx = (int)floorf(player->x) - dimShiftX(g_dimension);
        int posy = (int)floorf(player->y);
        int posz = (int)floorf(player->z);
        snprintf(playerPosText, sizeof(playerPosText), "X: %d, Y: %d, Z: %d", posx, posy, posz);

        const int CELL = 8;
        const float FW = (float)g_uiFont->tex.texW, FH = (float)g_uiFont->tex.texH;
        PVert v[32 * 6];
        int n = 0;
        float cursorX = x;
        for (const unsigned char* p = (const unsigned char*)playerPosText; *p && n + 6 <= 32 * 6; p++) {
            unsigned char ch = *p;
            int cx = (ch % 16) * CELL, cy = (ch / 16) * CELL;
            float u0 = cx / FW, v0 = cy / FH, u1 = (cx + CELL) / FW, v1 = (cy + CELL) / FH;
            n = quad(v, n, MaterialColor::MAP_TEXT,
                     cursorX, y, 0, u0, v0,
                     cursorX + CELL, y, 0, u1, v0,
                     cursorX + CELL, y + CELL, 0, u1, v1,
                     cursorX, y + CELL, 0, u0, v1);
            cursorX += g_uiFont->charWidth[ch];
        }
        if (n) {
            textureBind(&g_uiFont->tex);
            drawVerts(v, n);
        }
        g_renderer.MatrixPop();
    }
}
