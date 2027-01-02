
#include "render/c3d/ctr_screens.h"
#include "platform/ctr/ctr_touch.h"
#include "platform/menu_pointer.h"
#include "platform/menu_slide.h"
#include "platform/dcache.h"
#include "platform/path.h"
#include "platform/sys.h"
#include "platform/time.h"
#include "render/render_manager.h"
#include "client/gui/hud.h"
#include "client/gui/screens/control_scheme.h"
#include "client/gui/screens/ctr_panel.h"
#include "client/gui/screens/panorama.h"
#include "client/gui/screens/screen.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/lce/lce_widgets.h"
#include "client/player/player.h"
#include "client/renderer/minimap.h"
#include "gpu/font.h"
#include "gpu/sprite.h"
#include "gpu/texture.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/map_item.h"
#include "world/level/level.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "world/level/tile/tile.h"
#include <cstdio>
#include <cstring>
#include <malloc.h>
#include <map>

extern int g_dimension;
int g_ctrMirror = 0;

namespace {
const float W = 320, H = 240;

struct Fit { float box[4]; };
std::map<const void*, Fit> s_fits;
Fit* s_fit = 0;
CtrPlace s_menu = { CTR_BOTTOM, -80, -16, 1 };
CtrPlace s_before;
bool s_inMenu = false, s_items = false;
const void* s_key = 0; const void* s_keyWas = 0;
bool s_misplaced = false;

CtrPlace placeOf(const Fit& f) {
    const float w = f.box[2] - f.box[0], h = f.box[3] - f.box[1];
    CtrPlace p = { CTR_BOTTOM, -80, -16, 1 };
    if (w <= 0 || h <= 0) return p;
    if (w > W) p.k = W / w;
    if (h * p.k > H) p.k = H / h;
    p.x = floorf((W - w * p.k) * 0.5f - f.box[0] * p.k + 0.5f);
    p.y = floorf((H - h * p.k) * 0.5f - f.box[1] * p.k + 0.5f);
    return p;
}

const float SLOT = CTR_CELL, BAR_X = CTR_BAR_X, BAR_Y = CTR_BAR_Y;
const float BTN_W = 96, BTN_Y = 80, BTN_H = 48, BTN_STEP = 52;
const float MAP_Y = 88, PAPER = 148;

float btnX() { return g_ctrMirror ? 16 : 208; }
float mapX() { return g_ctrMirror ? 152 : 20; }
enum { TAP_CHEST, TAP_CRAFT, TAP_PAUSE, TAPS };
unsigned int s_acts = 0;
int s_heldBtn = -1;
bool s_playing = false, s_playingNow = false;

bool s_down = false, s_long = false;
bool s_press = false;
bool s_dragged = false, s_tapped = false;
bool s_jump = false;
float s_jumpAt = 0;
float s_pressX = 0, s_pressY = 0, s_lastMx = 0, s_lastMy = 0;
int s_pressOn = -1, s_grab = -1;
bool s_byTap = false;
bool s_stylus = true;
bool s_lit = true;
int s_dragRows = 0;
float s_rowY = 0;
bool slideMine() { return true; }

void reach(const Widget* w, int n) {
    if (hit(w, n, s_mx, s_my) >= 0) return;
    float best = 5, bx = 0, by = 0;
    for (int i = n - 1; i >= 0; i--) {
        const float t = fmaxf(w[i].y, w[i].t), b = fminf(w[i].y + w[i].h, w[i].b);
        if (w[i].w <= 0 || t >= b) continue;
        const float x = fmaxf(w[i].x, fminf(s_mx, w[i].x + w[i].w - 0.5f)), y = fmaxf(t, fminf(s_my, b - 0.5f));
        const float d = fabsf(x - s_mx) + fabsf(y - s_my);
        if (d < best) { best = d; bx = x; by = y; }
    }
    if (best < 5) { s_mx = bx; s_my = by; }
}
unsigned int slideNow() { return (unsigned int)(sysTimeUs64() / 1000); }
unsigned int s_frame = ~0u, s_out = 0;
float s_downAt = 0;
bool s_pointerAsked = false, s_pointer = false;

bool s_looking = false;
float s_lookX = 0, s_lookY = 0, s_lastX = 0, s_lastY = 0;
int s_tapOn = -1;
float s_walkX = 0, s_walkY = 0;

float slack(float d) { return d > 1 ? d - 1 : d < -1 ? d + 1 : 0; }
unsigned int gameTouch(bool down, bool edge, float x, float y) {
    const unsigned int pause = controlSchemeIsStylus(controlSchemeActive()) ? BTN_START : BTN_SELECT;
    if (!down) {

        const int on = s_tapOn;
        s_tapOn = s_heldBtn = -1; s_looking = false; s_walkX = s_walkY = 0;
        if (on >= TAPS && g_level.player && g_level.player->inventory) g_level.player->inventory->selected = on - TAPS;
        if (on == TAP_CHEST) s_acts |= ACT_INVENTORY;
        if (on == TAP_CRAFT) s_acts |= ACT_CRAFT;
        return on == TAP_PAUSE ? pause : 0;
    }
    if (!edge) {
        if (s_tapOn >= 0 && fabsf(x - s_lastX) + fabsf(y - s_lastY) >= 6) {
            s_tapOn = s_heldBtn = -1; s_looking = true; s_lastX = x; s_lastY = y;
        }
        if (s_looking) {

            const float dx = slack(x - s_lastX), dy = slack(y - s_lastY);
            s_lookX += dx; s_lookY += dy; s_walkX += dx; s_walkY += dy; s_lastX += dx; s_lastY += dy;
        }
        return 0;
    }
    s_looking = false; s_tapOn = -1; s_lookX = s_lookY = s_walkX = s_walkY = 0; s_lastX = x; s_lastY = y;
    if (y < BAR_Y + SLOT + 4) {
        const int i = (int)((x - BAR_X) / SLOT);
        if (i >= 0 && i < HOTBAR_SLOTS) s_tapOn = TAPS + i;
        else s_looking = true;
        return 0;
    }
    const int b = (int)((y - BTN_Y + 3) / BTN_STEP);
    if (x < btnX() - 4 || x >= btnX() + BTN_W + 4 + 12 * !g_ctrMirror || y < BTN_Y - 3 || b >= TAPS) { s_looking = true; return 0; }
    s_tapOn = s_heldBtn = b;
    return 0;
}

unsigned char* s_pixels = 0;
unsigned int s_clut[64] __attribute__((aligned(32)));
unsigned int s_version = 0;
const MapItemSavedData* s_shown = 0;
Texture s_paper, s_icons;
int s_art = 0;

MapItemSavedData* mapHere() {
    const Player* p = g_level.player;
    const int cx = (int)floorf(p->x / 256 + 0.5f), cz = (int)floorf(p->z / 256 + 0.5f);
    char id[48];
    snprintf(id, sizeof id, "map_3ds_%d_%d_%d", g_dimension, cx, cz);
    MapItemSavedData* d = g_level.getSavedData(id);
    if (!d) {
        d = new MapItemSavedData(id);
        d->setDirty();
        g_level.setSavedData(id, d);
    }
    d->scale = 1; d->x = cx * 256; d->z = cz * 256; d->dimension = (signed char)g_dimension;
    return d;
}

void drawMap() {
    if (!s_art) {
        s_art = textureLoad("data/images/misc/mapbg.png", &s_paper) && textureLoad("data/images/misc/mapicons.png", &s_icons) ? 1 : -1;
        s_pixels = (unsigned char*)memalign(32, 128 * 128);
        for (int i = 0; i < 64; i++) s_clut[i] = minimapLutEntry(i);
        dcacheFlush(s_clut, sizeof s_clut);
    }
    if (s_art < 0 || !s_pixels || !Item::items[ITEM_MAP]) return;
    MapItemSavedData* const d = mapHere();

    static float next = 0;
    const float now = gameSeconds();
    if (now >= next || now < next - 1) { next = now + 0.1f; ((MapItem*)Item::items[ITEM_MAP])->update(&g_level, g_level.player, d); }
    if (d != s_shown || d->colorsVersion != s_version) {
        memcpy(s_pixels, d->colors, 128 * 128);
        dcacheFlush(s_pixels, 128 * 128);
        s_shown = d; s_version = d->colorsVersion;
    }
    textureBindNoMip(&s_paper);
    spriteDraw(&s_paper, mapX(), MAP_Y, PAPER, PAPER, 0, 0, s_paper.realW, s_paper.realH, 0xFFFFFFFFu);
    textureBindLastBoundReset();
    g_renderer.StateSetTextureEnable(true);
    g_renderer.TextureSetPalette(s_clut, 64);
    g_renderer.TextureSetFormat(TEX_FMT_T8, 0, false);
    g_renderer.TextureSetLevel(0, 128, 128, 128, s_pixels);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_NEAREST, Renderer::TEXFILTER_NEAREST);
    g_renderer.StateSetTextureLodConst(0.0f);
    g_renderer.TextureFlush();
    const float mx = mapX() + 10, my = MAP_Y + 10;
    spriteDraw(&s_paper, mx, my, 128, 128, 0, 0, 128, 128, 0xFFFFFFFFu);
    textureBindLastBoundReset();

    const Player* p = g_level.player;
    float x = 64 + (p->x - d->x) / (1 << d->scale), y = 64 + (p->z - d->z) / (1 << d->scale);
    x = x < 0 ? 0 : x > 128 ? 128 : x; y = y < 0 ? 0 : y > 128 ? 128 : y;
    const float a = (p->yRot + 180) * 3.14159265f / 180;
    textureBindNoMip(&s_icons);
    spriteDrawRot(&s_icons, mx + x, my + y, cosf(a), sinf(a), -4, -4, 8, 8, 0, 0, 8, 8, 0xFFFFFFFFu);
}
}

void ctrFrameStart() {
    s_playing = s_playingNow; s_playingNow = false;
    s_pointer = s_pointerAsked; s_pointerAsked = false;
    s_inMenu = s_items = false; s_fit = 0;
    s_keyWas = s_key; s_key = 0; s_misplaced = false;
    ctrMeasure(0);
    ctrUi(CTR_TOP, -40, -16, 1);
}

void ctrMenuBegin(const void* key) {
    s_fit = &s_fits[key];
    s_key = key;
    s_inMenu = true;
    s_menu = placeOf(*s_fit);
    static const Fit none = { { 480, 272, 0, 0 } };
    *s_fit = none;
    s_before = ctrUi(s_menu.screen, s_menu.x, s_menu.y, s_menu.k);
    ctrMeasure(s_fit->box);
}
void ctrItemsScreen() { s_items = true; ctrWholeScreen(); }
void ctrWholeScreen() {
    ctrMeasure(0);
    if (s_fit) { s_fit->box[0] = CTR_X0; s_fit->box[1] = CTR_Y0; s_fit->box[2] = CTR_X0 + W; s_fit->box[3] = CTR_Y0 + H; }
}
void ctrMenuEnd() {
    ctrMeasure(0);

    if (s_fit && s_key != s_keyWas) {
        const CtrPlace p = placeOf(*s_fit);
        s_misplaced = p.x != s_menu.x || p.y != s_menu.y || p.k != s_menu.k;
    }
    s_inMenu = false;
    ctrUi(s_before.screen, s_before.x, s_before.y, s_before.k);
}
bool ctrMenuOn() { return s_inMenu; }
bool ctrItemsOn() { return s_items; }

void ctrMenuBottom(MenuState& s) {
    const CtrPlace was = ctrUi(CTR_BOTTOM, -80, -16, 1);
    if (!panoramaRender()) drawDirtBackground(s);
    ctrUi(was.screen, was.x, was.y, was.k);
}

void ctrGameBottom(MenuState& s) {
    Player* const p = g_level.player;
    if (!p || !p->inventory || !s.haveGui || !s.haveFont) return;
    s_playingNow = true;

    static int age = 0, slot = -1, held = -1;
    static bool popped = false;
    const bool landed = popped;
    popped = false;
    for (int i = 0; i < 9; i++) {
        const ItemInstance* const it = p->inventory->getItem(i);
        if (it && it->popTime > 0) popped = true;
    }
    if (s_playing && ++age < 8 && !popped && !landed && slot == p->inventory->selected && held == s_heldBtn) return;
    age = 0; slot = p->inventory->selected; held = s_heldBtn;
    const CtrPlace was = ctrUi(CTR_BOTTOM, 0, 0, 1);
    g_renderer.StateSetDepthTestEnable(false);
    ctrPanel(0, 0, 240);
    guiFill(0, 41, W, 199, 0xFF8B8B8Bu);
    ctrHotbar(s, 0, 0, p->inventory->selected);

    char at[48];
    snprintf(at, sizeof at, "X: %d, Y: %d, Z: %d", (int)floorf(p->x), (int)floorf(p->y - 1.62f), (int)floorf(p->z));
    guiFill(0, 52, W, 1, 0xFFB2B2B2u); guiFill(0, 53, W, 1, 0xFF8C8C8Cu);
    guiFill(0, 54, W, 24, 0xFF383838u);
    guiFill(0, 78, W, 1, CTR_DARK); guiFill(0, 79, W, 1, 0xFF727272u);
    ctrText(s, W / 2, 59, at, 0xFFFFFFFFu, W - 8, LCE_ALIGN_CENTRE);

    drawMap();
    for (int i = 0; i < TAPS; i++) {
        const float y = BTN_Y + i * BTN_STEP, cx = btnX() + BTN_W / 2, cy = y + BTN_H / 2;
        ctrBox(btnX(), y, BTN_W, BTN_H, i == s_heldBtn);
        if (i == TAP_PAUSE) { guiFill(cx - 10, cy - 12, 7, 24, 0xFF303030u); guiFill(cx + 3, cy - 12, 7, 24, 0xFF303030u); }
        else drawBlockIcon(i == TAP_CHEST ? 54 : 58, 0, cx - 16, cy - 16, 32);
    }
    g_renderer.StateSetDepthTestEnable(true);
    ctrUi(was.screen, was.x, was.y, was.k);
}

void ctrGameLook(float* x, float* y) {
    static float then = 0;
    const float now = nowSeconds(), k = 1 - expf((then - now) / 0.025f);
    then = now;
    const bool rest = fabsf(s_lookX) + fabsf(s_lookY) < 0.1f;
    *x = rest ? s_lookX : s_lookX * k; *y = rest ? s_lookY : s_lookY * k;
    s_lookX -= *x; s_lookY -= *y;
}

bool ctrGameWalk(unsigned char* x, unsigned char* y) {
    const float END = 40, far = sqrtf(s_walkX * s_walkX + s_walkY * s_walkY);
    s_lookX = s_lookY = 0;
    if (!s_looking || far < 4) return false;
    if (far > END) { s_walkX *= END / far; s_walkY *= END / far; }
    *x = (unsigned char)(128 + s_walkX * 127 / END); *y = (unsigned char)(128 + s_walkY * 127 / END);
    return true;
}
bool ctrPlaying() { return s_playing; }
bool ctrMenuJump() { return s_jump; }
bool ctrFrameUnseen() { return s_jump || s_misplaced; }
bool ctrTapped() { return s_tapped; }
int ctrDragRows(float* x, float* y) { const int r = s_dragRows; s_dragRows = 0; *x = s_pressX; *y = s_pressY; return r; }
void ctrDragTake() { s_long = true; }
bool inputTouchLast() { return s_stylus; }
bool inputTouchFocusShown() { return s_lit; }
void inputTouchClip(float x, float y, float w, float h, float up) {
    const int by = (int)floorf(up + 0.5f);
    g_renderer.UiShift(0, -by);
    g_renderer.StateSetScissor((int)x, (int)y + by, (int)w, (int)h);
    s_cutT = y; s_cutB = y + h; s_cutUp = (float)by;
}
void inputTouchClipEnd() {
    g_renderer.UiShift(0, 0);
    g_renderer.StateSetScissor(0, 0, 480, 272);
    s_cutT = -1e6f; s_cutB = 1e6f; s_cutUp = 0;
}
unsigned int ctrGameTaps() { const unsigned int a = s_acts; s_acts = 0; return a; }

void inputPcModal() { s_drawnN[s_cur] = 0; }
bool inputPcPointer(float* x, float* y) {
    s_pointerAsked = true;
    *x = s_mx; *y = s_my;
    return s_moved;
}

unsigned int ctrTouchFrame(bool down, int px, int py, bool keys) {
    if (g_renderer.FrameId() == s_frame) return s_out;
    s_frame = g_renderer.FrameId();
    const bool edge = down && !s_down, up = !down && s_down;
    s_down = down;
    const int last = s_cur;
    s_cur ^= 1;
    s_drawnN[s_cur] = 0;
    s_moved = false;
    s_lastSynth = s_jump ? 0 : s_synth;
    s_jump = false;
    s_synth = 0;
    s_tapped = false;
    slideFrame();
    if (keys && !down) s_lit = true;
    if (edge) s_stylus = true;
    else if (keys && !down && s_stylus) { s_stylus = s_clickPending = s_byTap = false; s_slideLeft = 0; s_tx = -1; s_grab = -1; }
    if (s_playing) {
        s_press = false; s_tx = -1;
        return s_out = gameTouch(down, edge, (float)px, (float)py);
    }
    s_heldBtn = s_tapOn = -1; s_acts = 0; s_looking = false; s_lookX = s_lookY = s_walkX = s_walkY = 0;
    if (down) {
        const float x = (px - s_menu.x) / s_menu.k, y = (py - s_menu.y) / s_menu.k;
        s_moved = edge || x != s_mx || y != s_my;
        s_mx = x; s_my = y;
    }
    if (edge) { slideAt(s_mx, s_my); s_press = true; s_dragged = false; s_pressX = s_mx; s_pressY = s_lastMy = s_rowY = s_my; s_downAt = nowSeconds(); }
    if (s_pointer) {
        s_tx = -1; s_grab = -1;
        if (edge) {
            s_long = false; s_dragRows = 0; s_lastMx = s_mx;
            if (sliding()) s_long = s_slideHeld = true;
            s_slideLeft = s_slideV = s_slideD = 0;
        }
        if (down && s_press && s_slideOn && s_slideSide && !s_slideHeld && !s_long && fabsf(s_mx - s_pressX) >= 6) s_long = s_slideHeld = true;
        if (s_slideHeld) s_slideD -= s_mx - s_lastMx;
        s_lastMx = s_mx;
        if (up && s_slideHeld) { s_slideHeld = false; s_slideLet = true; }
        if (down && s_press) {
            const float d = s_my - s_rowY, first = s_rowY == s_pressY ? CTR_CELL / 2 : CTR_CELL;
            if (fabsf(d) >= first) { s_dragRows += d > 0 ? -1 : 1; s_rowY += d > 0 ? first : -first; }
        }
        if (down && s_press && !s_long && nowSeconds() - s_downAt > 0.45f) { s_long = s_tapped = true; s_synth = BTN_SQUARE; }
        if (up && s_press && !s_long) { s_synth = menuFaceSwap(BTN_CROSS); s_tapped = true; }
    } else {

        const Widget* const w = s_drawn[last];
        const int n = s_drawnN[last];
        const float SLOP = 6;
        const float atY = s_my;
        if (edge || (up && !s_dragged)) reach(w, n);
        const int on = down || up ? hit(w, n, s_mx, s_my) : -1;
        if (edge) {
            s_pressOn = on; s_grab = -1; s_tx = -1; s_clickPending = false;
            if (sliding()) s_dragged = s_slideHeld = true;
            s_slideLeft = s_slideV = s_slideD = 0;
        }
        bool grab = false;
        if (down && s_press && !s_dragged && s_grab < 0) {
            const float dx = fabsf(s_mx - s_pressX), dy = fabsf(s_my - s_pressY);
            if (s_slideOn && dy >= SLOP && dy > dx) { s_dragged = s_slideHeld = true; s_tx = -1; s_clickPending = false; }
            else if (s_pressOn >= 0 && s_pressOn < n && w[s_pressOn].kind == PC_WIDGET_SLIDER)
                grab = !s_slideOn || dx >= SLOP || nowSeconds() - s_downAt > 0.2f;
        }
        if (s_slideHeld) s_slideD -= atY - s_lastMy;
        s_lastMy = atY;
        if (up && s_slideHeld) { s_slideHeld = false; s_slideLet = true; }
        const bool tap = up && s_press && !s_dragged && s_grab < 0 && on == s_pressOn;
        if (down) {
            const float mx = s_mx, my = s_my;
            if (s_grab < 0) reach(w, n);
            const int under = hit(w, n, s_mx, s_my);
            s_mx = mx; s_my = my;
            s_lit = s_press && !s_dragged && (s_grab >= 0 || grab || (under >= 0 && under == s_pressOn && w[under].kind != PC_WIDGET_TAB));
        } else if (up) s_lit = false;
        s_byTap = tap && on >= 0 && w[on].kind == PC_WIDGET_SLIDER ? true : s_byTap && !edge;
        if (grab || (tap && s_byTap)) s_grab = s_pressOn;
        if (((up && !s_byTap) || s_grab >= n) && s_grab >= 0) { s_grab = -1; s_tx = -1; }
        if (edge || tap || (down && s_grab >= 0 && s_moved)) s_jumpAt = nowSeconds();
        const bool start = grab || (tap && s_byTap);
        s_moved = edge && !s_dragged;
        if (s_grab >= 0) {
            const Widget& g = w[s_grab];
            s_mx = fmaxf(g.x, fminf(s_mx, g.x + g.w - 1));
            s_tx = s_mx; s_my = s_ty = (fmaxf(g.y, g.t) + fminf(g.y + g.h, g.b)) / 2;
        }
        if (tap && !n) s_synth = menuFaceSwap(BTN_CROSS);
        else menuMouse(w, n, down || s_byTap, start || (tap && !s_byTap), false);
        if (s_byTap && !start && !s_synth && !s_lastSynth) { s_byTap = false; s_grab = -1; s_tx = -1; }

        s_jump = s_tx >= 0 && (s_synth & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT)) && nowSeconds() - s_jumpAt < 0.5f;
        if (s_byTap && nowSeconds() - s_jumpAt >= 0.5f) { s_byTap = false; s_grab = -1; s_tx = -1; }
    }
    if (up) s_press = false;
    return s_out = s_synth;
}
