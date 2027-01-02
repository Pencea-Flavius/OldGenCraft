
#include "world/level/local_players.h"
#include "world/item/map_item.h"
#include "world/level/chunk/chunk_cache.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "platform/input.h"
#include <algorithm>
#include "client/achievements.h"
#include "world/entity/fishing_hook.h"
#include <vector>
#include "world/level/game_options.h"
#include "client/renderer/entity/ender_dragon_renderer.h"
#include "client/renderer/entity/ender_crystal_renderer.h"
#include "client/renderer/entity/item_frame_renderer.h"
#include "client/renderer/entity/painting_renderer.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/player/player.h"
#include "net/net_game.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "client/gui/screens/screen.h"
#include "client/gui/screens/control_scheme.h"
#include "client/gui/screens/panorama.h"
#include "client/renderer/render.h"

#include "world/level/world.h"
#include "world/level/dimension.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/storage/level_storage.h"
#include "world/level/storage/worldlist.h"
#include "platform/audio/sound.h"

#include "platform/path.h"
#include "platform/time.h"
#if defined(PLATFORM_3DS)
#include "render/c3d/ctr_screens.h"
#endif
#include "client/renderer/item_hand.h"
#include "client/renderer/level/near_patch.h"
#include "client/renderer/level/redstone_dynamic.h"
#include "client/renderer/particle.h"
#include "client/renderer/weather_render.h"
#include "world/level/tile/redstone_ore.h"
#include "world/item/crafting/recipe.h"
#include "world/level/tile/portal_tile.h"
#include "client/gui/hud.h"
#include "util/prof.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern World g_world;
extern Level g_level;
extern bool  g_worldBuilt;

#include "client/player/player_state.h"
#include "client/gamemode/gamemode.h"
#include "world/entity/local_player.h"
#include "client/gui/game_hints.h"

int g_viewBobbing = 1;
int g_fancyGraphics = 0;
int g_fancyLeaves = 0;
int g_cloudTicks = 0;
extern int g_autosave;
int g_autosaveTick = 0;

bool  g_invOpen   = false;
PLAYER_STATE(g_invOpen)
bool  g_creativeOpen = false;
PLAYER_STATE(g_creativeOpen)

float g_dropCharge = -1.0f;
PLAYER_STATE(g_dropCharge)

#define TICKS_PER_SECOND      20.0f
#define MAX_TICKS_PER_UPDATE  10
float g_timerPassed = 0.0f;
float g_timerLast   = 0.0f;
float g_timerAlpha  = 0.0f;

static const float DEG2RAD = 3.14159265f / 180.0f;

bool g_saveRequested = false;
bool g_saveIsAuto = false;

bool g_quitAfterSave = false;
int  g_dimHopTarget = DIM_NO_HOP;
int  g_dimHopFrom = DIM_OVERWORLD;
int  g_dimHopTo = DIM_OVERWORLD;
static int s_dimHopPlayer = 0;
LocalPlayer* dimHopper() { return g_level.players[s_dimHopPlayer] ? g_level.players[s_dimHopPlayer] : g_level.player; }
#if MAX_LOCAL_PLAYERS > 1
int g_dimOf[MAX_PLAYERS];
#endif

static bool g_playerWonGame = false;
bool g_dimHopEntry = false;
bool g_dimHopRespawn = false;
bool g_dimHopExact = false;
static float s_dimHopAt[5];

static void hopPlace(LocalPlayer* p, int from, int to, float x, bool live) {
    float xt = x, yt = p->y - p->heightOffset, zt = p->z;
    float yRot = p->yRot, xRot = p->xRot;
    if (to == DIM_NETHER)        { xt /= HELL_SCALE; zt /= HELL_SCALE; }
    else if (to == DIM_END)      { xt = 100.0f; yt = 50.0f; zt = 0.0f; yRot = 90.0f; xRot = 0.0f; }
    else if (from == DIM_NETHER) { xt *= HELL_SCALE; zt *= HELL_SCALE; }

    if (g_dimHopRespawn) {
        xt = (p->hasRespawnPosition() ? p->respawnX : g_level.spawnX) + 0.5f;
        zt = (p->hasRespawnPosition() ? p->respawnZ : g_level.spawnZ) + 0.5f;
    }
    if (g_dimHopExact) { xt = s_dimHopAt[0]; yt = s_dimHopAt[1] - p->heightOffset; zt = s_dimHopAt[2]; yRot = s_dimHopAt[3]; xRot = s_dimHopAt[4]; }
    if (live) dimensionSet(to); else dimensionApply(to);

    const float lim = g_worldChunks * 8.0f - 1.0f;
    xt = xt < -lim ? -lim : (xt > lim ? lim : xt);
    zt = zt < -lim ? -lim : (zt > lim ? lim : zt);
    p->moveTo(xt + (live ? dimShiftX(to) : 0), yt, zt, yRot, xRot);
    p->xd = p->yd = p->zd = 0;
    p->portalTime = p->oPortalTime = 0;
    p->changingDimensionDelay = 10;
}

#if MAX_LOCAL_PLAYERS > 1

struct Crossing { LocalPlayer* p; bool respawn; int waited; };
static std::vector<Crossing> s_cross;
bool playerCrossing(const LocalPlayer* p) { for (const Crossing& c : s_cross) if (c.p == p) return true; return false; }
static void crossForget(const LocalPlayer* p) { for (size_t i = 0; i < s_cross.size(); i++) if (s_cross[i].p == p) { s_cross.erase(s_cross.begin() + i); return; } }
static bool crossBegin(int to) {
    if (!g_dimSplit || !dimAllUp() || !g_worldBuilt) return false;
    LocalPlayer* p = g_level.player;
    if (!p || playerCrossing(p)) return true;
    const bool mine = g_level.isLocalPlayer(p);
    if (mine) {
        closeGameScreens();
        signStopEdit();
        soundStopAll();
        particlesReset();
        g_playerWonGame = false;
        g_dimHopTo = to; g_dimHopFrom = g_dimension;
    }
    if (p->riding) p->ride(0);
    if (p->fishing) { FishingHook* hook = p->fishing; hook->remove(); hook->owner = 0; }
    p->onFire = 0;
    const int from = g_dimension;
    hopPlace(p, from, to, p->x - dimShiftX(from), true);
    s_cross.push_back({ p, g_dimHopRespawn, 0 });
    g_dimHopRespawn = false;
    dimensionSet(from);
    if (mine) { dimensionLook(to); gameSettleBegin(to, g_dimHopFrom); }
    return true;
}

static void crossTick() {
    for (size_t i = 0; i < s_cross.size(); i++) {
        Crossing& c = s_cross[i];
        LocalPlayer* p = c.p;
        int slot = -1;
        for (int k = 0; k < g_level.playerCount; k++) if (g_level.players[k] == p) slot = k;
        if (slot < 0) { s_cross.erase(s_cross.begin() + i--); continue; }
        p->xd = p->yd = p->zd = 0;
        p->fallDistance = 0;
        bool here = true;
        {
            DimScope dim(p->x);
            const int R = worldLoadRadius(&g_world) - 1, cx = Mth::floor(p->x) >> 4, cz = Mth::floor(p->z) >> 4;
            for (int z = -R; z <= R && here; z++) for (int x = -R; x <= R && here; x++)
                here = !worldChunkInBounds(cx + x, cz + z) || worldChunkSettled(&g_world, cx + x, cz + z);
        }
        if (!here && ++c.waited < 30 * 20) continue;
        const bool respawn = c.respawn;
        s_cross.erase(s_cross.begin() + i--);
        g_level.setCurrentPlayer(slot);
        DimScope dim(p->x);
        if (respawn) playerRespawnPlace();
        else { portalForce(&g_world, p); playerSpawnAt(p->y); }
        g_level.setCurrentPlayer(0);
        netHopped(p);
    }
}
#else
static bool crossBegin(int) { return false; }
bool playerCrossing(const LocalPlayer*) { return false; }
#endif

void playerRequestDimensionChange(int target) {
    if (crossBegin(target)) return;
    if (g_dimHopTarget != DIM_NO_HOP) return;
    g_dimHopTarget = target;
    g_dimHopFrom = g_dimension;
    s_dimHopPlayer = g_level.currentPlayerIdx();
    g_saveRequested = true;
    g_saveIsAuto = false;
}

void dimensionHopTeardown() {
    LocalPlayer* p = dimHopper();
    const int to = g_dimHopTarget, from = g_dimHopFrom;
    g_dimHopTarget = DIM_NO_HOP;
    g_dimHopTo = to;
    g_playerWonGame = false;
    if (!p) return;
    for (int i = 0; i < g_level.playerCount; i++) {
        LocalPlayer* q = g_level.players[i];
        g_level.setCurrentPlayer(i);
        closeGameScreens();
        signStopEdit();
        if (q->riding) q->ride(0);
        if (q == p) q->onFire = 0;
#if MAX_LOCAL_PLAYERS > 1
        g_dimOf[i] = dimAtX((int)q->x);
        q->x -= dimShiftX(g_dimOf[i]);
        if (q == p) g_dimOf[i] = to;
#endif
    }
    g_level.setCurrentPlayer(0);
    soundStopAll();
    nearPatchFree();
    redstoneDynamicFree();
    worldFree(&g_world);
#if MAX_LOCAL_PLAYERS > 1
    g_dimSplit = false;
#endif
    g_level.removeAllEntities();
    mobSpawnerRendererFree();
    enderDragonRendererFree();
    enderCrystalRendererFree();
    g_level.removeAllTileEntities();
    particlesReset();

    hopPlace(p, from, to, p->x, false);

    panoramaLoadAll();
    g_dimHopEntry = true;
    g_worldBuilt = false;
}

void playerHopTo(int dim, const float at[5]) {
    memcpy(s_dimHopAt, at, sizeof s_dimHopAt);
    g_dimHopExact = true;
    g_dimHopTarget = dim;
    g_dimHopFrom = g_dimension;
    s_dimHopPlayer = 0;
    dimensionHopTeardown();
}

void playerChangeDimension(int i) {
    if (g_dimension == DIM_END && i == DIM_END) {
        if (g_playerWonGame) return;
        g_playerWonGame = true;
        achievementAward(ACH_WIN_GAME);

        LocalPlayer* p = g_level.player;
        if (p && p->seenCredits) { playerWinGameDone(); return; }
        if (p) p->seenCredits = true;
        guiOpenEndPoem();
        return;
    }
    if (i == DIM_END) achievementAward(ACH_THE_END);
    playerRequestDimensionChange(i);
}

void playerWinGameDone() {
    if (g_dimHopTarget != DIM_NO_HOP) return;
    g_dimHopRespawn = true;
    playerRequestDimensionChange(DIM_OVERWORLD);
}

void playerRespawn() {
    LocalPlayer* p = g_level.player;
    if (!p) return;
    p->health = p->getMaxHealth();
    p->foodData = FoodData();

    if (!gameRule(RULE_KEEP_INVENTORY)) {
        p->experienceLevel = p->totalExperience = 0;
        p->experienceProgress = 0.0f;
        p->score = 0;
    }
    p->setSprinting(false);
    p->deathTime = 0; p->hurtTime = 0; p->invulnerableTime = 0;
    p->onFire = 0;
    p->removeAllEffects();

    if (g_dimension != DIM_OVERWORLD) {
        g_dimHopRespawn = true;
        playerRequestDimensionChange(DIM_OVERWORLD);
        return;
    }
    playerRespawnPlace();
}

void playerRespawnPlace() {
    LocalPlayer* p = g_level.player;
    if (!p) return;
    g_level.validateSpawn();
    int sx = p->hasRespawnPosition() ? p->respawnX : g_level.spawnX;
    int sy = p->hasRespawnPosition() ? p->respawnY : g_level.spawnY;
    int sz = p->hasRespawnPosition() ? p->respawnZ : g_level.spawnZ;
    p->x = sx + 0.5f; p->z = sz + 0.5f;

    if (p->hasRespawnPosition())
        for (int k = 0; k < 4; k++) worldGetChunk(&g_world, (sx + (k & 1 ? 3 : -3)) >> 4, (sz + (k & 2 ? 3 : -3)) >> 4);
    playerSpawnAt((p->hasRespawnPosition() ? sy : sy - 1) + PLAYER_EYE);
    p->resetPos(true);
}

void dimensionHopArrive() {
    g_dimHopEntry = false;
    for (int i = 0; i < g_level.playerCount; i++) {
        g_level.setCurrentPlayer(i);
        LocalPlayer* p = g_level.player;
        if (g_dimSplit) dimensionLook(dimAtX((int)p->x));
        if (g_dimHopRespawn && p == dimHopper()) playerRespawnPlace();
        else playerSpawnAt(p->y);
    }
    g_dimHopRespawn = g_dimHopExact = false;
    g_level.setCurrentPlayer(0);
    if (g_dimSplit) dimensionLook(dimAtX((int)g_level.player->x));
    netHopped(0);
}

#if MAX_LOCAL_PLAYERS > 1

bool g_leaveRequested = false;
bool playerCanJoin(bool net) {

    if (!net && (g_netWanted || g_netClient)) return false;
    return g_worldBuilt && (net ? g_level.localCount() == 1 && g_level.playerCount < MAX_PLAYERS : g_level.playerCount == 1) && g_dimHopTarget == DIM_NO_HOP && !g_saveRequested &&
           !gameProgressScreenUp() && (!gameSettling() || playerCrossing(g_level.players[0])) && !tutorial::active() && !g_endPoemOpen && !g_deadScreen;
}

static void playerSeatBeside(LocalPlayer* host) {
    LocalPlayer* p = g_level.player;
    static const float SIDE[8][2] = { { 1.5f, 0 }, { -1.5f, 0 }, { 0, 1.5f }, { 0, -1.5f }, { 1.5f, 1.5f }, { -1.5f, 1.5f }, { 1.5f, -1.5f }, { -1.5f, -1.5f } };
    for (int k = 0; k < 9; k++) {
        p->x = host->x + (k < 8 ? SIDE[k][0] : 0); p->z = host->z + (k < 8 ? SIDE[k][1] : 0);
        playerSpawnAt(host->y);
        AABB under = p->bb; under.y0 -= 1.0f;
        if (g_level.getCubes(p, p->bb).empty() && (host->flying || !g_level.getCubes(p, under).empty())) break;
    }
    p->yRot = p->yRotO = p->yBodyRot = p->yBodyRotO = host->yRot;
    p->xRot = p->xRotO = 0.0f;
}
static bool s_joinSaid = false;
void playerJoin() {
    if (!playerCanJoin()) return;
    s_joinSaid = false;
    extern void hudChatForget(const char* start);
    hudChatForget("Player 2: press");
    LocalPlayer* host = g_level.player;
    LocalPlayer* p;
    { Entity::HeapAllocScope heap; p = new LocalPlayer(&g_level); }
    g_level.seatPlayer(1, p);
    g_level.setCurrentPlayer(1);
    p->health = p->getMaxHealth();
    p->inventory->reinit(host->inventory->isCreative());
    Player::enableAllPlayerPrivileges(p->m_uiGamePrivileges, true);
    const LevelStorage::GuestLoad was = LevelStorage::guestLoad(p);
    if (was == LevelStorage::GUEST_NEW) MapItem::giveNewPlayerMap(&g_level, p);
    const bool dead = p->health <= 0;
    const float at[5] = { p->x, p->y, p->z, p->yRot, p->xRot };
    if (dead) {
        p->health = p->getMaxHealth(); p->foodData = FoodData(); p->onFire = 0;
        if (!gameRule(RULE_KEEP_INVENTORY)) { p->experienceLevel = p->totalExperience = 0; p->experienceProgress = 0.0f; }
    }
#if defined(PLATFORM_TV)
    extern void cloudFreeMesh(void);
    cloudFreeMesh();
#endif
    worldSetTwoWay(&g_world, true, host->x, host->z);
    if (was == LevelStorage::GUEST_HERE && !dead) {
        worldGetChunk(&g_world, Mth::floor(p->x) >> 4, Mth::floor(p->z) >> 4);
        playerSpawnAt(p->y);
        p->yBodyRot = p->yBodyRotO = p->yRot;
    } else playerSeatBeside(host);
    itemHandSnapEquip();
    void optionsGuestApply();
    optionsGuestApply();
    const int theirs = LevelStorage::guestDimension();
    if (was == LevelStorage::GUEST_ELSEWHERE && !dead && !dimIsLive(theirs)) {
        memcpy(s_dimHopAt, at, sizeof at);
        g_dimHopExact = true;
        playerRequestDimensionChange(theirs);
    }
    g_level.setCurrentPlayer(0);
}

static void playerUnseat(LocalPlayer* p);

LocalPlayer* playerGuestSeat(const float* at) {
    LocalPlayer* host = g_level.players[0];
    LocalPlayer* p;
    { Entity::HeapAllocScope heap; p = new LocalPlayer(&g_level); }
    const int slot = g_level.playerCount;
    g_level.seatPlayer(slot, p);
    g_level.setCurrentPlayer(slot);
    p->health = p->getMaxHealth();
    Player::enableAllPlayerPrivileges(p->m_uiGamePrivileges, true);
    worldSetTwoWay(&g_world, true, at ? at[0] : host->x, at ? at[2] : host->z);
    if (at) {
        p->setPos(at[0], at[1], at[2]);
        p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
        p->yRot = p->yRotO = p->yBodyRot = p->yBodyRotO = at[3];
    } else playerSeatBeside(host);
    g_level.setCurrentPlayer(0);
    return p;
}
void playerGuestUnseat(LocalPlayer* p) {
    crossForget(p);
    if (p->rider)  { p->rider->riding = 0; p->rider = 0; }
    if (p->riding) { p->riding->rider = 0; p->riding = 0; }
    if (p->fishing) { FishingHook* hook = p->fishing; hook->remove(); hook->owner = 0; }
    playerUnseat(p);
}
void playerJoinSay(bool joined) {
    if (!joined && !s_joinSaid) return;
    s_joinSaid = joined;
    extern const char* playerShownName(int slot);
    char line[64];
    snprintf(line, sizeof line, "%s has %s the game.", playerShownName(1), joined ? "joined" : "left");
    hudChatMessage(line);
}
void playerJoinCancel() {
    g_dimHopTarget = DIM_NO_HOP;
    g_dimHopExact = false;
    g_leaveRequested = true;
}
void playerLeave() {
    g_leaveRequested = false;
    if (g_level.playerCount < 2) return;
    playerJoinSay(false);
    LocalPlayer* p = g_level.players[1];
    if (p->rider)  { p->rider->riding = 0; p->rider = 0; }
    if (p->riding) { p->riding->rider = 0; p->riding = 0; }
    if (p->fishing) { FishingHook* hook = p->fishing; hook->remove(); hook->owner = 0; }
    g_level.setCurrentPlayer(1);
    closeGameScreens();
    p->stopSleepInBed(true, true);
    if (g_endPoemOpen) g_playerWonGame = false;
    g_level.setCurrentPlayer(0);
    LevelStorage::guestKeep(p);
    playerUnseat(p);
}
static void playerUnseat(LocalPlayer* p) {
    int at = 1;
    while (g_level.players[at] != p) at++;
    const int last = g_level.playerCount - 1;
    g_level.seatPlayer(at, g_level.players[last]);
    g_level.seatPlayer(last, 0);
    g_level.forgetPlayerState();
    delete p;
    if (g_level.playerCount > 1) return;
    void playerModelGuestFree();
    playerModelGuestFree();
    worldSetTwoWay(&g_world, false, g_level.player->x, g_level.player->z);
}
#endif

void releaseWorldAndPlayer() {
    extern void skyFreeStars(void);
    extern void cloudFreeMesh(void);
    skyFreeStars();
    cloudFreeMesh();
    nearPatchFree();
    redstoneDynamicFree();
    signRendererFree();
    paintingRendererFree();
    itemFrameRendererFree();
    weatherRenderFree();
    worldFree(&g_world);
    g_level.removeAllEntities();
    mobSpawnerRendererFree();
    enderDragonRendererFree();
    enderCrystalRendererFree();
    g_level.removeAllTileEntities();
    g_level.savedDataStorage.clear();
    g_level.villageSiege = VillageSiege(&g_level);
    g_level.hasStronghold = g_level.hasStrongholdEndPortal = false;
    hudChatClear();
    g_level.setCurrentPlayer(0);
    g_level.forgetPlayerState();
    for (int i = MAX_PLAYERS - 1; i >= 0; i--)
        if (LocalPlayer* p = g_level.players[i]) { g_level.seatPlayer(i, 0); delete p; }
#if MAX_LOCAL_PLAYERS > 1
    void playerModelGuestFree();
    playerModelGuestFree();
    LevelStorage::guestForget();
#endif
    gameModeShutdown();
    g_worldBuilt = false;
#if MAX_LOCAL_PLAYERS > 1
    g_dimSplit = false;
#endif
    dimensionApply(DIM_OVERWORLD);
    netWorldClosed();
    soundPlayRecord(-1, 0, 0, 0);
}

void quitToMenuNoSave(MenuState& s) {
    g_saveRequested = false;
    g_saveIsAuto = false;
    g_quitAfterSave = false;
    if (g_invOpen) lceInventoryRemoved();
    if (g_creativeOpen) lceCreativeRemoved();
    if (g_furnaceOpen) lceFurnaceRemoved();
    if (g_tradingOpen) lceTradingRemoved();
    LceContainerScreen::removeOpen();
    g_invOpen = g_creativeOpen = false;
    g_craftOpen = false;
    g_uiParentIsInventory = false;
    g_furnaceOpen = false;
    chestClose();
    signStopEdit();
    g_deadScreen = false;
    g_paused = false;

    g_optionsOpen = g_gameInfoOpen = g_endPoemOpen = g_quitConfirm = false;
    g_terrainProgress = 0;
    extern MiningState g_mining;
    g_mining.active = false; g_mining.progress = 0.0f;

    soundStopAll();

    char activeDir[320] = {0};
    const char* act = LevelStorage::getActiveDir();
    if (act && act[0]) {
        strncpy(activeDir, act, sizeof(activeDir) - 1);
    }

    releaseWorldAndPlayer();

    LevelStorage::discardUnsaved(activeDir);

    worldListScan(&s.worlds);
    int sel = 0;
    if (activeDir[0]) {
        const char* slash = strrchr(activeDir, '/');
        const char* base = slash ? slash + 1 : activeDir;
        for (int i = 0; i < s.worlds.count; i++) {
            if (strcmp(s.worlds.names[i], base) == 0) {
                sel = i;
                break;
            }
        }
    }
    s.worldSelected = sel;

    panoramaLoadAll();

    s.screen = SCREEN_LCE;
    lceOpen(s, LCE_MAIN, false);
}

void gameTimerReset() {
    g_timerLast = nowSeconds();
    g_timerPassed = 0.0f;
    g_timerAlpha = 0.0f;
}

void playerHoldBack(LocalPlayer* pl, float ox, float oy, float oz, float oslide, const AABB& obox) {

    const bool stepped = pl->ySlideOffset > oslide * 0.4f + 0.001f;
    pl->bb.move(obox.x0 - pl->bb.x0, 0, obox.z0 - pl->bb.z0);
    pl->x = ox; pl->z = oz;
    if (stepped || !g_level.getCubes(pl, pl->bb).empty()) {
        pl->y = oy;
        pl->ySlideOffset = oslide;
        pl->bb = obox;
    }
}

static bool s_lookLive = false;
PLAYER_STATE(s_lookLive)
static float s_lookAhead = 0.0f;
PLAYER_STATE(s_lookAhead)
void playerLookLate() {
    extern bool g_looseSticks;
    if (!g_looseSticks || !s_lookLive || !g_level.player) return;
    s_lookLive = false;
    InputPad pad;
    inputSticks(&pad);
    s_lookAhead = (nowSeconds() - g_timerLast) * TICKS_PER_SECOND;
    if (s_lookAhead < 0.0f) s_lookAhead = 0.0f;
    if (s_lookAhead > 2.0f) s_lookAhead = 2.0f;
    g_level.player->stickFrame(pad.lx, pad.ly, pad.rx, pad.ry, s_lookAhead);
}

static InputPad s_tickPad[MAX_LOCAL_PLAYERS];
static void runTicks(MenuState& s, unsigned int btn, unsigned char lx, unsigned char ly,
                     unsigned char rx = 128, unsigned char ry = 128) {
    const int me = g_level.currentPlayerIdx();
    s_tickPad[me] = { btn, lx, ly, rx, ry };
    if (me + 1 < g_level.localCount()) return;

    float now = nowSeconds();

    if (!g_worldBuilt) { g_timerLast = now; g_timerPassed = 0.0f; g_timerAlpha = 0.0f; return; }
    float passed = now - g_timerLast;
    g_timerLast = now;
    if (passed < 0.0f) passed = 0.0f;
    if (passed > 1.0f) passed = 1.0f;

    g_gameSeconds += passed;
    g_gameFrozen = false;

    if (g_level.player) soundSetListener(g_level.player->x, g_level.player->y, g_level.player->z);
    g_timerPassed += passed * TICKS_PER_SECOND;
    for (int p = 0; p < g_level.localCount(); p++) {
        g_level.setCurrentPlayer(p);
        const InputPad& pd = s_tickPad[p];
        g_level.player->stickFrame(pd.lx, pd.ly, pd.rx, pd.ry, std::max(0.0f, passed * TICKS_PER_SECOND - s_lookAhead));
        s_lookAhead = 0.0f;
    }
    int ticks = (int)g_timerPassed;
    g_timerPassed -= ticks;
    if (ticks > MAX_TICKS_PER_UPDATE) ticks = MAX_TICKS_PER_UPDATE;

    static unsigned int s_owedBtn[MAX_LOCAL_PLAYERS];
    for (int p = 0; p < MAX_LOCAL_PLAYERS; p++) {
        s_tickPad[p].buttons |= s_owedBtn[p];
        s_owedBtn[p] = ticks ? 0 : s_tickPad[p].buttons;
    }
    g_timerAlpha = g_timerPassed;

    profBegin(PROF_TICK);
    for (int i = 0; i < ticks; i++) {
        profBegin(PROF_TPLAYER);

        for (int p = 0; p < g_level.playerCount; p++) {
        g_level.setCurrentPlayer(p);
        if (playerCrossing(g_level.player)) continue;
        if (p >= g_level.localCount()) { netGuestTick(); continue; }
        if (g_useItemDelay > 0 && p) g_useItemDelay--;
        if (g_level.canTickAt(g_level.player->x, g_level.player->z)) {
            LocalPlayer* pl = g_level.player;
            const float ox = pl->x, oy = pl->y, oz = pl->z;
            const float oslide = pl->ySlideOffset;
            const AABB obox = pl->bb;
            extern bool g_lookCatchUp;
            g_lookCatchUp = i > 0;
            const InputPad& pd = s_tickPad[p];
            pl->aiStep(pd.buttons, pd.lx, pd.ly, pd.rx, pd.ry);
            profBegin(PROF_XACH);
            if (p == 0) achievementsTick();
            profEnd(PROF_XACH);

            if (!hintsCanMoveTo(ox, oy, oz, pl->x, pl->y, pl->z)) {
                playerHoldBack(pl, ox, oy, oz, oslide, obox);
            }
        }
        }
        g_level.setCurrentPlayer(0);
        profEnd(PROF_TPLAYER);

        g_world.simTick = true;
        profBegin(PROF_TWORLD);
        if (g_worldBuilt)
            g_netClient ? worldTickShown(&g_world) : worldTick(&g_world);
        profEnd(PROF_TWORLD);
        profBegin(PROF_TENT);
        if (g_worldBuilt) g_level.tickEntities();
        profBegin(PROF_XVILL);
        if (g_worldBuilt && !g_netClient) g_level.tickVillages();
        profEnd(PROF_XVILL);
        profEnd(PROF_TENT);
        profBegin(PROF_TTE);
        if (g_worldBuilt && !g_netClient) g_level.tickTileEntities();
        profEnd(PROF_TTE);
        g_world.simTick = false;
#if MAX_LOCAL_PLAYERS > 1
        if (!s_cross.empty()) crossTick();
#endif
        if (g_netHost || g_netClient) netTick();

        profBegin(PROF_XCAVE);
        if (g_worldBuilt) g_level.tickCaveMood();
        profEnd(PROF_XCAVE);
        profBegin(PROF_TPART);
        if (g_worldBuilt && g_level.player) particlesTick(&g_world, g_level.player->x, g_level.player->y, g_level.player->z);
        profEnd(PROF_TPART);

        if (g_worldBuilt && g_autosave > 0 && !g_netClient && !gameOption(HOST_DISABLE_SAVING)) {
            ++g_autosaveTick;

            int remaining = g_autosave - g_autosaveTick;
            if (remaining > 0 && remaining <= 100 && remaining % 20 == 0) {
                char buf[24];
                snprintf(buf, sizeof(buf), "Autosave in: %d", remaining / 20);
                hudChatMessage(buf);
            }
            if (g_autosaveTick >= g_autosave) { g_autosaveTick = 0; g_saveRequested = true; g_saveIsAuto = true; }
        }
        if (g_useItemDelay > 0) g_useItemDelay--;
        g_cloudTicks++;
    }
    profEnd(PROF_TICK);
    g_level.setCurrentPlayer(me);
}

static void holdTime(MenuState& s) {
    if (g_level.playerCount > 1 || g_netClient) runTicks(s, 0, 128, 128);
    else gameTimerReset();
}

void gameUpdate(MenuState& s, unsigned int pressed, const InputPad& padIn) {
    s_lookLive = false;
    s_tickPad[g_level.currentPlayerIdx()] = { 0, 128, 128, 128, 128 };

    static unsigned int s_swallow = 0;
    PLAYER_STATE(s_swallow)
    static bool s_uiOwned = false;
    PLAYER_STATE(s_uiOwned)
    s_swallow &= padIn.buttons;
    const bool uiOwnedLastFrame = s_uiOwned;
    s_uiOwned = true;
    InputPad pad = padIn;

    unsigned int uiPressed = menuFaceSwap(controlSchemeMenuAlias(pressed));
    unsigned int uiHeld    = menuFaceSwap(controlSchemeMenuAlias(pad.buttons));

    {
        const unsigned int kept = hintsMenuInput(uiPressed);
        uiPressed &= ~kept;
        uiHeld    &= ~kept;
    }

    g_gameFrozen = true;

    if (g_worldBuilt && g_level.player && g_level.player->isUsingItem() &&
        (g_signEditing || g_deadScreen || g_endPoemOpen || g_paused || g_optionsOpen || g_gameInfoOpen || g_level.player->isSleeping() ||
         g_craftOpen || g_tradingOpen || LceContainerScreen::s_open || g_furnaceOpen || g_chestOpen || g_invOpen || g_creativeOpen))
        g_level.player->releaseUsingItem();

    if (g_signEditing) {
        signScreen().handleInput(s, uiPressed, uiHeld);
        holdTime(s);
        return;
    }

    if (gameProgressScreenUp()) {
        float now = nowSeconds();
        g_timerLast = now; g_timerPassed = 0.0f; g_timerAlpha = 0.0f;
        return;
    }

    if (gameSettling()) { runTicks(s, 0, 128, 128); return; }

    if (g_worldBuilt && g_level.player && g_level.player->health <= 0 && !g_deadScreen)
        deadScreenOpen();
    if (g_deadScreen) {
        deadScreen().handleInput(s, uiPressed, uiHeld);

        if (gameProgressScreenUp()) {
            float now = nowSeconds();
            g_timerLast = now; g_timerPassed = 0.0f; g_timerAlpha = 0.0f;
            return;
        }

        runTicks(s, 0, 128, 128);
        return;
    }

    if (g_endPoemOpen) {
        endPoemScreen().handleInput(s, uiPressed, uiHeld);
        if (!g_endPoemOpen) return;
        holdTime(s);
        return;
    }
    if (g_paused) {

        if (g_level.playerCount < 2) soundStopWorld();
        pauseScreen().handleInput(s, uiPressed, uiHeld);
        holdTime(s);
        return;
    }

    if (g_optionsOpen) {
        lceHostScreen().handleInput(s, uiPressed, uiHeld);
        holdTime(s);
        return;
    }

    if (g_worldBuilt && g_level.player && g_level.player->isSleeping()) {
        inBedScreen().handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }

    if (g_craftOpen) {
        craftScreen().handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }
    if (g_tradingOpen) {
        lceTradingScreen().handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }
    if (LceContainerScreen::s_open) {
        LceContainerScreen::s_open->handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }
    if (g_furnaceOpen) {
        lceFurnaceScreen().handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }
    if (g_chestOpen) {
        lceChestScreen().handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }

    if (g_invOpen || g_creativeOpen) {
        (g_creativeOpen ? lceCreativeScreen() : lceInventoryScreen())
            .handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }

    if (g_gameInfoOpen) {
        gameInfoScreen().handleInput(s, uiPressed, uiHeld);
        runTicks(s, 0, 128, 128);
        return;
    }

    const bool lceMap = controlSchemeIsPad(controlSchemeActive()) || controlSchemeIsStylus(controlSchemeActive());
    bool openPause = false;
    {
        static bool s_selectDown = false;
        PLAYER_STATE(s_selectDown)
        static float s_selectAt = 0.0f;
        PLAYER_STATE(s_selectAt)
        const float GAME_INFO_HOLD = 0.5f;
        if (lceMap) {
            s_selectDown = false;
            if (pressed & BTN_SELECT) { gameInfoOpen(); return; }
            if (pressed & BTN_START) openPause = true;
        } else {
            if (pressed & BTN_SELECT) { s_selectDown = true; s_selectAt = nowSeconds(); }
            if (s_selectDown) {
                if (!(padIn.buttons & BTN_SELECT)) {
                    s_selectDown = false;
                    openPause = true;
                } else if (nowSeconds() - s_selectAt >= GAME_INFO_HOLD) {
                    s_selectDown = false;
                    gameInfoOpen();
                    return;
                }
            }
        }
    }

    if (openPause) {
        g_paused = true;
        g_pauseSel = 0;

        if (g_level.playerCount < 2) soundStopAll();
#if defined(PLATFORM_ANDROID)
        if (inputTouchActive()) uiSound(UI_SFX_PRESS);
#endif
        return;
    }

    s_uiOwned = false;
    if (uiOwnedLastFrame) s_swallow |= padIn.buttons;
    pressed     &= ~s_swallow;
    pad.buttons &= ~s_swallow;

    pressed     = controlSchemeRemap(pressed);
    pad.buttons = controlSchemeRemap(pad.buttons);

    controlSchemeCombos(pressed, pad.buttons);

    {
        const unsigned int kept = hintsGameplayInput(pressed, pad.buttons);
        pressed     &= ~kept;
        pad.buttons &= ~kept;
    }

#if defined(PLATFORM_3DS)
    pressed |= ctrGameTaps();
    {
        extern float g_sensitivity;
        extern int g_invertY;
        const float TURN = 3.5f;
        float x, y;
        if (controlSchemeActive() == SCHEME_LEFTY) { x = y = 0; ctrGameWalk(&pad.rx, &pad.ry); }
        else ctrGameLook(&x, &y);
        if (x || y) g_level.player->turn(x * TURN * g_sensitivity, (g_invertY ? -y : y) * TURN * g_sensitivity);
    }
#endif
#if defined(PLATFORM_WII)
    {
        extern float g_sensitivity;
        extern int g_invertY;
        float x, y;
        inputPointerLook(&x, &y);
        if (x || y) g_level.player->turn(x * g_sensitivity, (g_invertY ? -y : y) * g_sensitivity);
    }
#endif
#if defined(PLATFORM_PC)

    {
        extern float g_sensitivity;
        extern int g_invertY;
        InputPcExtra x;
        inputPcTake(&x);
        if (x.lookX || x.lookY)
            g_level.player->turn(x.lookX * g_sensitivity, (g_invertY ? -x.lookY : x.lookY) * g_sensitivity);
        Inventory* inv = g_level.player->inventory;
        if (x.slotSet >= 0) inv->selected = x.slotSet;
        if (x.slotStep) inv->selected = ((inv->selected + x.slotStep) % HOTBAR_SLOTS + HOTBAR_SLOTS) % HOTBAR_SLOTS;
        int c, r;
        if (x.toggleHud && optionFind("Hide GUI", &c, &r)) optionSetIndex(c, r, !optionIndex(c, r));
        if (x.toggleDebug && optionFind("Show FPS", &c, &r)) {
            const int on = !optionIndex(c, r);
            optionSetIndex(c, r, on);
            if (optionFind("Show Coordinates", &c, &r)) optionSetIndex(c, r, on);
        }
    }
#endif

    if ((pressed & BTN_START) && g_level.player && !g_level.player->isSleeping() &&
        (g_level.player->inventory->isCreative() || g_level.player->isAllowedToFly())) {
        static float lastJumpPress = -1.0f;
        PLAYER_STATE(lastJumpPress)
        float nowP = nowSeconds();
        if (lastJumpPress >= 0.0f && nowP - lastJumpPress < 0.3f) {
            g_level.player->flying = !g_level.player->flying;
            g_level.player->yd = 0.0f;
            lastJumpPress = -1.0f;
        } else {
            lastJumpPress = nowP;
        }
    }

    if (pressed & BTN_LEFT)  { if (g_level.player->inventory->selected > 0) g_level.player->inventory->selected--; else g_level.player->inventory->selected = HOTBAR_SLOTS - 1; }
    if (pressed & BTN_RIGHT) { if (g_level.player->inventory->selected < HOTBAR_SLOTS - 1) g_level.player->inventory->selected++; else g_level.player->inventory->selected = 0; }

    if (pressed & ACT_THIRDPERSON) {
        optionsCycleCameraMode();
    }

    {
        const float DROP_TAP = 0.22f;
        const float DROP_FULL = 1.0f;
        static float dropStart = -1.0f;
        PLAYER_STATE(dropStart)
        static bool  dropFired = false;
        PLAYER_STATE(dropFired)

#if defined(PLATFORM_WII)
        bool up = (pad.buttons & ACT_DROP) != 0;
#else
        bool up = (pad.buttons & (BTN_UP | ACT_DROP)) != 0;
#endif
        float nowD = nowSeconds();
        if (up) {
            if (dropStart < 0.0f) { dropStart = nowD; dropFired = false; }
            float dt = nowD - dropStart;
            if (!dropFired && dt >= DROP_FULL) {
                playerDropSelected(true);
                dropFired = true;
                g_dropCharge = -1.0f;
            } else if (!dropFired && dt >= DROP_TAP) {
                g_dropCharge = (dt - DROP_TAP) / (DROP_FULL - DROP_TAP);
            } else {
                g_dropCharge = -1.0f;
            }
        } else {
            if (dropStart >= 0.0f && !dropFired && (nowD - dropStart) < DROP_TAP)
                playerDropSelected(false);
            dropStart = -1.0f;
            dropFired = false;
            g_dropCharge = -1.0f;
        }
    }

    if (pressed & ACT_INVENTORY) {
        g_invOpen = true;
        uiSound(UI_SFX_PRESS);
        lceInventoryOpen();
        return;
    }

    if (pressed & ACT_CRAFT) {
        if (g_level.player->inventory->isCreative()) {
            g_creativeOpen = true;
            uiSound(UI_SFX_PRESS);
            lceCreativeOpen();
        } else {
            uiSound(UI_SFX_PRESS);
            craftOpen(Recipe::SIZE_2X2);
        }
        return;
    }

    gameModeHandleInput(pressed, pad.buttons);

    runTicks(s, pad.buttons, pad.lx, pad.ly, pad.rx, pad.ry);
    s_lookLive = true;
}

void playerSpawnEnsure() {

    if (!g_level.player) {

        {
            Entity::HeapAllocScope heap;
            g_level.seatPlayer(0, new LocalPlayer(&g_level));
        }
        g_level.player->x = 0.0f;
        g_level.player->z = 0.0f;
        g_level.player->yRot = 0.0f;
        g_level.player->xRot = 0.0f;

        g_level.player->health = g_level.player->getMaxHealth();
    }
}

void playerSpawnAt(float eyeY) {
    playerSpawnEnsure();
    LocalPlayer* p = g_level.player;
    p->y = eyeY;
    p->ySlideOffset = 0.0f;
    p->setPos(p->x, p->y, p->z);

    auto snapAxis = [](float& lo, float& hi, float size) {
        float s0 = std::round(lo * 16.0f) / 16.0f, s1 = std::round(hi * 16.0f) / 16.0f;
        if      (std::fabs(lo - s0) < 0.001f) { lo = s0; hi = s0 + size; }
        else if (std::fabs(hi - s1) < 0.001f) { hi = s1; lo = s1 - size; }
    };
    snapAxis(p->bb.x0, p->bb.x1, p->bbWidth);
    snapAxis(p->bb.y0, p->bb.y1, p->bbHeight);
    snapAxis(p->bb.z0, p->bb.z1, p->bbWidth);
    p->xd = p->yd = p->zd = 0.0f;
    p->onGround = true;
    p->flying = false;

    p->fallDistance = 0.0f;
    p->onFire = 0;
    p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
    p->yRotO = p->yRot; p->xRotO = p->xRot;

    p->xBob = p->xBobO = p->xRot; p->yBob = p->yBobO = p->yRot;
}
