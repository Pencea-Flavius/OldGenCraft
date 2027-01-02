#include "render/render_manager.h"
#include "client/gui/gen_screen.h"
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif
#include "client/gui/screens/panorama.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_tips.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/lce/lce_assets.h"
#include "platform/time.h"

namespace {

void textOutlined(float cx, float y, const char* s, float scale) {
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++)
            if (dx || dy) lceTextFlatCentered(cx + dx, y + dy, s, 0xFF000000u, scale);
    lceTextFlatCentered(cx, y, s, LCE_WHITE, scale);
}

}

void drawGeneratingScreen(MenuState& s, int percent, const char* status, const char* title, bool savingIcon) {
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);

#if defined(PLATFORM_PSP)
    extern int g_lowMemPsp;
    if (!g_lowMemPsp)
#endif
    { panoramaSetLoaded(true); panoramaLoadAllIfWanted(); }
    if (!panoramaRender()) {
        g_renderer.UiFill(true);
        lceFill(0.0f, 0.0f, 480.0f, 272.0f, 0xFF000000u);
        g_renderer.UiFill(false);
    }
    {
    const MenuBig big;
    lceLogo();
#if defined(PLATFORM_3DS)
    ctrMenuBottom(s);
#endif

    float titleY = LCE_LOAD_TITLE_Y, statusY = LCE_LOAD_STATUS_Y;
    float barX = LCE_LOAD_BAR_X, barY = LCE_LOAD_BAR_Y, barW = LCE_LOAD_BAR_W;
    float tipY = LCE_LOAD_TIP_Y, tipH = LCE_LOAD_TIP_H;
    {
        int spX, spY;
        g_renderer.UiSpare(&spX, &spY);
        if (MENU_BIG) { barX = 92.0f; barW = 296.0f; titleY = 112.0f; tipY = 184.0f; }
        else if (spY >= LCE_LOGO_TV_SPARE) {

            tipY += 24.0f;
            titleY -= 19.0f; statusY -= 19.0f; barY -= 19.0f;

            barX = 24.0f - spX; barW = 480.0f + 2.0f * spX - 48.0f;
        }
    }

    textOutlined(LCE_SCREEN_W * 0.5f, titleY, title, MENU_BIG && lceTextWidth(title, LCE_TEXT_2) > 296 ? LCE_TEXT_1 : LCE_TEXT_2);
    lceText(barX + 2.0f, statusY, status, LCE_WHITE, LCE_TEXT_1);

    lceFill(barX, barY, barW, LCE_LOAD_BAR_H, LCE_LOAD_BAR_BG);
    if (percent > 100) percent = 100;
    const float fillW = (barW - 2.0f * LCE_LOAD_BAR_INSET) * (percent / 100.0f);
    if (fillW >= 1.0f)
        lceFill(barX + LCE_LOAD_BAR_INSET, barY + LCE_LOAD_BAR_INSET,
                fillW, LCE_LOAD_BAR_H - 2.0f * LCE_LOAD_BAR_INSET, LCE_LOAD_BAR_FILL);

    lceTextPanel(barX, tipY, barW, tipH);
    const char* tip = kLceTips[(unsigned int)(nowSeconds() / LCE_LOAD_TIP_SECS) % LCE_TIP_COUNT];
    const float maxW = barW - 2.0f * LCE_LOAD_TIP_PAD;
    const int lines = lceWrapCount(tip, maxW);

    const float blockH = (lines - 1) * LCE_LINE_H + LCE_TEXT_H;
    lceTextWrapped(barX + LCE_LOAD_TIP_PAD,
                   lceSnap(tipY + (tipH - blockH) * 0.5f),
                   maxW, LCE_LINE_H, tip, LCE_TEXT_COL, true);

    }
    if (savingIcon) {
        int spX, spY;
        g_renderer.UiSpare(&spX, &spY);
        if (spY > 0) lceSaveIcon(584.0f - LCE_SAVE_ICON_W - spX, 36.0f - spY, 2, nowSeconds());
#if defined(PLATFORM_3DS)
        else         lceSaveIcon(416.0f, 20.0f, 1, nowSeconds());
#else
        else         lceSaveIcon(438.0f - LCE_SAVE_ICON_W * 0.5f, 20.0f, 1, nowSeconds());
#endif
    }

    g_renderer.StateSetDepthTestEnable(true);
}
