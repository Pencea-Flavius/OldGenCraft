
#include "render/render_manager.h"
#include "client/gui/screens/panorama.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/path.h"
#include "platform/time.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/dimension.h"

#include <cmath>
#include <cstdio>

extern World g_world;

namespace {

const int   TILES   = 2;
const float SPAN    = 410.0f;
const float BLEED   = 4.0f;
const float TOTAL_W = 820.0f;
const float PANO_H  = 144.0f;

const float SCROLL  = 6.0f;

Texture s_tile[TILES];
bool    s_loaded = false;

bool    s_failed = false;
int     s_count  = 0;
bool    s_night  = false;

bool wantNight() {
    return g_level.player && dimIsNatural() && g_world.dayTime % TICKS_PER_DAY > 14000;
}

void freeTiles() {
    const int held = s_loaded ? TILES : s_count;
    for (int i = 0; i < held; i++) textureFree(&s_tile[i]);
    s_count = 0;
    s_loaded = false;
    s_failed = false;
}

bool loadTile(Texture* out, const char* rel) {
    return textureLoad16(assetPath(rel), out, TEX_FMT_5650) ||
           textureLoad16(rel, out, TEX_FMT_5650);
}

}

static bool s_wanted = false;

static bool s_nightBroken = false;
void panoramaSetLoaded(bool want) {
    s_wanted = want;
    if (want) {

        bool swap = false;
        const bool night = wantNight() && !s_nightBroken;
        if (night != s_night) { freeTiles(); s_night = night; swap = true; }
        if (s_loaded || s_failed) return;
        if (swap) { panoramaLoadAll(); return; }
        if (s_count == 0) textureForgetFailures();
        char rel[64];
        std::snprintf(rel, sizeof(rel), "data/images/gui/background/lce_panorama%s%d.png",
                      s_night ? "_night" : "", s_count);
        if (!loadTile(&s_tile[s_count], rel)) {
            for (int j = 0; j < s_count; j++) textureFree(&s_tile[j]);
            s_count = 0;
            if (s_night) {
                s_nightBroken = true;
                s_night = false;
                textureForgetFailures();
                panoramaLoadAll();
                return;
            }
            s_failed = true;
            return;
        }
        if (++s_count == TILES) s_loaded = true;
    } else {
        freeTiles();
        s_nightBroken = false;
    }
}

void panoramaLoadAll(void) {
    s_failed = false;
    for (int i = 0; i < TILES && !s_loaded && !s_failed; i++) panoramaSetLoaded(true);
}

void panoramaLoadAllIfWanted(void) {
    if (s_wanted && !s_loaded && !s_failed) panoramaLoadAll();
}

bool panoramaRender() {
    if (!s_loaded) return false;
    g_renderer.StateSetDepthTestEnable(false);

    const float scale   = 272.0f / PANO_H;
    const float winCols = 480.0f / scale;
    float c0 = fmodf(nowSeconds() * SCROLL, TOTAL_W);
    if (c0 < 0.0f) c0 += TOTAL_W;
    const float c1 = c0 + winCols;
    g_renderer.UiFill(true);

    for (int t = 0; t < TILES; t++) {

        for (int rep = 0; rep < 2; rep++) {
            const float lo0 = t * SPAN + rep * TOTAL_W;
            const float lo = c0 > lo0 ? c0 : lo0;
            const float hi = c1 < lo0 + SPAN ? c1 : lo0 + SPAN;
            if (hi <= lo) continue;
            textureBind(&s_tile[t]);

            g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_LINEAR, Renderer::TEXFILTER_LINEAR);
            spriteDraw(&s_tile[t], (lo - c0) * scale, 0.0f, (hi - lo) * scale, 272.0f,
                       lo - lo0 + BLEED, 0.0f, hi - lo, PANO_H, 0xFFFFFFFFu);
        }
    }
    g_renderer.UiFill(false);

    g_renderer.StateSetDepthTestEnable(true);
    return true;
}
