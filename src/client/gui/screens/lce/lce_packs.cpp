#include "client/gui/screens/lce/lce_packs.h"

#include "client/gui/screens/lce/lce_assets.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "platform/input.h"
#include "client/texture_pack.h"
#include <cstdio>
#include <cstring>
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif

namespace {

void blitTex(const Texture* t, float x, float y) {
    if (!t) return;
    textureBind(t);
    spriteDraw(t, lceSnap(x), lceSnap(y), (float)t->realW, (float)t->realH,
               0.0f, 0.0f, (float)t->realW, (float)t->realH, LCE_WHITE);
}

}

int lcePackCount(void) { return texturePackCount(); }

int lcePackVisible(float w) {
    return (int)((w - 2.0f * LCE_CREATE_PACK_X0) / LCE_CREATE_PACK_STEP);
}

void lcePackStrip(float x, float y, float w, float stripH, int sel,
                  bool focused) {

    char caption[64];
    if (MENU_BIG) snprintf(caption, sizeof caption, "Texture Pack: %s", texturePackAt(sel)->name);
    lceTextFlat(x, y, MENU_BIG ? caption : "Texture Packs",
                menuFocusShown(focused) ? LCE_ACCENT : LCE_PANEL_TEXT, LCE_TEXT_1);

    const float stripY = y + LCE_CREATE_STRIP_DY;
    lcePanelRecess(x, stripY, w, stripH);
#if defined(MENU_POINTER)

    inputPcWidget(x, y, w, stripY + stripH - y, focused, PC_WIDGET_BUTTON);
#endif

    const int count = texturePackCount();
    const int fits = lcePackVisible(w) > 0 ? lcePackVisible(w) : 1;

    int first = sel - fits + 1;
    if (first < 0) first = 0;
    const int shown = count - first < fits ? count - first : fits;
#if defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS)

    for (int i = 0; i < count; i++) {
        const bool near = i >= first - 1 && i <= first + shown;
        float l = x + LCE_CREATE_PACK_X0 + (i - first) * LCE_CREATE_PACK_STEP, r = l + LCE_PACK_ICON;
        if (l < x) l = x;
        if (r > x + w) r = x + w;
        inputPcWidget(l, stripY, near && r > l ? r - l : 0.0f, stripH, focused && i == sel, PC_WIDGET_BUTTON);
    }
#endif
    for (int k = 0; k < shown; k++) {
        const int i = first + k;
        const float ix = x + LCE_CREATE_PACK_X0 + k * LCE_CREATE_PACK_STEP;
        const float iy = stripY + (stripH - LCE_PACK_ICON) * 0.5f;
        blitTex(texturePackIcon(i), ix, iy);

        if (i == sel) {
            lceFill(ix - 1.0f, iy - 1.0f, LCE_PACK_ICON + 2.0f, 1.0f, LCE_ACCENT);
            lceFill(ix - 1.0f, iy + LCE_PACK_ICON, LCE_PACK_ICON + 2.0f, 1.0f,
                    LCE_ACCENT);
            lceFill(ix - 1.0f, iy, 1.0f, LCE_PACK_ICON, LCE_ACCENT);
            lceFill(ix + LCE_PACK_ICON, iy, 1.0f, LCE_PACK_ICON, LCE_ACCENT);
        }
    }

}

void lcePackDetails(float x, float y, float h, int sel) {
    const TexturePack& p = *texturePackAt(sel);
#if defined(PLATFORM_3DS)

    const CtrTop top;

    const float SIDE = 184.0f, PAD = 14.0f;
    x = lceSnap((LCE_SCREEN_W - SIDE) * 0.5f); y = 34.0f; h = SIDE;
    const float iconX = x + PAD, iconY = y + PAD, nameX = iconX + LCE_PACK_ICON + 8.0f, nameY = iconY + 12.0f;
    const float dx0 = x + PAD, dw = SIDE - 2.0f * PAD, descY = iconY + LCE_PACK_ICON + 8.0f;
    const float shotX = lceSnap(x + (SIDE - 145.0f) * 0.5f), shotY = y + SIDE - PAD - LCE_PACK_COMPARE_H;
    lceTextPanel(x, y, SIDE, SIDE);
#else
    const float iconX = x + LCE_CREATE_DETAIL_ICON_X, iconY = y + LCE_CREATE_DETAIL_ICON_Y;
    const float nameX = x + LCE_CREATE_DETAIL_NAME_X, nameY = y + LCE_CREATE_DETAIL_NAME_Y;
    const float dx0 = x + LCE_CREATE_DETAIL_DESC_X, dw = LCE_CREATE_DETAIL_W - 16.0f, descY = y + LCE_CREATE_DETAIL_DESC_Y;
    const float shotX = x + LCE_CREATE_PAD, shotY = y + h - LCE_CREATE_PAD - LCE_PACK_COMPARE_H;

    lceTextPanel(x - LA_TIP_CORNER, y, LCE_CREATE_DETAIL_W + LA_TIP_CORNER, h);
#endif

    blitTex(texturePackIcon(sel), iconX, iconY);
    lceText(nameX, nameY, p.name,
            LCE_TEXT_COL, LCE_TEXT_1);

    const char* d = p.desc;
    for (int line = 0; line < 3 && *d; line++) {
        while (*d == ' ') d++;
        char buf[64];
        int n = 0, cut = 0;
        while (d[n] && n < (int)sizeof buf - 1) {
            buf[n] = d[n]; buf[n + 1] = '\0';
            if (lceTextWidth(buf, LCE_TEXT_1) > dw) break;
            n++;
            if (d[n] == ' ' || !d[n]) cut = n;
        }
        if (!d[n]) cut = n;
        if (cut == 0) cut = n;
        memcpy(buf, d, (size_t)cut);
        buf[cut] = '\0';
        lceTextClipped(dx0, descY + line * LCE_CREATE_DETAIL_DESC_H,
                       buf, LCE_TEXT_COL, LCE_TEXT_1, dw, true);
        d += cut;
    }

    blitTex(texturePackCompare(sel), shotX, shotY);
}
