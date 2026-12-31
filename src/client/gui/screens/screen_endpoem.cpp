
#include "render/render_manager.h"
#include "client/gui/screens/screen.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/end_poem_text.h"
#if defined(PLATFORM_ANDROID)
#include "platform/android/android.h"
#endif
#if defined(PLATFORM_3DS)
#include "client/gui/screens/abstract_container_screen.h"
#include "render/c3d/ctr_screens.h"
#include "client/gui/screens/ctr_panel.h"
#endif
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/ui_large.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/player/player.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "platform/audio/sound.h"
#include "platform/path.h"
#include "platform/time.h"
#include "platform/input.h"
#include <stdlib.h>
#include <string.h>
#include <string>

bool g_endPoemOpen = false;
PLAYER_STATE(g_endPoemOpen)

#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
int renderGxMargins();
#endif
namespace {

enum { M_C2 = 1, M_C3 = 2, M_N8 = 3, M_N9 = 4 };
const unsigned int kMarkCol[5] = {
    0xFFFFFFFFu,
    0xFF109E10u,
    0xFF9E9E10u,
    0xFF555555u,
    0xFFFF5555u,
};

const int MAX_LINES = 640;
std::string s_text;
LceTextLine s_lines[MAX_LINES];
int s_lineCount = 0;
float s_scroll = 0.0f;
float s_lastTime = 0.0f;
bool s_speedup = false;
Texture s_bg, s_vignette;
bool s_haveBg = false, s_haveVignette = false;

#if defined(PLATFORM_PS2)
const int VIGNETTE_FMT = TEX_FMT_8888;
#else
const int VIGNETTE_FMT = TEX_FMT_5650;
#endif
const float LINE_H = 12.0f;
const float WRAP_W = 274.0f;
const float SCROLL_PER_TICK = 0.5f;
const float SPEEDUP = 2.0f;

bool loadTex(Texture* t, const char* rel, int psm) {
    return textureLoad16(assetPath(rel), t, psm) || textureLoad16(rel, t, psm);
}

void resolve() {
    s_text.clear();
    s_text.reserve(sizeof(kEndPoemText) + 64);
    gen::Random lengths(8124371);
    int span = 0;
    const char* letters =
        "!\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`abcdefghijklmnopqrstuvwxyz{|}~";
    const int nLetters = (int)strlen(letters);
    for (const char* p = kEndPoemText; *p; ) {
        if (strncmp(p, "{*C2*}", 6) == 0) { span = M_C2; s_text += (char)M_C2; p += 6; continue; }
        if (strncmp(p, "{*C3*}", 6) == 0) { span = M_C3; s_text += (char)M_C3; p += 6; continue; }
        if (strncmp(p, "{*EF*}", 6) == 0) { span = 0; p += 6; continue; }
        if (strncmp(p, "{*B*}", 5) == 0)  { s_text += '\n'; p += 5; continue; }
        if (strncmp(p, "{*PLAYER*}", 10) == 0) {
            const char* name = g_level.player ? g_level.player->getName() : "";
            s_text += name ? name : "";
            p += 10;
            continue;
        }
        if (strncmp(p, "{*NOISE*}", 9) == 0) {
            const int length = lengths.nextInt(4) + 3;
            for (int i = 0; i < length; i++) {

                char c = letters[rand() % nLetters];
                if (c == '{') c = '}';
                s_text += (char)((rand() % 2) == 1 ? M_N9 : M_N8);
                s_text += c;
                s_text += (char)(span ? span : M_C2);
            }
            p += 9;
            continue;
        }
        s_text += *p++;
    }
    s_text += ' ';
}

void closePoem() {
    g_endPoemOpen = false;
    textureFree(&s_bg);       s_haveBg = false;
    textureFree(&s_vignette); s_haveVignette = false;
    s_text.clear();
    s_text.shrink_to_fit();
    s_lineCount = 0;
    playerWinGameDone();
}

void drawRuns(float x, float y, const LceTextLine& line, unsigned int* col, unsigned int alpha) {
    int from = 0;
    for (int i = 0; i <= line.n; i++) {
        const unsigned char c = (i < line.n) ? (unsigned char)line.p[i] : 0;
        if (i < line.n && c > M_N9) continue;
        if (i > from) {
            LceTextLine run = { line.p + from, (short)(i - from) };
            x += lceDrawLine(x, y, run, (*col & 0x00FFFFFFu) | alpha << 24, true);
        }
        if (i < line.n) *col = kMarkCol[c];
        from = i + 1;
    }
}

#if defined(PLATFORM_TV)
float poemScale() { return 2.0f; }
#else
float poemScale() { return 1.0f; }
#endif
struct PoemScale {
#if defined(PLATFORM_TV)
    PoemScale()  { g_renderer.UiScale(poemScale()); }
    ~PoemScale() { g_renderer.UiScale(1.0f); }
#else
    PoemScale() {}
#endif
};

void spare(int* x, int* y) {
#if defined(PLATFORM_3DS)
    *x = *y = 0;
#elif defined(PLATFORM_ANDROID)

    int w, h;
    androidScreen(&w, &h);
    *x = (int)ceilf(fmaxf(0.0f, (w / glesUiScale() - LCE_SCREEN_W) / 2));
    *y = (int)ceilf(fmaxf(0.0f, (h / glesUiScale() - LCE_SCREEN_H) / 2));
#else
    g_renderer.UiSpare(x, y);
#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    const int m = (int)(renderGxMargins() / poemScale());
    *x += m; *y += m;
#endif
#endif
}

struct EndPoemScreen : Screen {
    void renderBackground(MenuState&) {
        const PoemScale big;
        g_renderer.StateSetDepthTestEnable(false);
        int sx, sy;
        spare(&sx, &sy);
        const float x0 = (float)-sx, y0 = (float)-sy, w = LCE_SCREEN_W + 2 * sx, h = LCE_SCREEN_H + 2 * sy;
        drawRect(x0, y0, w, h, 0xFF000000u);
        if (s_haveBg) {
            textureBind(&s_bg);
            spriteDrawTiled(&s_bg, x0, y0, w, h, 80.0f, 0xFFFFFFFFu,
                            floorf(nowSeconds() * 1000.0f / 280.0f));
        }

        if (s_haveVignette) {
            g_renderer.StateSetBlendEnable(true);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_ONE_MINUS_OTHER_COLOUR);
            textureBind(&s_vignette);
            spriteDraw(&s_vignette, x0, y0, w, h, 0.0f, 0.0f,
                       (float)s_vignette.realW, (float)s_vignette.realH, 0xFFFFFFFFu);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        }
    }

    void renderContent(MenuState& s) {
        g_renderer.StateSetDepthTestEnable(false);
        {
        const PoemScale big;
        const float now = nowSeconds();
        const float dt = now - s_lastTime;
        s_lastTime = now;
        s_scroll += dt * 20.0f * SCROLL_PER_TICK * (s_speedup ? SPEEDUP : 1.0f);
        if (s_scroll < 0) s_scroll = 0;

        int sx, sy;
        spare(&sx, &sy);
        if (s_scroll > s_lineCount * LINE_H + 2 * LCE_SCREEN_H + sy + 24) {
            closePoem();
            g_renderer.StateSetDepthTestEnable(true);
            return;
        }

        const float H = LCE_SCREEN_H;

        const float k = poemScale();
        float top = floorf((H + sy - s_scroll) * k) / k;
        const float lastY = top + (s_lineCount - 1) * LINE_H;
        if (lastY < H / 2 - 6) top += (H / 2 - 6) - lastY;

#if defined(PLATFORM_3DS)

        ctrItemsScreen();
        if (s_haveBg) {
            textureBind(&s_bg);
            spriteDrawTiled(&s_bg, CTR_X0, CTR_Y0, 320, 240, 80.0f, 0xFFFFFFFFu, floorf(now * 1000.0f / 280.0f));
        } else guiFill(CTR_X0, CTR_Y0, 320, 240, 0xFF000000u);
        ctrButton(s, KEY_X, KEY_Y, KEY_W, KEY_H, "Continue");
        ctrText(s, 240, KEY_Y + KEY_H + 14, "Hold Up or Down: faster", 0xFFA0A0A0u, 300, LCE_ALIGN_CENTRE);
        const CtrTop onTop;
#endif
        const float x = LCE_SCREEN_W / 2 - WRAP_W / 2;
#if !defined(PLATFORM_3DS)
        int m = 0;
#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
        m = renderGxMargins();
#endif
        const float hintsTop = H + sy - (32 + m) / k;
#endif
        unsigned int col = kMarkCol[M_C3];
        for (int i = 0; i < s_lineCount; i++) {
            const float y = top + i * LINE_H;
            if (y + LINE_H < -sy || y >= H + sy) {

                for (int k = 0; k < s_lines[i].n; k++) {
                    const unsigned char c = (unsigned char)s_lines[i].p[k];
                    if (c >= M_C2 && c <= M_N9) col = kMarkCol[c];
                }
                continue;
            }
            unsigned int alpha = 255;
#if !defined(PLATFORM_3DS)

            const float up = (hintsTop - y - LINE_H) / LINE_H;
            alpha = up >= 1 ? 255 : up <= 0 ? 0 : (unsigned int)(up * 255);
#endif
            drawRuns(x, y, s_lines[i], &col, alpha);
        }
        }

#if !defined(PLATFORM_3DS)
        ButtonHint h[2];
        h[0] = menuFaceHint(false, "Continue");

        h[1] = (ButtonHint){ BTN_ICON_DPAD, 0, "Speed Up" };
        buttonHintsDraw(s, h, 2);
#endif
        g_renderer.StateSetDepthTestEnable(true);
    }

#if defined(PLATFORM_3DS)
    static constexpr float KEY_W = 200, KEY_H = 42, KEY_X = 240 - KEY_W / 2, KEY_Y = 106;
#endif
    void handleInput(MenuState&, unsigned int pressed, unsigned int held) {
#if defined(PLATFORM_3DS)
        float px, py;
        inputPcPointer(&px, &py);
        if (ctrTapped())
            pressed = px >= KEY_X && px < KEY_X + KEY_W && py >= KEY_Y && py < KEY_Y + KEY_H ? BTN_CIRCLE : 0;
#endif
        s_speedup = (held & (BTN_UP | BTN_DOWN)) != 0;
        if (pressed & BTN_CIRCLE) {
            uiSound(UI_SFX_BACK);
            closePoem();
        }
    }
};

EndPoemScreen s_endPoem;

}

Screen& endPoemScreen() { return s_endPoem; }

void guiOpenEndPoem() {
    closeGameScreens();
    resolve();
    s_lineCount = lceWrapLines(s_text.c_str(), WRAP_W, s_lines, MAX_LINES);
    s_scroll = 0.0f;
    s_lastTime = nowSeconds();
    s_speedup = false;

    s_haveBg = loadTex(&s_bg, "data/images/gui/end_poem_background.png", TEX_FMT_5650);
    s_haveVignette = loadTex(&s_vignette, "data/images/misc/vignette.png", VIGNETTE_FMT);
    g_endPoemOpen = true;
}
