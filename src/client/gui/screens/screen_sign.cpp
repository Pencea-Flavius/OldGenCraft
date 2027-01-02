
#include "net/net_game.h"
#include "world/level/local_players.h"
#include "render/render_manager.h"
#include "platform/input.h"
#include <cmath>
#include <cstdio>
#include <cstring>

#if defined(PLATFORM_3DS)
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/screens/ctr_panel.h"
#include "render/c3d/ctr_screens.h"
#endif
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/screen.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "gpu/sprite.h"
#include "platform/audio/sound.h"
#include "platform/dialog.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/level.h"

#if defined(PLATFORM_3DS)

static const float ROW_X = CTR_X0 + 10, ROW_Y = CTR_Y0 + 38, ROW_W = 300, ROW_H = 32, ROW_STEP = 37;
static const float DONE_Y = CTR_Y0 + 192, DONE_H = 38;
#endif

SignTileEntity* g_signEditing = 0;
PLAYER_STATE(g_signEditing)

static int s_signX = 0, s_signY = 0, s_signZ = 0;
PLAYER_STATE(s_signX) PLAYER_STATE(s_signY) PLAYER_STATE(s_signZ)

void signEditRemember(int x, int y, int z) { s_signX = x; s_signY = y; s_signZ = z; }

SignTileEntity* signEditLive() {
    if (!g_signEditing) return 0;
    TileEntity* te = g_level.getTileEntity(s_signX, s_signY, s_signZ);
    if (te && te->type == TE_SIGN) return (SignTileEntity*)te;
    signStopEdit();
    return 0;
}

void signStopEdit() {
    if (g_signEditing && (g_netHost || g_netClient)) netTileChanged(g_signEditing->x, g_signEditing->y, g_signEditing->z);
    g_signEditing = 0;
    signOskForget();
}
static const float SIGN_SCALE = ((272.0f / 2.0f) / 32.0f) * 0.9f;

#if defined(PLATFORM_3DS)
static float boardY() { return 61; }
#else
static float boardY() {
    int x, y;
    g_renderer.UiSpare(&x, &y);

    return floorf(((y < 0 ? 272 : keyboardTop()) - 32.0f * SIGN_SCALE) / 2.0f);
}
#endif
#if defined(PLATFORM_ANDROID)
void signTouchBoard(float* top, float* bottom) { *top = boardY(); *bottom = *top + 32.0f * SIGN_SCALE; }
int signTouchLine(float x, float y) {
    y -= boardY();
    if (fabsf(x - 240.0f) > 32.0f * SIGN_SCALE || y < 0 || y >= 32.0f * SIGN_SCALE) return -1;
    const int line = (int)(y / (SIGN_SCALE * (8.0f / 11.0f) * 10.0f));
    return line < SignTileEntity::NUM_LINES ? line : SignTileEntity::NUM_LINES - 1;
}
#endif

struct SignScreen : Screen {
    void renderBackground(MenuState&) {}
    void renderContent(MenuState& s);
    void handleInput(MenuState& s, unsigned int pressed, unsigned int held);
};

void SignScreen::handleInput(MenuState& s, unsigned int pressed, unsigned int ) {
    (void)s;
    SignTileEntity* ste = signEditLive();
    if (!ste) return;

    int sel = ste->selectedLine;
#if defined(PLATFORM_3DS)
    float px, py;
    inputPcPointer(&px, &py);
    if (ctrTapped()) {
        if (!(pressed & BTN_CROSS)) return;
        pressed = 0;
        const int row = (int)floorf((py - ROW_Y) / ROW_STEP);
        if (py >= DONE_Y) pressed = BTN_CIRCLE;
        else if (row >= 0 && row < SignTileEntity::NUM_LINES) { ste->selectedLine = row; pressed = BTN_CROSS; }
    }
#endif
    if ((pressed & BTN_UP) && sel > 0) {
        ste->selectedLine = sel - 1;
        uiSound(UI_SFX_FOCUS);
    }
    if ((pressed & BTN_DOWN) && sel < SignTileEntity::NUM_LINES - 1) {
        ste->selectedLine = sel + 1;
        uiSound(UI_SFX_FOCUS);
    }
    if (pressed & BTN_CROSS) signEditLine(ste->selectedLine);
    if (pressed & (BTN_CIRCLE | BTN_START)) {
        ste->selectedLine = -1;
        signStopEdit();
    }
}

void SignScreen::renderContent(MenuState& s) {
    SignTileEntity* ste = signEditLive();
    if (!ste) return;

    g_renderer.StateSetDepthTestEnable(false);
#if defined(PLATFORM_3DS)
    ctrItemsScreen();
    guiFill(CTR_X0, CTR_Y0, 320, 240, 0xFFC6C6C6u);
    ctrText(s, CTR_X0 + 160, CTR_Y0 + 12, "Edit sign message", 0xFF303030u, 300, LCE_ALIGN_CENTRE);
    for (int i = 0; i < SignTileEntity::NUM_LINES; i++) {
        const float y = ROW_Y + i * ROW_STEP;
        const bool on = i == ste->selectedLine;
        guiFill(ROW_X, y, ROW_W, ROW_H, on ? CTR_GREEN : 0xFF000000u);
        guiFill(ROW_X + 2, y + 2, ROW_W - 4, ROW_H - 4, 0xFF383838u);
        ctrText(s, ROW_X + ROW_W / 2, y + 9, ste->messages[i].c_str(), 0xFFFFFFFFu, ROW_W - 12, LCE_ALIGN_CENTRE);
    }
    ctrButton(s, ROW_X, DONE_Y, ROW_W, DONE_H, "Done");
    const CtrTop top;
#endif

    const float scale = SIGN_SCALE, bx = 480.0f / 2.0f - 32.0f * scale, by = boardY();
    Texture* tex = signBoardTexture();
    if (tex) {
        textureBind(tex);
        spriteDraw(tex, bx, by, 64.0f * scale, 32.0f * scale,
                   2.0f, 2.0f, 23.0f, 12.0f, WHITE);
    }

    if (s.haveFont) {

        const float textScale = 8.0f / 11.0f;
#if defined(PLATFORM_3DS)
        const float ts = 2;
#else
        const float ts = fontSnapScale(scale * textScale);
#endif
        for (int i = 0; i < SignTileEntity::NUM_LINES; i++) {
            const std::string& msg = ste->messages[i];
            char buf[40];

            if (i == ste->selectedLine && msg.length() < 14)
                snprintf(buf, sizeof(buf), "> %s <", msg.c_str());
            else {
                strncpy(buf, msg.c_str(), sizeof(buf) - 1);
                buf[sizeof(buf) - 1] = 0;
            }
            float x = 480.0f / 2.0f - fontTextWidth(&s.font, buf) * ts / 2.0f;
            float y = by + scale * (2.0f + textScale * 10.0f * i);
            fontDrawText(&s.font, x, y, buf, 0xFF000000u, ts);
            const int caret = i == ste->selectedLine && menuOskUp() && keyboardCaretShown() ? keyboardCaret() : -1;
            if (caret >= 0) {
                const std::string before = (msg.length() < 14 ? "> " : "") + msg.substr(0, caret);
                lceFill(x + fontTextWidth(&s.font, before.c_str()) * ts, y - ts, ts, 9 * ts, 0xFF000000u);
            }
#if defined(MENU_POINTER) && !defined(PLATFORM_3DS)

            inputPcWidget(bx, y - scale, 64.0f * scale, scale * textScale * 10.0f, i == ste->selectedLine,
                          PC_WIDGET_BUTTON);
#endif
        }
    }

    if (menuOskUp()) { g_renderer.StateSetDepthTestEnable(true); return; }
    ButtonHint h[4];
    int n = 0;
    h[n++] = menuFaceHint(true, "Write");
    h[n++] = menuFaceHint(false, "Exit");
    int sel = ste->selectedLine;
    bool canUp   = sel > 0;
    bool canDown = sel >= 0 && sel < SignTileEntity::NUM_LINES - 1;
    if (canUp)   h[n++] = (ButtonHint){ BTN_ICON_UP,   BTN_UP,   canDown ? "" : "Move row" };
    if (canDown) h[n++] = (ButtonHint){ BTN_ICON_DOWN, BTN_DOWN, "Move row" };

    buttonHintsDraw(s, h, n, UI_HINTS_Y);

    g_renderer.StateSetDepthTestEnable(true);
}

static SignScreen s_signScreen;
Screen& signScreen() { return s_signScreen; }
