
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/panorama.h"
#include "client/gui/screens/screen.h"
#include "client/gui/screens/font_fallback.inc"
#include "gpu/font.h"
#include "platform/path.h"
#include "render/render_manager.h"

#include <cstdio>
#include <cstring>

namespace {

const float X = 84.0f, Y = 64.0f, W = 312.0f, H = 182.0f, PAD = 16.0f, NUMBER = 12.0f;

class MissingFilesScreen : public Screen {
public:
    void renderBackground(MenuState&) {
        g_renderer.StateSetDepthTestEnable(false);
        panoramaRender();
    }
    void renderContent(MenuState& s) {
        lceLogo();
        if (s.haveGui) lcePanel(X, Y, W, H);
        else {
            lceFill(X, Y, W, H, 0xFF000000u);
            lceFill(X + 1, Y + 1, W - 2, H - 2, 0xFFFFFFFFu);
            lceFill(X + 2, Y + 2, W - 3, H - 3, 0xFF555555u);
            lceFill(X + 2, Y + 2, W - 4, H - 4, 0xFFC6C6C6u);
        }
        float y = Y + 14.0f;
        lceTextFlatCentered(X + W * 0.5f, y, "Minecraft's files are missing", 0xFF2020A0u, LCE_TEXT_1);
        y = block(X + PAD, y + 17.0f, W - 2 * PAD, "The textures, sounds and music do not come with this game. "
                  "They come from your own copy of Minecraft: Java Edition.") + 7.0f;
        static const char* const kSteps[] = {
            "Install Minecraft: Java Edition on a computer. Any version will do.",
#if defined(PLATFORM_WII)
            "On that computer, open get_minecraft_files, choose Wii and press the button.",
#else
            "On that computer, open get_minecraft_files and press its button.",
#endif
#if defined(PLATFORM_ANDROID)
            "Copy the data folder to this folder on the phone, then start the game again:",
#elif defined(PLATFORM_PC)
            "Start the game again. The data folder belongs next to the game.",
#else
            "Copy the data folder here, then start the game again:",
#endif
        };
        for (int i = 0; i < 3; i++) {
            char n[4];
            snprintf(n, sizeof n, "%d.", i + 1);
            lceTextFlat(X + PAD, y, n, LCE_PANEL_TEXT, LCE_TEXT_1);
            y = block(X + PAD + NUMBER, y, W - 2 * PAD - NUMBER, kSteps[i]) + 4.0f;
        }
#if defined(PLATFORM_ANDROID)
        lceTextFlat(X + PAD + NUMBER, y - 2.0f, "games/com.mcoldgen", 0xFF7A3A00u, LCE_TEXT_1);
#elif !defined(PLATFORM_PC)
        char at[320];
        snprintf(at, sizeof at, "%s", savePath(""));
        lceTextClipped(X + PAD + NUMBER, y - 2.0f, at, 0xFF7A3A00u, LCE_TEXT_1, W - 2 * PAD - NUMBER, false);
#endif
        lceTextFlatCentered(X + W * 0.5f, Y + H - 20.0f, "github.com/Pencea-Flavius/OldGenCraft", LCE_PANEL_DIM, LCE_TEXT_1);
    }
    void handleInput(MenuState&, unsigned int, unsigned int) {}
private:
    static float block(float x, float y, float w, const char* t) {
        lceTextWrapped(x, y, w, LCE_LINE_H, t, LCE_PANEL_TEXT, false, false);
        return y + lceWrapCount(t, w) * LCE_LINE_H;
    }
};

}

bool minecraftFilesMissing() {
#if defined(PLATFORM_GC)
    return false;
#else
    FILE* f = fopen(assetPath("data/images/terrain.png"), "rb");
    if (f) fclose(f);
    return !f;
#endif
}

Screen& missingFilesScreen(MenuState& s) {
    static MissingFilesScreen screen;
    if (!s.haveFont) {
        s.haveFont = fontLoadMem(kFontFallback, sizeof kFontFallback, &s.font);
        g_uiFont = s.haveFont ? &s.font : 0;
    }
    lceOpen(s, LCE_MAIN, false);
    panoramaLoadAll();
    return screen;
}
