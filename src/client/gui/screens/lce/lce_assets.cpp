#include "client/gui/screens/lce/lce_assets.h"
#include "client/texture_pack.h"

#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/menu.h"
#include "gpu/font.h"
#include "gpu/texture.h"
#include "gpu/sprite.h"
#include "client/gui/screens/lce/lce_layout.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "platform/path.h"

#include <cstdio>

namespace {

Texture s_howto;
bool s_haveHowto = false;

}

const Texture* lceGui(void) {
    MenuState* m = g_lce.menu;
    return (m && m->haveGui) ? &m->guiAtlas : 0;
}

const Font* lceFont(void) { return g_uiFont; }

bool lceHowtoLoad(const char* name) {
    lceHowtoFree();
    if (!name) return false;
    char rel[80];
    snprintf(rel, sizeof(rel), "data/images/lce/htp/%s", name);
    s_haveHowto = textureLoad16(assetPath(rel), &s_howto, TEX_FMT_8888);
    return s_haveHowto;
}

void lceHowtoFree(void) {
    if (s_haveHowto) { textureFree(&s_howto); s_haveHowto = false; }
}

const Texture* lceHowtoImage(void) { return s_haveHowto ? &s_howto : 0; }

namespace {
Texture s_packIcon, s_packCompare;
int s_packState = 0;
bool s_haveIcon = false, s_haveCompare = false;

void packArtEnsure() {
    if (s_packState) return;
    s_haveIcon    = textureLoad16(assetPath("data/images/lce/pack_icon.png"), &s_packIcon, TEX_FMT_8888);
    s_haveCompare = textureLoad16(assetPath("data/images/lce/pack_compare.png"), &s_packCompare, TEX_FMT_8888);
    s_packState = (s_haveIcon || s_haveCompare) ? 1 : -1;
}
}

const Texture* lcePackIcon(void)    { packArtEnsure(); return s_haveIcon ? &s_packIcon : 0; }
const Texture* lcePackCompare(void) { packArtEnsure(); return s_haveCompare ? &s_packCompare : 0; }

void lcePackArtFree(void) {
    texturePackArtFree();
    if (s_haveIcon)    { textureFree(&s_packIcon);    s_haveIcon = false; }
    if (s_haveCompare) { textureFree(&s_packCompare); s_haveCompare = false; }
    s_packState = 0;
}

namespace {
Texture s_playerIcon;
int s_playerIconState = 0;
}

const Texture* lcePlayerIcon(void) {
    if (!s_playerIconState)
        s_playerIconState = textureLoad16(assetPath("data/images/lce/player_icon.png"), &s_playerIcon, TEX_FMT_8888) ? 1 : -1;
    return s_playerIconState > 0 ? &s_playerIcon : 0;
}

namespace {
Texture s_saveChest, s_saveArrow;
int s_saveIconState = 0;
bool saveIconEnsure() {
    if (!s_saveIconState) {
        const bool c = textureLoad16(assetPath("data/images/lce/save_icon_chest.png"), &s_saveChest, TEX_FMT_8888);
        const bool a = textureLoad16(assetPath("data/images/lce/save_icon_arrow.png"), &s_saveArrow, TEX_FMT_8888);
        s_saveIconState = (c && a) ? 1 : -1;
        if (s_saveIconState < 0) { if (c) textureFree(&s_saveChest); if (a) textureFree(&s_saveArrow); }
    }
    return s_saveIconState > 0;
}
}

void lceSaveIcon(float x, float y, int scale, float timeSec) {
    if (!saveIconEnsure()) return;
    const float k = (float)scale;

    textureBind(&s_saveChest);
    spriteDraw(&s_saveChest, lceSnap(x), lceSnap(y + 8.0f * k), 16.0f * k, 16.0f * k,
               0.0f, 0.0f, 16.0f, 16.0f, LCE_WHITE);
    const float bob = lceSaveBob(timeSec, LCE_SAVE_BOB_SECS, 2.0f * k);
    textureBind(&s_saveArrow);
    spriteDraw(&s_saveArrow, lceSnap(x + 3.0f * k),
               lceSnap(y + bob), 9.0f * k, 9.0f * k,
               0.0f, 0.0f, 9.0f, 9.0f, LCE_WHITE);
}
