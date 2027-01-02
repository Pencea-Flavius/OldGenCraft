
#include "world/level/local_players.h"
#include "platform/dialog.h"
#include "client/gui/hud.h"
#if defined(PLATFORM_3DS)
#if PROF && defined(PLATFORM_3DS)
#include <3ds.h>
#endif
#include "render/c3d/ctr_screens.h"
#endif
#include "render/render_manager.h"
#include "platform/sys.h"
#include "platform/boot.h"
#include "client/achievements.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/game_hints.h"
#include <sys/stat.h>
#include "platform/input.h"
#if defined(REMOTE_POINTER)
#include "client/gui/ui_large.h"
#include "client/gui/screens/lce/lce_widgets.h"
#endif
#include <cstring>
#include <malloc.h>
#if defined(PLATFORM_3DS)
extern "C" unsigned long __ctru_linear_heap_size;
extern "C" void* linearMemAlign(size_t bytes, size_t align);
#endif
#include <cstdlib>
#include <cstdio>
#include <cmath>

#include "gpu/texture.h"
#include "gpu/sprite.h"
#include "client/texture_pack.h"
#include "gpu/font.h"
#include "platform/path.h"
#include "platform/power.h"
#include "util/sleep_trace.h"
#include "util/prof.h"
#include "platform/audio/sound.h"
#include "world/level/storage/worldlist.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/chunk/chunk_cache.h"
#include "world/level/storage/chunk_storage.h"
#include "world/level/tile/tile.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/lce/lce_theme.h"
#include "client/gui/screens/menu.h"
#include "client/gui/screens/skin_page.h"
#include "client/gui/screens/control_scheme.h"
#include "client/gui/screens/screen.h"
#include "client/gui/screens/panorama.h"
#include "client/gui/screens/world_icons.h"
#include "client/player/player.h"
#include "net/net_game.h"
#include "client/renderer/render.h"

#include "platform/time.h"
#include "world/level/level.h"
#include "world/entity/entity.h"
#include "world/level/storage/chunk_entities.h"
#include "world/entity/local_player.h"
#include "world/entity/item_entity.h"
#include "world/entity/entity_types.h"
#include "client/renderer/item_hand.h"

unsigned long long g_timeBootUs = 0;
float    g_gameSeconds = 0.0f;
bool     g_gameFrozen  = true;

namespace __gnu_cxx { void __verbose_terminate_handler() { abort(); } }

int g_pspIsGo = 0;

int g_onEmulator = 0;

unsigned char g_padRx = 128, g_padRy = 128;
int g_lowMemPsp  = 0;
int g_lowMemHeap = 0;
#if defined(PLATFORM_XBOX)
void* renderNvPoolAlloc(unsigned int bytes);
#endif
static void detectLowMemPsp(void) {
    enum { MAX_BLOCKS = 64 };
    void* blocks[MAX_BLOCKS];
    int n = 0;
    while (n < MAX_BLOCKS) { void* p = malloc(1024 * 1024); if (!p) break; blocks[n++] = p; }
    for (int i = 0; i < n; i++) free(blocks[i]);

    int stillFreeMB = (int)(sysFreeMem() / (1024u * 1024u));
    g_lowMemHeap = (n < 32);
    g_lowMemPsp  = (n + stillFreeMB) < 32;
#if defined(PLATFORM_ANDROID)
    extern bool androidLowMemory();
    if (androidLowMemory()) g_lowMemPsp = 1;
#endif
#if defined(PLATFORM_3DS)
    g_lowMemPsp = 0;
#endif

    if (g_lowMemPsp) g_windowBits = 3;

#if defined(PLATFORM_PS2)
    alignas(64) static unsigned char pool[9 << 20];
    chunkMeshPoolInit(pool, sizeof pool);
#else

#if defined(PLATFORM_PSP)
    const int poolMB = g_lowMemPsp ? (n >= 16 ? 6 : n - 10) : n >= 48 ? 20 : n - 28;
#elif defined(PLATFORM_GC)

    const int poolMB = 3;
#elif defined(PLATFORM_WII)
    const int poolMB = 24;
#elif defined(PLATFORM_XBOX)

    const int poolMB = 20;
#define poolAlloc(align, bytes) renderNvPoolAlloc(bytes)
#elif defined(PLATFORM_3DS)
    const int poolMB = (int)(__ctru_linear_heap_size >> 20) - 9;
#define poolAlloc(align, bytes) linearMemAlign(bytes, align)
#else
    const int poolMB = 0;
#endif
#if !defined(poolAlloc)
#define poolAlloc memalign
#endif
    if (poolMB >= 3) chunkMeshPoolInit(poolAlloc(64, (size_t)poolMB << 20), (unsigned)poolMB << 20);
#endif
    Entity::initPool(g_lowMemPsp != 0);
    chunkEntitiesInstall();
}

static volatile int g_exitRequested = 0;

static volatile int g_powerResumed = 0;

static unsigned int g_powerResumes = 0;

volatile int g_powerSuspended = 0;
static volatile int g_powerStickWait = 0;

struct FaultAge { unsigned int sig; float since; };
static bool faultFresh(FaultAge& a, unsigned int sig) {
    const float now = nowSeconds();
    if (sig != a.sig) { a.sig = sig; a.since = now; }
    return sig != 0 && now - a.since < 60.0f;
}

static void uiTopLeft(bool on) {
    int sx, sy;
    g_renderer.UiSpare(&sx, &sy);
    if (!on) { g_renderer.UiShift(0, 0); return; }
#if defined(PLATFORM_3DS)
    g_renderer.UiShift(32, 50); return;
#endif
    g_renderer.UiShift(-g_renderer.UiEdge(sx, 16), -g_renderer.UiEdge(sy, 16));
}

static float drawFaultCounters(MenuState& s, float ty) {
    extern unsigned int g_listPeakBytes, g_listOverruns;
    char buf[160];

    static FaultAge aCanary;
    if (faultFresh(aCanary, g_renderer.DebugCanaryBroken())) {
        std::snprintf(buf, sizeof(buf), "GE-LIST CANARY BROKEN +%u", g_renderer.DebugCanaryBroken() - 1);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF0000FFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_callCanaryBroken;
    static FaultAge aCall;
    if (faultFresh(aCall, g_callCanaryBroken)) {
        std::snprintf(buf, sizeof(buf), "GU-STATE LIST OVERRAN +%u", g_callCanaryBroken - 1);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF0000FFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_listBadFinish, g_listBadFinishSite;
    extern int g_listBadFinishRet;
    static FaultAge aFinish;
    if (faultFresh(aFinish, g_listBadFinish)) {
        static const char* kSite[] = { "?", "FRAME", "DIALOG", "RESUME", "PHOTO" };
        const unsigned si = (g_listBadFinishSite < 5u) ? g_listBadFinishSite : 0u;
        std::snprintf(buf, sizeof(buf), "GE-LIST BAD FINISH %u @%s 0x%08X slp%u",
                      g_listBadFinish, kSite[si], (unsigned)g_listBadFinishRet,
                      g_powerResumes);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF5050FFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_guStompPhase, g_guStompWhat, g_guStompCount, g_guRepairCount;
    static FaultAge aStomp;
    if (faultFresh(aStomp, g_guStompCount ? g_guStompCount : g_guStompPhase)) {
        static const char* kPhase[] = { "?", "START", "TERRAIN", "WATER",
                                        "ENTITY", "2D", "PHOTO" };
        const unsigned ph = (g_guStompPhase < 7u) ? g_guStompPhase : 0u;
        std::snprintf(buf, sizeof(buf), "GU-GLOBALS STOMPED @%s w%u x%u",
                      kPhase[ph], g_guStompWhat, g_guStompCount);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF0000FFu, 1.0f);
        ty += 12.0f;
    }
    static FaultAge aRepair;
    if (faultFresh(aRepair, g_guRepairCount)) {
        std::snprintf(buf, sizeof(buf), "GU-GLOBALS REPAIRED %u", g_guRepairCount);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF5050FFu, 1.0f);
        ty += 12.0f;
    }
    static FaultAge aOverrun;
    if (faultFresh(aOverrun, g_listOverruns)) {
        std::snprintf(buf, sizeof(buf), "GE-LIST %uK/512K OVERRUN", g_listPeakBytes / 1024);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF5050FFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_postLate;
    static FaultAge aLate;
    if (faultFresh(aLate, g_postLate)) {
        std::snprintf(buf, sizeof(buf), "POST LATE %u", g_postLate);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF50FFFFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_vcSameRefresh, g_vcDrops;
    extern int g_vcLast, g_vcMin, g_vcMax;
    static FaultAge aPresent;
    if (faultFresh(aPresent, g_vcSameRefresh)) {
        std::snprintf(buf, sizeof(buf), "PRESENT x2/REFRESH %u  d=%d %d..%d  drop %u",
                      g_vcSameRefresh, g_vcLast, g_vcMin, g_vcMax, g_vcDrops);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF50FFFFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_musCutShort, g_musCutLeftMs, g_musLoopStops;
    static FaultAge aMusic;
    if (faultFresh(aMusic, g_musCutShort)) {
        std::snprintf(buf, sizeof(buf), "MUSIC CUT %u  owed %ums  LOOP %u",
                      g_musCutShort, g_musCutLeftMs, g_musLoopStops);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF50FFFFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_frameAllocFails, g_frameAllocListFails, g_frameAllocNull;
    static FaultAge aScratch;
    if (faultFresh(aScratch, g_frameAllocFails)) {

        std::snprintf(buf, sizeof(buf), "GU-SCRATCH FULL %u LIST %u NULL %u",
                      g_frameAllocFails, g_frameAllocListFails, g_frameAllocNull);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF50FFFFu, 1.0f);
        ty += 12.0f;
    }

#if MESH_RESERVE_CHECK
    extern unsigned int g_sinkOverruns;
    static FaultAge aSink;
    if (faultFresh(aSink, g_sinkOverruns)) {
        std::snprintf(buf, sizeof(buf), "MESH RESERVE %u", g_sinkOverruns);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF0000FFu, 1.0f);
        ty += 12.0f;
    }
#endif

    extern unsigned int g_deferStalls;
    static FaultAge aDefer;
    if (faultFresh(aDefer, g_deferStalls)) {
        std::snprintf(buf, sizeof(buf), "GU-DEFER LOST %u", g_deferStalls);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF50FFFFu, 1.0f);
        ty += 12.0f;
    }
    extern unsigned int g_drawLiveHits, g_drawLiveDrv;
    static FaultAge aDrawLive;
    if (faultFresh(aDrawLive, g_drawLiveHits)) {

        std::snprintf(buf, sizeof(buf), "DRAW-LIVE %u/%u", g_drawLiveHits, g_drawLiveDrv);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF50FFFFu, 1.0f);
        ty += 12.0f;
    }
    extern unsigned int g_textureBindFailures;
    static FaultAge aTexBind;
    if (faultFresh(aTexBind, g_textureBindFailures)) {
        std::snprintf(buf, sizeof(buf), "TEX FAIL %u", g_textureBindFailures);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF5050FFu, 1.0f);
        ty += 12.0f;
    }

    extern unsigned int g_textureLoadFailures;
    extern const char*  g_textureFailReason;
    extern char g_textureLastFailed[80];
    static FaultAge aTexLoad;
    if (faultFresh(aTexLoad, g_textureLoadFailures)) {
        const char* base = std::strrchr(g_textureLastFailed, '/');

        extern unsigned int g_textureFailHeapBig, g_textureFailHeapUsed;

        std::snprintf(buf, sizeof(buf), "TEX LOAD FAIL x%u: %s  %.32s  heap big %uK used %uK",
                      g_textureLoadFailures, g_textureFailReason,
                      base ? base + 1 : g_textureLastFailed,
                      g_textureFailHeapBig / 1024, g_textureFailHeapUsed / 1024);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF5050FFu, 1.0f);
        ty += 12.0f;
    }

    extern World g_world;
    static FaultAge aOom;
    if (faultFresh(aOom, g_blockOomDrops + g_world.lightOomDrops)) {
        std::snprintf(buf, sizeof(buf), "STORAGE OOM block %u light %u",
                      g_blockOomDrops, g_world.lightOomDrops);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF4040FFu, 1.0f);
        ty += 12.0f;
    }
    extern bool g_haveTerrain, g_worldBuilt;
    if (g_worldBuilt && !g_haveTerrain) {
        fontDrawTextShadow(&s.font, 10, ty,
                           "NO TERRAIN ATLAS (data/images/terrain.png)",
                           0xFF5050FFu, 1.0f);
        ty += 12.0f;
    }
    return ty;
}

void appRequestExit() { g_exitRequested = 1; }

static void onSystemExit() { g_exitRequested = 1; }
static void onSystemSuspend() { g_powerSuspended = 1; g_powerStickWait = 0; }
static void onSystemResume() { g_powerResumed = 1; }

static bool loadTex(Texture* out, const char* rel) {
    return textureLoad(assetPath(rel), out) || textureLoad(rel, out);
}

static bool loadTex16(Texture* out, const char* rel, int psm) {
    return textureLoad16(assetPath(rel), out, psm) || textureLoad16(rel, out, psm);
}

static bool loadTexVram(Texture* out, const char* rel, int psm) {
    return textureLoadVram(assetPath(rel), out, psm) || textureLoadVram(rel, out, psm);
}

const Font* g_uiFont = 0;

static bool loadFnt(Font* out, const char* rel) {
    return fontLoad(assetPath(rel), out) || fontLoad(rel, out);
}

World g_world;
bool  g_worldBuilt = false;

#include "world/level/level.h"
Level g_level(&g_world);

#include "world/difficulty.h"
int g_difficulty = Difficulty::NORMAL;

#include "world/item/item.h"

#define MEM_OVERLAY 0

#if defined(PLATFORM_PC)
#include <unistd.h>
#include <SDL2/SDL.h>

static const char* s_showcaseOut = 0;
static bool s_showcasePlay = false;
static float s_showcaseCam[6] = { 1.69f, 12.04f, -3.62f, 0.46f, -33.58f, 69.52f };
static bool showcaseFrame() {
    if (!(s_showcaseOut || s_showcasePlay) || !g_worldBuilt || !g_level.player) return false;
    static int frames = 0;
    if (!s_showcaseOut) {
        extern float g_fovOverride;
        g_fovOverride = s_showcaseCam[5];
        LocalPlayer* p = g_level.player;
        if (frames++ == 0) {
            g_world.dayTime = 6000;
            p->moveTo(s_showcaseCam[0], s_showcaseCam[1], s_showcaseCam[2], s_showcaseCam[3], s_showcaseCam[4]);
            p->flying = true;
        }

        static int overlayA = -1;
        if (overlayA < 0) {
            const char* o = getenv("MCPSP_SHOWCASE_OVERLAY");
            overlayA = o ? atoi(o) & 255 : 128;
        }
        if (const int w = inputPcWheel()) {
            overlayA += 32 * w;
            overlayA = overlayA < 0 ? 0 : overlayA > 255 ? 255 : overlayA;
        }

        static float ox = 0, oy = 32, ow = 480;
        {
            const Uint8* k = SDL_GetKeyboardState(0);
            const float step = k[SDL_SCANCODE_LSHIFT] ? 4.0f : 0.5f;
            if (k[SDL_SCANCODE_J]) ox -= step;
            if (k[SDL_SCANCODE_L]) ox += step;
            if (k[SDL_SCANCODE_I]) oy -= step;
            if (k[SDL_SCANCODE_K]) oy += step;
            if (k[SDL_SCANCODE_U]) { ow -= 2 * step; ox += step; oy += step / 2; }
            if (k[SDL_SCANCODE_O]) { ow += 2 * step; ox -= step; oy -= step / 2; }
            if (ow < 60) ow = 60;
        }
        static Texture ref;
        static int haveRef = -1;
        if (haveRef < 0) haveRef = textureLoad("../lce-ui-psp/art/pieces/DefaultPack_Comparison.png", &ref);
        if (const Texture* t = overlayA && haveRef ? &ref : 0) {
            g_renderer.StateSetBlendEnable(true);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
            textureBind(t);
            spriteDraw(t, ox, oy, ow, ow / 2, 0, 0, (float)t->realW, (float)t->realH,
                       ((unsigned)overlayA << 24) | 0xFFFFFFu);
        }
        if (frames % 30 == 0) {
            printf("cam %.2f,%.2f,%.2f,%.1f,%.1f,%.0f  crop %.1f,%.1f,%.1f\n", p->x, p->y - p->heightOffset, p->z,
                   p->yRot, p->xRot, s_showcaseCam[5], ox, oy, ow);
            fflush(stdout);
        }
        return false;
    }
    extern int g_hideGui, g_displayHand, g_viewBobbing;
    g_hideGui = 1; g_displayHand = 0; g_viewBobbing = 0;
    g_world.dayTime = 6000;
    extern float g_fovOverride;
    g_fovOverride = s_showcaseCam[5];
    LocalPlayer* p = g_level.player;
    p->moveTo(s_showcaseCam[0], s_showcaseCam[1], s_showcaseCam[2], s_showcaseCam[3], s_showcaseCam[4]);
    p->xd = p->yd = p->zd = 0;
    if (++frames < 150) return false;

    static FILE* batch = 0;
    static bool batchTried = false;
    static char batchOut[320];
    static int hold = -1;
    if (!batchTried) {
        batchTried = true;
        if (const char* b = getenv("MCPSP_SHOWCASE_BATCH")) batch = fopen(b, "r");
    }
    if (batch) {
        if (hold == 0) {
            g_renderer.FinishFrame();
            g_renderer.ScreenshotPng(batchOut, 1);
        }
        if (hold <= 0) {
            float* c = s_showcaseCam;
            if (fscanf(batch, "%f,%f,%f,%f,%f,%f %319s", &c[0], &c[1], &c[2], &c[3], &c[4], &c[5], batchOut) != 7) {
                printf("showcase: batch done\n");
                fflush(stdout);
                _exit(0);
            }
            hold = 3;
        }
        hold--;
        return false;
    }
    g_renderer.FinishFrame();
    const bool ok = g_renderer.ScreenshotPng(s_showcaseOut, 1);
    printf("showcase: %s %s\n", ok ? "wrote" : "could not write", s_showcaseOut);
    fflush(stdout);
    _exit(ok ? 0 : 1);
}
#endif

#if defined(PLATFORM_GC)
#include "platform/gc/gc.h"
#include "client/gui/screens/lce/lce_assets.h"
#include "client/gui/hud.h"

static void drawCardBusy() {
    static bool was = false;
    const bool busy = cardBusy();
    if (busy) {
        int sx, sy;
        g_renderer.UiSpare(&sx, &sy);
        lceSaveIcon(584.0f - LCE_SAVE_ICON_W - sx, 36.0f - sy, 2, nowSeconds());
    } else if (was && cardFailed())
        hudChatMessage("Not everything could be saved. Is the Memory Card full, or was it taken out?");
    was = busy;
}
#endif

bool minecraftFilesMissing();
Screen& missingFilesScreen(MenuState& s);

#if MAX_LOCAL_PLAYERS > 1
extern int g_splitVertical;

static bool splitNow() {
    extern bool g_photoPending;
    return g_level.localCount() > 1 && g_worldBuilt && !g_saveRequested && !g_photoPending &&
           !gameProgressScreenUp() && !gameSettling();
}

void gameTimerReset();
void optionsFpsCap(bool two);
void optionsViewDist(bool two);
static int s_wide = -1;
static bool wideOpen() {
    extern bool g_optionsOpen;
    if (!splitNow()) return false;
    if (g_endPoemOpen) return true;
    return g_optionsOpen && (g_lce.screen == LCE_HOWTOPAGE || g_lce.screen == LCE_ACHIEVEMENTS ||
                             skinPageIsOpen() || controlsPageIsOpen());
}

bool playerInHalf() { return splitNow() && menuOskPlayer() < 0 && s_wide < 0; }

static float s_fps = 0.0f;
static void splitDraw(MenuState& s, int slot, float fps) {
    extern int g_showFps, g_showCoords, g_hideGui;
    g_level.setCurrentPlayer(slot);
    g_renderer.ViewSet(slot, g_level.localCount(), g_splitVertical != 0);
#if SPLIT_SCREEN
    g_renderer.StateSetClearColour(g_clearColorNow);
#endif
    g_renderer.Clear(Renderer::CLEAR_COLOUR);
    gameRender(s);
    g_renderer.SetupOrtho2D();
    g_renderer.StateSetDepthTestEnable(false);
    const bool typing = menuOskPlayer() == slot || slot == s_wide;
    Screen* over = typing ? 0 : overlayScreen();
    if (!g_hideGui && !over && !typing) {
        float ty = 10.0f;
        char buf[48];
        uiTopLeft(true);
        if (g_showFps && !slot) {
            std::snprintf(buf, sizeof(buf), "FPS: %d", (int)(fps + 0.5f));
            fontDrawTextShadow(&s.font, 10, ty, buf, 0xFFE0E0E0u, 1.0f);
            ty += 12.0f;
        }
        if (g_showCoords) {
            const LocalPlayer* p = g_level.player;
            std::snprintf(buf, sizeof(buf), "X %d  Y %d  Z %d", (int)floorf(p->x) - dimShiftX(g_dimension), (int)floorf(p->y - 1.62f), (int)floorf(p->z));
            fontDrawTextShadow(&s.font, 10, ty, buf, 0xFFE0E0E0u, 1.0f);
        }
        uiTopLeft(false);
    }
    if (over) { guiLargeUpdate(); guiLargeDraw(true); over->render(s); guiLargeDraw(false); }
    if (s_wide < 0) gameHintsDraw(s);
    if (!slot) {
        guiLargeDraw(true);
        hintsDraw(s);
        guiLargeDraw(false);
        achievementsToastDraw(s);
    }
#if defined(REMOTE_POINTER)
    if (playerInHalf()) lcePointerDraw();
#endif
    g_renderer.StateSetDepthTestEnable(true);
}

bool splitDrawAll(MenuState& s) {
    if (s.screen != SCREEN_GAME || !splitNow()) return false;
    const int me = g_level.currentPlayerIdx();
    extern int g_hideGui;
    const int hidden = g_hideGui;
    if (s_wide >= 0) g_hideGui = 1;
    for (int p = 0; p < g_level.localCount(); p++) splitDraw(s, p, s_fps);
    g_hideGui = hidden;
    g_level.setCurrentPlayer(me);
    g_renderer.ViewSet(0, 1, false);
    return true;
}
#endif

static unsigned int s_lastBtn = 0;
PLAYER_STATE(s_lastBtn)
static bool playerInputFrame(MenuState& s, int slot) {
    InputPad pad;
    inputPeekPlayer(slot, &pad);

    {
        const int scheme = controlSchemeActive();
        if ((controlSchemeIsPad(scheme) || scheme == SCHEME_VITA) && !pad.rx && !pad.ry) pad.rx = 1;
    }
    { extern unsigned char g_padRx, g_padRy; g_padRx = pad.rx; g_padRy = pad.ry; }

    controlSchemeNotePad(pad.buttons, pad.rx, pad.ry);
    pad.buttons = controlSchemeStickFilter(pad.buttons, pad.rx, pad.ry);

    inputStripSystem(&pad);
    unsigned int currentBtn = pad.buttons;

    extern bool g_invOpen, g_creativeOpen, g_chestOpen, g_furnaceOpen, g_craftOpen, g_tradingOpen;
    extern bool g_paused, g_optionsOpen, g_gameInfoOpen;
    bool inGameMenu = g_invOpen || g_creativeOpen || g_chestOpen || g_furnaceOpen || g_craftOpen ||
                      g_tradingOpen || LceContainerScreen::s_open ||
                      g_paused || g_optionsOpen || g_gameInfoOpen;

    if (menuScreen(s.screen) || (inGameMenu && !lcePointerScreenUp())) {

        const int DZ = 48;
        if (pad.lx < 128 - DZ) currentBtn |= BTN_LEFT;
        if (pad.lx > 128 + DZ) currentBtn |= BTN_RIGHT;
        if (pad.ly < 128 - DZ) currentBtn |= BTN_UP;
        if (pad.ly > 128 + DZ) currentBtn |= BTN_DOWN;
    }

    unsigned int pressed = currentBtn & ~s_lastBtn;

    g_heldButtons = currentBtn;
    s_lastBtn = currentBtn;
#if defined(PLATFORM_3DS)
    if (ctrMenuJump()) s_lastBtn &= ~(BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT);
#endif

    unsigned int repeat = 0;
    {
        static const unsigned int RDIRS = BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT;
        static unsigned int s_lastDirs = 0;
        PLAYER_STATE(s_lastDirs)
        static unsigned int s_holdUs[4] = {0,0,0,0}, s_repUs[4] = {0,0,0,0};
        PLAYER_STATE(s_holdUs) PLAYER_STATE(s_repUs)
        const unsigned int dirs[4] = {BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT};
        unsigned int nowUs = sysTimeUs();
        for (int i = 0; i < 4; i++) {
            if (currentBtn & dirs[i]) {
                if (!(s_lastDirs & dirs[i])) { s_holdUs[i] = nowUs; s_repUs[i] = nowUs; }
                else if (nowUs - s_holdUs[i] >= 350000 && nowUs - s_repUs[i] >= 80000) {
                    repeat |= dirs[i]; s_repUs[i] = nowUs;
                }
            }
        }
        s_lastDirs = currentBtn & RDIRS;
    }

    if (menuOskUpdate(s)) return false;
#if defined(PLATFORM_PSP)
    if (menuWifiUpdate(s, pressed)) return false;
#endif

    const unsigned int NAV = BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT
                           | BTN_LTRIGGER | BTN_RTRIGGER;
    bool navOnly = pressed && (pressed & ~NAV) == 0;
    unsigned int sigBefore = menuSelectionSig(s);
    unsigned int optBefore = optionsValueSig();
    AppScreen screenBefore = s.screen;

    unsigned int pMenu = pressed | repeat;
    if (Screen* cur = menuScreen(s.screen)) {

        cur->handleInput(s, menuFaceSwap(controlSchemeMenuAlias(pMenu)),
                         menuFaceSwap(controlSchemeMenuAlias(pad.buttons)));
    } else {

        profBegin(PROF_XUPDATE);
        gameUpdate(s, inGameMenu ? pMenu
                   : (pressed | (repeat & (BTN_LEFT | BTN_RIGHT))), pad);
        profEnd(PROF_XUPDATE);
    }

    if (pressed && (screenBefore != SCREEN_GAME || g_optionsOpen) &&
        (!navOnly || menuSelectionSig(s) != sigBefore)) {
        const unsigned int m = menuFaceSwap(controlSchemeMenuAlias(pressed));
        const bool options = g_optionsOpen;
        if (navOnly)
            uiSound(options && optionsValueSig() != optBefore ? UI_SFX_SCROLL : UI_SFX_FOCUS);
        else if (m & BTN_CIRCLE)
            uiSound(UI_SFX_BACK);
        else
            uiSound(UI_SFX_PRESS);
    }
    return true;
}

int main(int argc, char* argv[]) {
    Item::initItems();
    Tile::staticCtor();
    platformBoot();
    platformSetupCallbacks(onSystemExit, onSystemSuspend, onSystemResume);

    powerHoldInit();
#if defined(PLATFORM_PS2)
    pathInit(ps2StorageBoot(argc > 0 ? argv[0] : 0));
#else
    pathInit(argc > 0 ? argv[0] : 0);
#endif
    savePathInit();
#if defined(PLATFORM_PC)
    if (const char* pack = getenv("MCPSP_TEXTURE_PACK")) textureSetPack(pack);
    s_showcaseOut = getenv("MCPSP_SHOWCASE");
    s_showcasePlay = getenv("MCPSP_SHOWCASE_PLAY") != 0;
    if (const char* cam = getenv("MCPSP_SHOWCASE_CAM"))
        sscanf(cam, "%f,%f,%f,%f,%f,%f", &s_showcaseCam[0], &s_showcaseCam[1], &s_showcaseCam[2],
               &s_showcaseCam[3], &s_showcaseCam[4], &s_showcaseCam[5]);
    if (s_showcaseOut || s_showcasePlay)
        for (int i = 0; i < 256; i++) if (Tile::tiles[i]) Tile::tiles[i]->lightEmission = 0;
    if (s_showcaseOut || s_showcasePlay)
        Tile::tiles[BLOCK_LAVA]->lightBlock = Tile::tiles[BLOCK_CALM_LAVA]->lightBlock = 0;
#endif

    detectLowMemPsp();
    platformDetect(&g_pspIsGo, &g_onEmulator);
    soundInit();
    optionsLoad();

    inputInit();

    g_renderer.Initialise();

    static MenuState s;

    int bootStep = 0;
    const auto bootLoad = [](int step) {
    switch (step) {
    case 0: {
    s.haveFont         = loadFnt(&s.font, "data/images/font/default8.png");
    g_uiFont           = s.haveFont ? &s.font : 0;
    } break;
    case 1: {

    s.haveGui          = loadTexVram(&s.guiAtlas, "data/images/gui/gui_game.png", TEX_FMT_8888);
    } break;
    case 2: {

#if defined(PLATFORM_WII)
    g_btnIconsHave     = loadTexVram(&g_btnIcons, "data/images/gui/tooltips_wii.png", TEX_FMT_5551);
#elif defined(PLATFORM_3DS)
    g_btnIconsHave     = loadTexVram(&g_btnIcons, "data/images/gui/tooltips_3ds.png", TEX_FMT_5551);
#elif defined(PLATFORM_XBOX)
    g_btnIconsHave     = loadTexVram(&g_btnIcons, "data/images/gui/tooltips_xbox.png", TEX_FMT_5551);
#elif defined(PLATFORM_TV)
    g_btnIconsHave     = loadTexVram(&g_btnIcons, "data/images/gui/tooltips_ps2.png", TEX_FMT_5551);
#else
    g_btnIconsHave     = loadTexVram(&g_btnIcons, "data/images/gui/tooltips.png", TEX_FMT_5551);
#endif
    } break;
    case 3: {

    extern bool g_haveGuiBlocks;
    extern Texture g_guiBlocks;
    if (!g_haveGuiBlocks)
        g_haveGuiBlocks = loadTexVram(&g_guiBlocks, "data/images/gui/gui_blocks.png", TEX_FMT_5551);
    } break;
    case 4: {

#if defined(PLATFORM_TV)

#if defined(PLATFORM_GC)
    s.haveLogo         = loadTex16(&s.logo, "data/images/gui/title_gc.png", TEX_FMT_8888);
#elif defined(PLATFORM_WII)
    s.haveLogo         = loadTex16(&s.logo, "data/images/gui/title_wii.png", TEX_FMT_8888);
#elif defined(PLATFORM_XBOX)
    s.haveLogo         = loadTex16(&s.logo, "data/images/gui/title_xbox.png", TEX_FMT_8888);
#else
    s.haveLogo         = loadTex16(&s.logo, "data/images/gui/title_ps2.png", TEX_FMT_8888);
#endif
#elif defined(PLATFORM_ANDROID)
    extern float glesUiScale();
    s.haveLogo         = loadTex16(&s.logo, glesUiScale() > 2 ? "data/images/gui/title_android.png" : "data/images/gui/title_android_small.png", TEX_FMT_8888);
#elif defined(PLATFORM_3DS)
    s.haveLogo         = loadTex16(&s.logo, "data/images/gui/title_3ds.png", TEX_FMT_8888);
#else
    s.haveLogo         = loadTex16(&s.logo, "data/images/gui/title.png", TEX_FMT_8888);
#endif
    } break;
    case 5: {
    s.haveBg           = loadTex(&s.dirtBg, "data/images/gui/background.png");
    } break;
    case 6: {

    s.haveDefaultWorld = loadTex16(&s.defaultWorld, "data/images/gui/default_world.png", TEX_FMT_8888);
    } break;
    case 7: {

    loadCharIfNeeded();
    } break;
    case 8: {

    itemHandLoadMapAssets();
    } break;
    default: return false;
    }
    return true;
    };

    if (minecraftFilesMissing()) {
        bootLoad(0); bootLoad(1); bootLoad(4);
        Screen& missing = missingFilesScreen(s);
        while (!g_exitRequested) {
            platformKeepAwake();
            if (!g_renderer.StartFrame(0xFF202020u)) continue;
            g_renderer.SetupOrtho2D();
            missing.render(s);
            g_renderer.EndFrame();
        }
    }

    static const float INTRO_WHITE    = 0.9f;
    static const float INTRO_FADE_IN  = 0.7f;
    static const float INTRO_HOLD     = 1.1f;
    static const float INTRO_FADE_OUT = 0.7f;
    static const float INTRO_GAP      = 0.3f;

    static const char* const kIntroLogos[] = {
        "data/images/logo.png", "data/images/logo_4j.png", "data/images/logo_esrb.png",
    };

    bool introSkip = false;
    unsigned int introHeld = ~0u;
    for (int li = 0; li < 3 && !g_exitRequested && !introSkip; li++) {
        const float introWhite = li == 0 ? INTRO_WHITE : INTRO_GAP;
        const float introDarkAt = introWhite + INTRO_FADE_IN + INTRO_HOLD;
        const float introEnd    = introDarkAt + INTRO_FADE_OUT;
        Texture mojangSplash;
        if (loadTex(&mojangSplash, kIntroLogos[li])) {
#if defined(PLATFORM_WII)

            const int under = mojangSplash.realH + 4, rowBytes = mojangSplash.texW * 4;
            if (under < mojangSplash.texH)
                memset((unsigned char*)mojangSplash.data + under * rowBytes, li + 1, (mojangSplash.texH - under) * rowBytes);
#endif
            const float startTime = nowSeconds();
            while (!g_exitRequested) {
                const float t = nowSeconds() - startTime;
                if (t >= introEnd) break;

                const unsigned int ground = 0xFFFFFFFFu;
                float dark = 0.0f;
                if (t > introDarkAt) {
                    dark = (t - introDarkAt) / INTRO_FADE_OUT;
                    if (dark > 1.0f) dark = 1.0f;
                }

                platformKeepAwake();
                if (!g_renderer.StartFrame(ground)) continue;
                g_renderer.SetupOrtho2D();
                g_renderer.StateSetDepthTestEnable(false);

                g_renderer.StateSetBlendEnable(true);
                g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);

                float scaleW = 480.0f / mojangSplash.realW;
                float scaleH = 272.0f / mojangSplash.realH;
                float scale  = (scaleW < scaleH) ? scaleW : scaleH;
                float w = mojangSplash.realW * scale, h = mojangSplash.realH * scale;
                float x = (480.0f - w) / 2.0f,        y = (272.0f - h) / 2.0f;

                float a = 0.0f;
                if (t >= introWhite)   a = (t - introWhite) / INTRO_FADE_IN;
                if (a > 1.0f)           a = 1.0f;
                a *= (1.0f - dark);
                InputPad splashPad;
                inputRead(&splashPad);
                introSkip = (splashPad.buttons & ~introHeld & (BTN_CROSS | BTN_CIRCLE)) != 0;
                introHeld = splashPad.buttons;
                if (introSkip) a = 0.0f;
                if (a > 0.0f) {
                    const unsigned int al = (unsigned int)(255.0f * a);
                    textureBind(&mojangSplash);

                    g_renderer.UiFill(true);
                    int spareX, spareY;
                    g_renderer.UiSpare(&spareX, &spareY);
                    if (spareX || spareY)
                        g_renderer.StateSetTextureFilter(Renderer::TEXFILTER_LINEAR, Renderer::TEXFILTER_LINEAR);
                    spriteDraw(&mojangSplash, x, y, w, h,
                               0, 0, mojangSplash.realW, mojangSplash.realH,
                               (al << 24) | 0x00FFFFFFu);
                    g_renderer.UiFill(false);
                }
                g_renderer.EndFrame();

                panoramaSetLoaded(true);
#if defined(PLATFORM_3DS)
                if (t > 0.1f && (a <= 0.0f || a >= 1.0f) && bootLoad(bootStep)) bootStep++;
#endif

                if (introSkip) break;
            }
            textureFree(&mojangSplash);
        }
    }
    panoramaLoadAllIfWanted();

    while (bootLoad(bootStep)) bootStep++;
    texturePackSelfTest();

    worldListScan(&s.worlds);
    s.screen = SCREEN_LCE;
    s.worldSelected = 0;

    lceOpen(s, LCE_SAVEMESSAGE, false);
    s.statusMsg[0] = '\0';
#if defined(PLATFORM_PC)
    if ((s_showcaseOut || s_showcasePlay) && !lceStartShowcase(g_lce)) {
        printf("showcase: no data/showcase/showcase.dat (tools/build_pack_showcase.py)\n");
        return 1;
    }
#endif

    InputPad initPad;
    inputRead(&initPad);
    s_lastBtn = initPad.buttons;

#if defined(PLATFORM_PC) && !defined(PLATFORM_ANDROID)

    for (int i = 1; i < argc; i++) {
        const int port = i + 1 < argc ? atoi(argv[argc > i + 2 && !strcmp(argv[i], "--join") ? i + 2 : i + 1]) : 0;
        if (!strcmp(argv[i], "--host")) netHostOpen(port > 0 && port < 65536 ? port : NET_PORT);
        else if (!strcmp(argv[i], "--join") && i + 1 < argc) {
            char to[40];
            snprintf(to, sizeof to, "%s:%d", argv[i + 1], argc > i + 2 && port > 0 && port < 65536 ? port : NET_PORT);
            netJoinAddress(to);
        }
        else if (!strcmp(argv[i], "--world") && i + 1 < argc)
            for (int k = 0; k < s.worlds.count; k++)
                if (!strcmp(s.worlds.names[k], argv[i + 1])) { s.worldSelected = k; s.screen = SCREEN_GAME; }
    }
#endif

    float fps = 0.0f;
    float fpsLastTime = nowSeconds();
    int fpsFrames = 0;

    while (!g_exitRequested) {
        guiLargeUpdate();

        if (g_powerResumed) {
            g_powerResumed = 0;
            g_powerResumes++;
            sleepTraceWake();

            g_renderer.ResumeFromSleep();
            sleepTrace("wake: gu resumed");
            chunkStorageDropOpenFiles();
            sleepTrace("wake: region files dropped");

            extern bool g_worldBuilt, g_paused, g_optionsOpen;
            if (g_worldBuilt && !g_optionsOpen) g_paused = true;
            soundPowerResume();
            sleepTrace("wake: sound resumed");
            g_powerStickWait = 1;
            platformKeepAwake();
        }

        if (g_powerStickWait && g_powerStickWait++ < 300) {
            if (platformStorageReady(savePath(""))) g_powerStickWait = 300;
        }
        if (g_powerStickWait >= 300) { g_powerStickWait = 0; g_powerSuspended = 0; sleepTrace("wake: stick back"); }
        {
            extern bool g_worldBuilt, g_paused;
            sleepTraceFrame(g_worldBuilt && !g_paused);
            if (sleepTraceWindow()) sleepTrace("--- frame top");
        }

        float now = nowSeconds();

        if (now - fpsLastTime >= 1.0f) {
            fps = fpsFrames / (now - fpsLastTime);
#if MAX_LOCAL_PLAYERS > 1
            s_fps = fps;
#endif
            fpsFrames = 0;
            fpsLastTime = now;
        }

        platformKeepAwake();

        netPump(s);
        bool keyboard = false;
        int typing = menuOskPlayer();
#if MAX_LOCAL_PLAYERS > 1
        const int wideWas = s_wide;
        if (s_wide >= 0 && !splitNow()) s_wide = -1;
        if (s_wide > 0 && !inputSecondPad()) {
            g_level.setCurrentPlayer(s_wide);
            if (Screen* over = overlayScreen()) over->handleInput(s, BTN_CIRCLE, 0);
            if (!wideOpen()) s_wide = -1;
            g_level.setCurrentPlayer(0);
        }
        if (s_wide >= 0) { typing = s_wide; gameTimerReset(); }
        optionsFpsCap(g_worldBuilt && g_level.localCount() > 1);
        optionsViewDist(g_level.playerCount > 1 || g_netClient);
#endif
        for (int slot = 0; !keyboard && (slot == 0 || slot < g_level.localCount()); slot++) {
            if (typing >= 0 && slot != typing) continue;
            g_level.setCurrentPlayer(slot);
            keyboard = !playerInputFrame(s, slot);
#if MAX_LOCAL_PLAYERS > 1
            const bool wide = g_level.localCount() > 1 && wideOpen();
            if (wide) { s_wide = typing = slot; }
            else if (s_wide == slot) s_wide = -1;
#endif
        }
        g_level.setCurrentPlayer(0);
#if MAX_LOCAL_PLAYERS > 1
        if (wideWas > 0 && s_wide < 0) optionsFlush();
#endif
#if MAX_LOCAL_PLAYERS > 1
        if (g_leaveRequested) playerLeave();
        {
            static bool s_startWas = false;
            InputPad pad2;
            inputPeekPlayer(1, &pad2);
            const bool start = (pad2.buttons & BTN_START) != 0;
            if (start && !s_startWas && s.screen == SCREEN_GAME && playerCanJoin()) {
                playerJoin();
                g_level.setCurrentPlayer(1);
                s_lastBtn = g_heldButtons = pad2.buttons;
                startOsk(OSK_TARGET_GUEST, "Player 2 Name:", g_guestName, PLAYER_NAME_MAX);
                g_level.setCurrentPlayer(0);
            }
            else if (start && !s_startWas && s.screen == SCREEN_GAME && g_worldBuilt && (g_netWanted || g_netClient))
                hudChatMessage("Split screen does not work in an online game yet.");
            s_startWas = start;
            static bool s_told = false;
            if (s.screen != SCREEN_GAME || !inputSecondPad()) s_told = false;
            else if (!s_told && s.screen == SCREEN_GAME && playerCanJoin()) {
                s_told = true;
#if defined(REMOTE_POINTER)
                hudChatMessage("Player 2: press START or HOME to join");
#else
                hudChatMessage("Player 2: press START to join");
#endif
            }
        }
#endif
        netFilterSave(s);
        if (keyboard) continue;

        panoramaSetLoaded(!g_worldBuilt || g_saveRequested || gameSettling());
        if (!g_worldBuilt || g_saveRequested) optionsFlush();

        worldIconsSetLoaded(s.screen == SCREEN_LCE);

        { extern bool g_photoPending;
          if (g_photoPending) g_renderer.WaitDrawBufferHidden(); }
#if defined(PLATFORM_3DS)
        if (s.screen == SCREEN_GAME && g_worldBuilt && g_level.player && !g_saveRequested && !gameFrozen() &&
            !gameProgressScreenUp() && !gameSettling()) { void worldRebuildAhead(); worldRebuildAhead(); }
#endif
        profBegin(PROF_XSTART);
        const bool started = g_renderer.StartFrame(s.screen == SCREEN_GAME ? g_clearColorNow : 0xFF000000u);
        profEnd(PROF_XSTART);
        if (!started) continue;
        fpsFrames++;

#if MAX_LOCAL_PLAYERS > 1
        if (splitDrawAll(s)) {
            if (s_wide >= 0) {
                g_level.setCurrentPlayer(s_wide);
                g_renderer.SetupOrtho2D();
                g_renderer.StateSetDepthTestEnable(false);
                overlayScreen()->render(s);
                gameHintsDraw(s);
#if defined(REMOTE_POINTER)
                lcePointerDraw();
#endif
                g_renderer.StateSetDepthTestEnable(true);
                g_level.setCurrentPlayer(0);
            }
            g_renderer.EndFrame();
            continue;
        }
#endif
        if (s.screen == SCREEN_GAME) {
            profBegin(PROF_XRENDER);
            const bool saving = g_saveRequested;
            gameRender(s);
            profEnd(PROF_XRENDER);

            g_renderer.SetupOrtho2D();
            g_renderer.StateSetDepthTestEnable(false);

            { extern bool g_photoPending;
              if ((gameProgressScreenUp() || saving) && !g_photoPending) { g_renderer.EndFrame(); continue; } }
            if (gameSettleOverlay(s)) { g_renderer.EndFrame(); continue; }
#if defined(PLATFORM_PC)
            if (showcaseFrame()) continue;
#endif
            extern bool g_invOpen, g_creativeOpen;
            extern int g_showFps, g_showCoords;
            extern int g_hideGui;
            extern bool g_photoPending;

            profBegin(PROF_XTEXT);
            if (!g_invOpen && !g_creativeOpen && !g_photoPending && !g_hideGui) {

                float ty = 10.0f;
                uiTopLeft(true);
                if (g_showFps) {
                    char fpsBuf[32];
#if PROF

                    extern int g_profLines;
                    std::snprintf(fpsBuf, sizeof(fpsBuf), "FPS: %d  P%d", (int)(fps + 0.5f), g_profLines);
#else
                    std::snprintf(fpsBuf, sizeof(fpsBuf), "FPS: %d", (int)(fps + 0.5f));
#endif
                    fontDrawTextShadow(&s.font, 10, ty, fpsBuf, 0xFFE0E0E0u, 1.0f);
                    ty += 12.0f;
                }

                {
#if MCPSP_DIAG

                    {
                        extern unsigned int g_drawLiveHits, g_drawLiveOurs;
                        if (g_drawLiveHits) {
                            char dlBuf[64];

                            extern unsigned int g_drawLiveDrv;
                            std::snprintf(dlBuf, sizeof(dlBuf), "DRAW-LIVE %u/%u drv %u",
                                          g_drawLiveHits, g_drawLiveOurs, g_drawLiveDrv);
                            fontDrawTextShadow(&s.font, 10, ty, dlBuf, 0xFF50FFFFu, 1.0f);
                            ty += 12.0f;
                        }
                    }

                    {
                        extern unsigned int g_listPeakBytes, g_listOverruns;

    extern unsigned int g_callCanaryBroken;
    if (g_callCanaryBroken) {
        std::snprintf(buf, sizeof(buf), "GU-STATE LIST OVERRAN +%u", g_callCanaryBroken - 1);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF0000FFu, 1.0f);
        ty += 12.0f;
    }
    extern unsigned int g_listBadFinish;
    if (g_listBadFinish) {
        std::snprintf(buf, sizeof(buf), "GE-LIST BAD FINISH %u", g_listBadFinish);
        fontDrawTextShadow(&s.font, 10, ty, buf, 0xFF5050FFu, 1.0f);
        ty += 12.0f;
    }
    if (g_listOverruns) {
                            char lbBuf[64];
                            std::snprintf(lbBuf, sizeof(lbBuf), "GE-LIST %uK/512K OVERRUN",
                                          g_listPeakBytes / 1024);
                            fontDrawTextShadow(&s.font, 10, ty, lbBuf, 0xFF5050FFu, 1.0f);
                            ty += 12.0f;
                        }
                    }
#endif

#if MEM_OVERLAY

                    if (g_worldBuilt) {
                        struct mallinfo mi = mallinfo();
                        char memBuf[96];

                        std::snprintf(memBuf, sizeof(memBuf),
                                      "MEM used %.1fM  world %.1fM (blk %.2fM data %.2fM light %.2fM)",
                                      (unsigned int)mi.uordblks / 1048576.0f,
                                      worldMemBytes(&g_world) / 1048576.0f,
                                      blockBytes(&g_world) / 1048576.0f,
                                      worldDataBytes(&g_world) / 1048576.0f,
                                      lightBytes(&g_world) / 1048576.0f);
                        fontDrawTextShadow(&s.font, 10, ty, memBuf, 0xFFE0E0E0u, 1.0f);
                        ty += 12.0f;

                        {
                            static int su = 0, sp = 0, sr = 0;
                            static unsigned int lastTick = 0;
                            unsigned int now = sysTimeUs();
                            if (!lastTick || now - lastTick > 1000000u) {
                                blockStats(&g_world, &su, &sp, &sr);
                                lastTick = now;
                            }
                            char secBuf[64];
                            std::snprintf(secBuf, sizeof(secBuf),
                                          "SEC free %d  pal %d  raw %d  (of %d)",
                                          su, sp, sr, BS_SECTIONS);
                            fontDrawTextShadow(&s.font, 10, ty, secBuf, 0xFFE0E0E0u, 1.0f);
                            ty += 12.0f;
                        }
                        {
                            extern void nearPatchStats(int*, int*, unsigned int*, unsigned int*, int*);
                            int npV, npC, npState; unsigned int npBuild, npFrame;
                            nearPatchStats(&npV, &npC, &npBuild, &npFrame, &npState);
                            static const char* const NP_STATE[3] = { "", " FULL", " OFF" };
                            char npBuf[80];
                            std::snprintf(npBuf, sizeof(npBuf), "NEAR v%d c%d  pick %uus frame %uus%s",
                                          npV, npC, npBuild, npFrame, NP_STATE[npState]);
                            fontDrawTextShadow(&s.font, 10, ty, npBuf,
                                               npState ? 0xFF40C0FFu : 0xFFE0E0E0u, 1.0f);
                            ty += 12.0f;
                        }
                        {
                            extern float g_viewDist, g_viewDistEff;
                            if (g_viewDistEff > 0.0f && g_viewDistEff < g_viewDist &&
                                g_viewDistEff < worldViewMax()) {
                                char rdBuf[48];
                                std::snprintf(rdBuf, sizeof(rdBuf), "RENDER DIST -> %d (low memory)",
                                              (int)g_viewDistEff);
                                fontDrawTextShadow(&s.font, 10, ty, rdBuf, 0xFF40C0FFu, 1.0f);
                                ty += 12.0f;
                            }
                        }

                        if (g_world.lightOomDrops) {
                            char oomBuf[48];
                            std::snprintf(oomBuf, sizeof(oomBuf), "LIGHT OOM %u",
                                          g_world.lightOomDrops);
                            fontDrawTextShadow(&s.font, 10, ty, oomBuf, 0xFF4040FFu, 1.0f);
                            ty += 12.0f;
                        }

                        if (g_blockOomDrops) {
                            char oomBuf[48];
                            std::snprintf(oomBuf, sizeof(oomBuf), "BLOCK OOM %u", g_blockOomDrops);
                            fontDrawTextShadow(&s.font, 10, ty, oomBuf, 0xFF4040FFu, 1.0f);
                            ty += 12.0f;
                        }
                    }
#endif
                }

                ty = drawFaultCounters(s, ty);

                if (g_showCoords && g_worldBuilt && g_level.player) {
                    char posBuf[48];
                    std::snprintf(posBuf, sizeof(posBuf), "X %d  Y %d  Z %d",
                                  (int)floorf(g_level.player->x) - dimShiftX(g_dimension),
                                  (int)floorf(g_level.player->y - 1.62f),
                                  (int)floorf(g_level.player->z));
                    fontDrawTextShadow(&s.font, 10, ty, posBuf, 0xFFE0E0E0u, 1.0f);
                }
                uiTopLeft(false);
            }
            profEnd(PROF_XTEXT);

            profBegin(PROF_XOVER);
            if (!g_photoPending) {
                if (Screen* over = overlayScreen()) { guiLargeUpdate(); guiLargeDraw(true); over->render(s); guiLargeDraw(false); }
#if defined(PLATFORM_3DS)
                else ctrGameBottom(s);
#endif
            }
            profEnd(PROF_XOVER);

            profBegin(PROF_XTIPS);
            gameHintsDraw(s);
            profEnd(PROF_XTIPS);
            profBegin(PROF_XPOPUP);
            guiLargeDraw(true);
            hintsDraw(s);
            guiLargeDraw(false);
            profEnd(PROF_XPOPUP);
            profBegin(PROF_XTOAST);
#if defined(PLATFORM_3DS)
            const CtrTop toast(16.0f);
#endif
#if PROF && defined(PLATFORM_3DS)
            static bool shown = false, was = false;
            const bool combo = (~hidKeysHeld() & (KEY_L | KEY_R | KEY_DDOWN)) == 0;
            if (combo && !was) shown = !shown;
            was = combo;
            extern int g_ctrCpuLimit;
            static bool wasLimit = false;
            const bool limit = (~hidKeysHeld() & (KEY_L | KEY_R | KEY_DLEFT)) == 0;
            if ((limit && !wasLimit) || !g_ctrCpuLimit) {
                if (g_ctrCpuLimit) { APT_SetAppCpuTimeLimit(g_ctrCpuLimit == 60 ? 30 : g_ctrCpuLimit == 30 ? 80 : 60); shown = true; }
                u32 now = 0; APT_GetAppCpuTimeLimit(&now); g_ctrCpuLimit = now ? (int)now : -1;
            }
            wasLimit = limit;
            if (shown) g_renderer.StateSetDepthTestEnable(false);
            for (int i = 0; shown && i < CTR_PROF_LINES; i++) fontDrawText(&s.font, 46, 22.0f + i * 10, g_profText[i], 0xFFFFFFFFu, 1.0f);
#endif
            achievementsToastDraw(s);
            profEnd(PROF_XTOAST);

            g_renderer.StateSetDepthTestEnable(true);

            {
                extern bool g_photoPending;
                extern Entity* g_photoCamera;
                extern bool g_photoIsIcon;
                extern char g_photoIconPath[320];
                if (g_photoPending && g_photoIsIcon) {

                    g_renderer.FinishFrame();
                    g_renderer.ScreenshotPng(g_photoIconPath, Renderer::SCREEN_HEIGHT / LCE_WORLD_ICON,
                                   LCE_WORLD_ICON, LCE_WORLD_ICON);
                    { extern void gameTimerReset(); gameTimerReset(); }
                    g_photoPending = false;
                    g_photoIsIcon  = false;
                    continue;
                }
                if (g_photoPending) {
                    g_renderer.FinishFrame();

                    char photoDir[64];
#if defined(PLATFORM_WII) || defined(PLATFORM_ANDROID) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
                    std::snprintf(photoDir, sizeof(photoDir), "%s", savePath("photos"));
                    mkdir(photoDir, 0777);
#else
                    const char* dev = pathDevice();
                    std::snprintf(photoDir, sizeof(photoDir), "%s/PSP", dev);
                    mkdir(photoDir, 0777);
                    std::snprintf(photoDir, sizeof(photoDir), "%s/PSP/PHOTO", dev);
                    mkdir(photoDir, 0777);
                    std::snprintf(photoDir, sizeof(photoDir), "%s/PSP/PHOTO/Minecraft", dev);
                    mkdir(photoDir, 0777);
#endif
                    char full[320];
                    for (int i = 0; i < 10000; i++) {
                        std::snprintf(full, sizeof(full),
                                      "%s/img_%04d.png", photoDir, i);
                        FILE* probe = fopen(full, "rb");
                        if (!probe) break;
                        fclose(probe);
                    }
#if defined(PLATFORM_ANDROID)
                    extern bool glesPhoto(const char* path);
                    extern void androidPhotoShare(const char* path);
                    if (glesPhoto(full)) androidPhotoShare(full);
                    else
#elif defined(PLATFORM_3DS)
                    extern bool ctrPhoto();
                    if (!ctrPhoto())
#endif
                    if (!g_renderer.ScreenshotPng(full, 1)) {
                        mkdir(savePath("photos"), 0777);
                        char rel[64];
                        for (int i = 0; i < 10000; i++) {
                            std::snprintf(rel, sizeof(rel), "photos/img_%04d.png", i);
                            std::strncpy(full, savePath(rel), sizeof(full) - 1);
                            full[sizeof(full) - 1] = '\0';
                            FILE* probe = fopen(full, "rb");
                            if (!probe) break;
                            fclose(probe);
                        }
                        g_renderer.ScreenshotPng(full, 1);
                    }
                    g_photoPending = false;
                    g_photoCamera = 0;

                    extern void gameTimerReset();
                    gameTimerReset();

                    continue;
                }
            }

#if defined(PLATFORM_GC)
            drawCardBusy();
#endif
#if defined(REMOTE_POINTER)
            lcePointerDraw();
#endif
            g_renderer.EndFrame();
            continue;
        }

        if (Screen* cur = menuScreen(s.screen)) { cur->render(s); }
        menuHintsDraw(s);

        uiTopLeft(true);
        drawFaultCounters(s, 10.0f);
        uiTopLeft(false);
#if defined(PLATFORM_GC)
        drawCardBusy();
#endif

#if defined(REMOTE_POINTER)
        lcePointerDraw();
#endif
        g_renderer.EndFrame();
    }

    optionsFlush();
    soundShutdown();

    if (g_worldBuilt) releaseWorldAndPlayer();
    worldGenWorkerStop();

    if (s.haveFont)  fontFree(&s.font);
    if (s.haveGui)   textureFree(&s.guiAtlas);
    if (g_btnIconsHave) textureFree(&g_btnIcons);
    if (s.haveLogo)  textureFree(&s.logo);
    if (s.haveBg) textureFree(&s.dirtBg);
    panoramaSetLoaded(false);

    g_renderer.Terminate();
    platformExit();
    return 0;
}
