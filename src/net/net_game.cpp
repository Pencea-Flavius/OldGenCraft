#include "net/net_game.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <vector>

#include "client/achievements.h"
#include "client/gui/hud.h"
#include "client/gui/screens/abstract_container_screen.h"
#include "client/gui/screens/lce/lce_screen.h"
#include "client/gui/screens/menu.h"
#include "client/player/player.h"
#include "net/socket.h"
#include "platform/dialog.h"
#include "platform/audio/sound.h"
#include "platform/sys.h"
#include "util/endian.h"
#include "client/renderer/particle.h"
#include "client/skin/skin_pack.h"
#include "client/gamemode/gamemode.h"
#include "nbt/nbt_io.h"
#include "world/entity/animal/pig.h"
#include "world/entity/animal/chicken.h"
#include "world/entity/animal/sheep.h"
#include "world/entity/animal/squid.h"
#include "world/entity/animal/villager_golem.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/boat.h"
#include "world/entity/firework_rocket.h"
#include "world/entity/monster/blaze.h"
#include "world/entity/monster/enderman.h"
#include "world/entity/monster/ghast.h"
#include "world/entity/monster/slime.h"
#include "world/entity/primed_tnt.h"
#include "world/entity/boss/ender_dragon.h"
#include "world/entity/minecart.h"
#include "world/entity/npc/villager.h"
#include "world/item/trading/merchant_recipe.h"
#include "world/entity/arrow.h"
#include "world/entity/entity_factory.h"
#include "world/entity/entity_types.h"
#include "world/entity/item_entity.h"
#include "world/entity/local_player.h"
#include "world/entity/monster/creeper.h"
#include "world/entity/throwable.h"
#include "world/entity/eye_of_ender_signal.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/level/tile/entity/beacon_tile_entity.h"
#include "world/level/tile/entity/brewing_stand_tile_entity.h"
#include "world/level/tile/entity/comparator_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/level/tile/entity/music_tile_entity.h"
#include "world/level/tile/entity/record_player_tile_entity.h"
#include "world/entity/ai/goals/controlled_by_player_goal.h"
#include "world/item/fishing_rod_item.h"
#include "world/item/record_item.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/entity/hopper_tile_entity.h"
#include "world/entity/lightning_bolt.h"
#include "world/entity/fishing_hook.h"
#include "world/level/tile/entity/tile_entity.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "world/level/chunk/chunk_cache.h"
#include "world/level/dimension.h"
#include "world/level/game_options.h"
#include "world/level/level.h"
#include "world/level/storage/chunk_storage.h"
#include "world/level/storage/level_storage.h"
#include "world/level/tile/tile.h"
#include "world/level/world.h"

extern World g_world;
extern Level g_level;
extern bool g_worldBuilt, g_saveRequested, g_quitAfterSave;
bool gameSettling();
bool gameProgressScreenUp();
void lcePackArtFree();
const char* playerShownName(int slot);

void playerModelGuestFree();
namespace {

enum { VERSION = 7, HEAD = 3, MAX_BODY = 1024, MAX_TAG = 15 * 1024 };
const char MAGIC[4] = { 'O', 'G', 'E', 'N' };
enum Msg {
    HELLO = 1, WELCOME, REFUSE, PING,
    CHUNK_ASK, CHUNK_HEAD, CHUNK_DATA,
    READY,
    MOVE, EDIT, BLOCKS, STALE, TIME,

    SPAWN, ENTS, GONE, LOST,
    ACT, MAKE,
    GIVE, HAND, XP, HURT, PUSH, GEAR,
    OPEN, SLOT, DATA, TILE, BAG, SOUND,
    RIDE, STEER, TRADE,
    HOP,
    MATE, MATE_MOVE, MATE_GEAR,
    BOLT,
    AWARD,
    SLOT_TRY, SLOT_IS,
    CRIT,
    BAG_ASK,
    SKIN, SKIN_ASK, SKIN_DATA,
    CRACK,
    BROKE,
    TAKE,
    FX,
    EFFECT,
    LOOK,
    RIGHTS
};

enum Stage { CONNECTING, GREETING, PLAYING };
enum { TX = 24 * 1024, RX = 16 * 1024, CHANGES = 256, SIDE = 64, NAME = PLAYER_NAME_MAX + 1 };
const unsigned int SILENT_US = 15u * 1000 * 1000;
const unsigned int PING_US = 1000 * 1000;
const unsigned int STUCK_US = 20u * 1000 * 1000;

enum { AWAY = 128, SEATED = 256, LINE = 512, ASLEEP = 1024, USING = 2048, SPRINT = 4096 };
struct Pose { float x, y, z, yRot, xRot; unsigned short flags; float line[3]; };
struct Change { short x, z; unsigned char y; };

struct Found { unsigned int ip; int port; unsigned int heard; char name[64]; };
enum { FOUND = 16 };
Found s_found[FOUND];
int s_nFound = 0;
bool s_finding = false, s_netOn = false;
unsigned int s_asked = 0;
net::Sock s_udp = -1;
int s_wantPort = 0;
unsigned int s_joinIp = 0;
int s_joinPort = 0;
char s_says[96];

enum { MATES = NET_BODIES - 1 };

struct Mate { char name[NAME]; Pose pose; int steps; bool swing; LocalPlayer* body; };

struct Told { int id, skinVer; unsigned int look; Pose pose; unsigned int gear[5]; };
struct Crack { short x, z; unsigned char y, stage; };
struct Play;
struct Session {
    net::Sock sock;
    Play* play;
    int place, id;
    LocalPlayer* me;
    Told mates[NET_GUESTS ? NET_GUESTS : 1];
    Mate* mate[MATES];
    Stage stage;
    bool ready, lost;
    unsigned int owner;
    bool wake;
    bool landed;
    bool refused;
    bool bagIn;
    unsigned int heard, said, drained;
    int txN, rxN;
    unsigned char tx[TX], rx[RX];
    char name[NAME];
    Pose pose, told;
    int dim;
    bool hop;
    int steps;

    bool asked;
    char skin[96], skinSaid[96];
    int skinVer;
    short askX, askZ;
    unsigned char* rec;
    int recCap, recLen, recAt;
    int nChanges;
    bool anyStale;
    Change changes[CHANGES];
    unsigned char sent[SIDE * SIDE / 8], stale[SIDE * SIDE / 8];

    long long seed, time, dayTime;
    int radius, gameType, worldType, options, rules, difficulty;
    float at[4];
    int spawn[3];
    LocalPlayer* body;
};
Session* S = 0;
Session* s_all[NET_GUESTS ? NET_GUESTS : 1];
int s_ids = 0;
net::Sock s_listen = -1;
bool s_applying = false;
Session* s_doer = 0;
Session* s_deaf = 0;
Session* s_from = 0;
enum Saving { SAVE_NO, SAVE_ASKED, SAVE_RUNS } s_saving = SAVE_NO;
unsigned int s_saveAsked = 0;
int s_mainThread = -1;
MenuState* s_menu = 0;
int s_tick = 0;

enum Fetch { IDLE, WANT, ASKED, DONE, FAILED };
volatile int s_fetch = IDLE;
volatile bool s_fetchAbort = false;
volatile int s_fetchX, s_fetchZ, s_fetchLen, s_fetchAt;
unsigned char* volatile s_fetchTo;
volatile int s_fetchCap;

template <class T> void put(unsigned char*& p, T v) { putLE(p, v); p += sizeof(T); }
struct Reader {
    const unsigned char* p; int n; bool ok = true;
    template <class T> T get() {
        T v = T();
        if (n < (int)sizeof(T)) { ok = false; return v; }
        getLE(v, p); p += sizeof(T); n -= sizeof(T);
        return v;
    }
    void text(char* out, int cap) {
        const int len = get<unsigned char>();
        if (len > n || len >= cap) { ok = false; out[0] = 0; return; }
        for (int i = 0; i < len; i++) out[i] = p[i] < 32 ? '?' : (char)p[i];
        out[len] = 0; p += len; n -= len;
    }
};
void putText(unsigned char*& p, const char* t, int cap) {
    int n = (int)strlen(t);
    if (n > cap - 1) n = cap - 1;
    *p++ = (unsigned char)n;
    memcpy(p, t, n); p += n;
}

void flush() {
    int at = 0;
    while (at < S->txN) {
        const int n = net::sockSend(S->sock, S->tx + at, S->txN - at);
        if (n < 0) { S->lost = true; break; }
        if (!n) break;
        at += n;
    }
    if (at) { memmove(S->tx, S->tx + at, S->txN - at); S->txN -= at; }
    if (at || !S->txN) S->drained = sysTimeUs();
}
bool room(int body) { return S->txN + HEAD + body <= TX; }

bool bagHeld(Msg type, const unsigned char* body, int n);
bool say(Msg type, const unsigned char* body, int n) {
    if (bagHeld(type, body, n)) return true;
    if (!room(n)) flush();
    if (!room(n)) return false;
    unsigned char* p = S->tx + S->txN;
    *p++ = (unsigned char)type;
    put<unsigned short>(p, (unsigned short)n);
    if (n) memcpy(p, body, n);
    S->txN += HEAD + n;
    S->said = sysTimeUs();
    return true;
}
int poseFlags(LocalPlayer* p);
int wireShift() { return g_netHost ? dimShiftX(S->dim) : 0; }
bool inTheirs(float x) { return !g_dimSplit || dimAtX((int)x) == S->dim; }
bool sayPose(LocalPlayer* p, bool must, Pose* told = 0, int mate = -1) {
    if (!told) told = &S->told;
    Pose now = { p->x - wireShift(), p->y, p->z, p->yRot, p->xRot, (unsigned short)poseFlags(p), { 0, 0, 0 } };
    if (p->fishing) { now.line[0] = p->fishing->x - wireShift(); now.line[1] = p->fishing->y; now.line[2] = p->fishing->z; }
    const Pose& was = *told;
    if (!must && now.x == was.x && now.y == was.y && now.z == was.z && now.yRot == was.yRot && now.xRot == was.xRot && now.flags == was.flags && !memcmp(now.line, was.line, sizeof now.line)) return true;
    if (!must && S->txN > 2048) return true;
    unsigned char b[48], *o = b;
    if (mate >= 0) *o++ = (unsigned char)mate;
    put(o, now.x); put(o, now.y); put(o, now.z); put(o, now.yRot); put(o, now.xRot); put(o, now.flags);
    if (now.flags & LINE) for (float f : now.line) put(o, f);
    if (!say(mate >= 0 ? MATE_MOVE : MOVE, b, (int)(o - b))) return false;
    *told = now;
    return true;
}
bool readPose(Reader& r, Pose* out) {
    Pose p;
    p.x = r.get<float>(); p.y = r.get<float>(); p.z = r.get<float>();
    p.yRot = r.get<float>(); p.xRot = r.get<float>(); p.flags = r.get<unsigned short>();
    for (float& f : p.line) { f = p.flags & LINE ? r.get<float>() : 0; if (!(fabsf(f) < 4096)) return false; }
    if (!r.ok || !(fabsf(p.x) < 4096) || !(fabsf(p.y) < 4096) || !(fabsf(p.z) < 4096) ||
        !(fabsf(p.yRot) < 1e6f) || !(fabsf(p.xRot) < 1000)) return false;
    p.x += wireShift(); p.line[0] += wireShift();
    *out = p;
    return true;
}

int chunkBit(int cx, int cz) {
    cx += SIDE / 2; cz += SIDE / 2;
    return cx < 0 || cz < 0 || cx >= SIDE || cz >= SIDE ? -1 : cz * SIDE + cx;
}
bool bitGet(const unsigned char* m, int i) { return i >= 0 && (m[i >> 3] >> (i & 7)) & 1; }
void bitSet(unsigned char* m, int i) { if (i >= 0) m[i >> 3] |= (unsigned char)(1 << (i & 7)); }
void bitClear(unsigned char* m, int i) { if (i >= 0) m[i >> 3] &= (unsigned char)~(1 << (i & 7)); }

bool settled(int cx, int cz) {
    return worldChunkReady(&g_world, cx, cz) && !worldSlotBusy(worldSlot(&g_world, cx, cz));
}

bool finished(int cx, int cz) {
    if (worldArrivalTouches(cx, cz)) return false;
    for (int i = 0; i < 4; i++) {
        const int x = cx - (i & 1), z = cz - (i >> 1);
        if (!worldChunkInBounds(x, z)) continue;
        if (!settled(x, z) || !worldSlot(&g_world, x, z)->terrainPopulated) return false;
    }
    return true;
}

LocalPlayer* bodyAt(LocalPlayer*& body, const Pose& at) {
    if (!body) {
        Entity::HeapAllocScope heap;
        LocalPlayer* p = body = new LocalPlayer(&g_level);
        p->inventory->reinit(false);
        p->health = p->getMaxHealth();
        p->setPos(at.x, at.y, at.z);
        p->yRot = p->yRotO = p->yBodyRot = p->yBodyRotO = at.yRot;
    }
    return body;
}
LocalPlayer* hostBody() { return bodyAt(S->body, S->pose); }
#include "net/net_play.inc"

struct With {
    Session* was; Play* wasP;
    explicit With(Session* s) : was(S), wasP(P) { S = s; P = s ? s->play : 0; }
    ~With() { S = was; P = wasP; }
    With(const With&) = delete;
};

bool onMain() { return sysThreadId() == s_mainThread; }
Session* sessionOf(const void* p) { for (Session* s : s_all) if (s && p && s->me == p) return s; return 0; }
#define EACH_GUEST(s) for (Session* s : s_all) if (s && s->stage == PLAYING)

void mateFree(int k) {
    if (!S->mate[k]) return;
    dropLine(S->mate[k]->body);
    delete S->mate[k]->body;
    delete S->mate[k];
    S->mate[k] = 0;
    skinNetSet(k + 2, 0);
}
void closeSession() {
    if (!S) return;
    if (S->stage == PLAYING && g_netHost) g_level.destroyTileProgress(-1 - S->place, 0, 0, 0, -1);
    if (S->stage == PLAYING) skinNetSet(g_netClient ? 1 : S->place + 1, 0);
    for (int k = 0; k < MATES; k++) mateFree(k);
    if (s_all[S->place] == S) s_all[S->place] = 0;
    net::sockClose(S->sock);
    free(S->rec);
    dropLine(S->body);
    delete S->body;
    delete S;
    S = 0;
    delete P;
    P = 0;
    if (s_fetch == WANT || s_fetch == ASKED) s_fetch = FAILED;
}
bool openSession(net::Sock k, Stage at) {
    S = new (std::nothrow) Session();
    P = new (std::nothrow) Play();
    if (!S || !P) { delete S; delete P; S = 0; P = 0; net::sockClose(k); return false; }
    S->sock = k; S->stage = at; S->play = P;
    for (Crack& c : P->cracks) c.stage = 255;
    S->heard = S->said = S->drained = sysTimeUs();
    return true;
}

void refuse(const char* why) {
    unsigned char b[80], *o = b;
    putText(o, why, 64);
    say(REFUSE, b, (int)(o - b));
    flush();
    S->lost = true;
}
void joinSay(const char* what) {
    char line[64];
    snprintf(line, sizeof line, "%s has %s the game.", S->name, what);
    hudChatMessage(line);
}
#if MAX_LOCAL_PLAYERS > 1
bool hostHello(Reader& r) {
    char magic[4];
    for (int i = 0; i < 4; i++) magic[i] = r.get<char>();
    const int ver = r.get<unsigned char>();
    if (!r.ok || memcmp(magic, MAGIC, 4)) return false;
    if (ver != VERSION) { refuse("The other console has another version of the game."); return true; }
    r.text(S->name, NAME);
    r.text(S->skin, sizeof S->skin);
    const unsigned int id = r.get<unsigned int>();
    if (!r.ok || strstr(S->skin, "..")) return false;
    if (!S->name[0]) strcpy(S->name, "Player 2");
    if (!playerCanJoin(true)) { refuse("The host cannot take anyone in right now."); return true; }
    S->rec = (unsigned char*)malloc(S->recCap = 16 * 1024);
    if (!S->rec) { refuse("The host is out of memory."); return true; }
    g_netHost = true;

    char base[NAME];
    strcpy(base, S->name);
    if (strlen(base) > NAME - 4) base[NAME - 4] = 0;
    for (int n = 1; n < 10; n++) {
        bool taken = false;
        EACH_GUEST(o) taken |= o != S && o->me && !strcmp(o->name, S->name);
        const unsigned int owner = taken ? 0 : LevelStorage::netBagOwner(S->name);
        if (!taken && (!owner || owner == id)) break;
        snprintf(S->name, NAME, "%s(%d)", base, n);
    }
    S->owner = id;
    float at[5];
    const bool known = LevelStorage::netBagAt(S->name, at) && (at[4] == g_dimension || (g_dimSplit && dimAllUp()));
    S->dim = known ? (int)at[4] : g_dimension;
    if (known) at[0] += wireShift();
    LocalPlayer* p = S->me = playerGuestSeat(known ? at : 0);
    p->inventory->reinit(false);
    Player::enableAllPlayerPrivileges(p->m_uiGamePrivileges, !gameOption(HOST_NO_TRUST));
    LevelStorage::netBagRights(S->name, &p->m_uiGamePrivileges);
    skinNetSet(S->place + 1, S->skin);
    S->pose = { p->x, p->y, p->z, p->yRot, p->xRot, 0 };
    S->radius = worldLoadRadius(&g_world) - 1;
    S->stage = PLAYING;
    {
        std::vector<unsigned char> bag;
        if (LevelStorage::netBagGet(S->name, bag)) sayBag(bag);
    }
    unsigned char b[256], *o = b;
    *o++ = VERSION;
    *o++ = (unsigned char)LevelStorage::getActiveGameType();
    put<long long>(o, LevelStorage::getActiveSeed());
    *o++ = (unsigned char)LevelStorage::getActiveWorldType();
    *o++ = (unsigned char)S->radius;
    put(o, p->x - wireShift()); put(o, p->y); put(o, p->z); put(o, p->yRot);
    put<long long>(o, g_world.time); put<long long>(o, g_world.dayTime);
    put<int>(o, gameOptionsBits()); put<int>(o, gameRulesBits());
    putText(o, playerShownName(0), NAME);
    putText(o, skinNetOption(), 96); strcpy(S->skinSaid, skinNetOption());
    *o++ = (unsigned char)(S->dim + 1);
    put<int>(o, g_level.spawnX); put<int>(o, g_level.spawnY); put<int>(o, g_level.spawnZ);
    say(WELCOME, b, (int)(o - b));
    joinSay("joined");
    return true;
}
#else
bool hostHello(Reader&) { refuse("This console cannot host yet."); return true; }
#endif

void changed(int x, int y, int z) {
    if (!inTheirs(x)) return;
    x -= wireShift();
    const int bit = chunkBit(x >> 4, z >> 4);
    if (!bitGet(S->sent, bit)) return;
    if (S->nChanges < CHANGES) { S->changes[S->nChanges++] = { (short)x, (short)z, (unsigned char)y }; return; }
    bitSet(S->stale, bit);
    S->anyStale = true;
}
bool hostEdit(Reader& r) {
    const int x = r.get<short>() + wireShift(), y = r.get<unsigned char>(), z = r.get<short>();
    const int id = r.get<unsigned char>(), data = r.get<unsigned char>() & 15;
    if (!r.ok) return false;
    DimScope dim((float)x);
    const Pose& p = S->pose;
    const float dx = x + 0.5f - p.x, dy = y + 0.5f - p.y, dz = z + 0.5f - p.z;
    const bool good = y < WORLD_H && dx * dx + dy * dy + dz * dz < 12.0f * 12.0f && (!id || Tile::tiles[id]) &&
                      g_worldBuilt && settled(x >> 4, z >> 4);
    const LocalPlayer* who = guestPlayer();
    if (good && who && (who->isAllowedToBuild() || (worldBlock(&g_world, x, y, z) == id && who->isAllowedToUse(Tile::tiles[id])))) {
        s_doer = s_from = S;
        if (id == BLOCK_JUKEBOX && worldBlock(&g_world, x, y, z) == id) worldSetData(&g_world, x, y, z, (unsigned char)data);
        else worldSetBlockAndData(&g_world, x, y, z, (unsigned char)id, (unsigned char)data);
        s_from = 0;
        worldNotifyNeighborsChanged(&g_world, x, y, z);
        if (id == BLOCK_FIRE && worldBlock(&g_world, x, y, z) == BLOCK_PORTAL) achievementAward(ACH_IN_TO_THE_NETHER);
        s_doer = 0;
        worldUpdateLights(&g_world);
    }
    if (y < WORLD_H && (worldBlock(&g_world, x, y, z) != id || worldData(&g_world, x, y, z) != data)) changed(x, y, z);
    return true;
}
void hostChunks() {
    if (S->asked && P->bagOut.empty() && S->recAt >= S->recLen && g_worldBuilt && !g_saveRequested && room(16)) {
        const int cx = S->askX + (wireShift() >> 4), cz = S->askZ;
        const int dx = abs(cx - ((int)floorf(S->pose.x) >> 4)), dz = abs(cz - ((int)floorf(S->pose.z) >> 4));
        const int here = worldLoadRadius(&g_world) - 1;
        const bool far = (dx > dz ? dx : dz) > (S->radius < here ? S->radius : here) || !worldChunkInBounds(cx, cz);
        if (!far && !finished(cx, cz)) return;
        int len = far ? 0 : chunkStorageRecord(&g_world, cx, cz, S->rec, S->recCap);
        if (len < 0) {
            unsigned char* more = (unsigned char*)realloc(S->rec, -len);
            if (more) { S->rec = more; S->recCap = -len; len = chunkStorageRecord(&g_world, cx, cz, S->rec, S->recCap); }
            if (len < 0) len = 0;
        }
        S->asked = false;
        S->recLen = len; S->recAt = 0;
        unsigned char b[8], *o = b;
        put<short>(o, S->askX); put<short>(o, S->askZ); put<int>(o, len);
        say(CHUNK_HEAD, b, 8);
        if (len) { bitSet(S->sent, chunkBit(S->askX, cz)); bitClear(S->stale, chunkBit(S->askX, cz)); }
    }
    while (S->recAt < S->recLen && S->txN < TX - 4096) {
        const int n = S->recLen - S->recAt < MAX_BODY ? S->recLen - S->recAt : MAX_BODY;
        if (!say(CHUNK_DATA, S->rec + S->recAt, n)) break;
        S->recAt += n;
    }
}
void hostChanges() {
    if (!S->ready || !g_worldBuilt) return;
    while (S->nChanges && room(MAX_BODY)) {
        unsigned char b[MAX_BODY], *o = b;
        int i = 0;
        for (; i < S->nChanges && o - b <= MAX_BODY - 7; i++) {
            const Change& c = S->changes[i];
            const int x = c.x + wireShift();
            if (!settled(x >> 4, c.z >> 4)) { bitSet(S->stale, chunkBit(c.x >> 4, c.z >> 4)); S->anyStale = true; continue; }
            put<short>(o, c.x); *o++ = c.y; put<short>(o, c.z);
            *o++ = worldBlock(&g_world, x, c.y, c.z);
            *o++ = (unsigned char)worldData(&g_world, x, c.y, c.z);
        }
        if (o > b) say(BLOCKS, b, (int)(o - b));
        memmove(S->changes, S->changes + i, (S->nChanges - i) * sizeof(Change));
        S->nChanges -= i;
    }
    for (int i = 0; S->anyStale && i < SIDE * SIDE; i++) {
        if (!S->stale[i >> 3]) { i |= 7; continue; }
        if (!bitGet(S->stale, i)) continue;
        if (!room(4)) return;
        unsigned char b[4], *o = b;
        put<short>(o, (short)(i % SIDE - SIDE / 2)); put<short>(o, (short)(i / SIDE - SIDE / 2));
        say(STALE, b, 4);
        bitClear(S->stale, i); bitClear(S->sent, i);
    }
    S->anyStale = false;
}

bool guestWelcome(MenuState& s, Reader& r) {
    if (r.get<unsigned char>() != VERSION) return false;
    S->gameType = r.get<unsigned char>();
    S->seed = r.get<long long>();
    S->worldType = r.get<unsigned char>();
    S->radius = r.get<unsigned char>();
    Pose& p = S->pose;
    p.x = r.get<float>(); p.y = r.get<float>(); p.z = r.get<float>(); p.yRot = r.get<float>();
    S->time = r.get<long long>(); S->dayTime = r.get<long long>();
    S->options = r.get<int>(); S->rules = r.get<int>();
    r.text(S->name, NAME);
    r.text(S->skin, sizeof S->skin);
    S->dim = r.get<unsigned char>() - 1;
    for (int& k : S->spawn) k = r.get<int>();
    S->at[0] = p.x; S->at[1] = p.y; S->at[2] = p.z; S->at[3] = p.yRot;
    if (!r.ok || S->dim > 1 || strstr(S->skin, "..") || S->gameType > 2 || S->radius < 1 || S->radius > WORLD_CHUNKS_X / 2 || !(fabsf(p.x) < 4096) || !(fabsf(p.y) < 4096) ||
        !(fabsf(p.z) < 4096) || !(fabsf(p.yRot) < 1e6f)) return false;
    S->stage = PLAYING;
    skinNetSet(1, S->skin);
    g_netClient = true;
    s_says[0] = 0;
    s_finding = false; s_nFound = 0;
    s.worldSelected = -1;
    s.findSeedPending = false;
    s.screen = SCREEN_GAME;
    lcePackArtFree();
    return true;
}
bool fetching(int cx, int cz) { return (s_fetch == WANT || s_fetch == ASKED) && s_fetchX == cx && s_fetchZ == cz; }

bool guestBlocks(Reader r) {
    if (!g_worldBuilt) return false;
    bool any = false;
    while (r.n) {
        const int x = r.get<short>(), y = r.get<unsigned char>(), z = r.get<short>();
        const int id = r.get<unsigned char>(), data = r.get<unsigned char>() & 15;
        if (!r.ok) { S->lost = true; return true; }
        const LevelChunk* c = worldSlot(&g_world, x >> 4, z >> 4);
        if (!worldChunkInBounds(x >> 4, z >> 4) || !c->isAt(x >> 4, z >> 4) || fetching(x >> 4, z >> 4)) continue;
        if (worldSlotBusy(c)) return false;
        if (y >= WORLD_H || (id && !Tile::tiles[id])) continue;
        s_applying = true;
        if (worldBlock(&g_world, x, y, z) != id) worldSetBlockAndData(&g_world, x, y, z, (unsigned char)id, (unsigned char)data);
        else if (worldData(&g_world, x, y, z) != data) worldSetData(&g_world, x, y, z, (unsigned char)data);
        s_applying = false;
        any = true;
    }
    if (any) worldUpdateLights(&g_world);
    return true;
}
void guestAsk() {
    if (s_fetch != WANT) return;
    if (S->lost) { s_fetch = FAILED; return; }
    if (g_worldBuilt && g_level.player && !sayPose(g_level.player, true)) return;
    unsigned char b[4], *o = b;
    put<short>(o, (short)s_fetchX); put<short>(o, (short)s_fetchZ);
    s_fetchLen = -1; s_fetchAt = 0;
    if (say(CHUNK_ASK, b, 4)) s_fetch = ASKED;
}

bool guestHop(Reader r) {
    const int dim = r.get<unsigned char>() - 1;
    float at[5];
    for (int i = 0; i < 4; i++) at[i] = r.get<float>();
    at[4] = 0;
    if (!r.ok || dim > 1 || !(fabsf(at[0]) < 4096) || !(fabsf(at[1]) < 4096) || !(fabsf(at[2]) < 4096) || !(fabsf(at[3]) < 1e6f)) return false;
    S->dim = dim; S->hop = S->ready = false; S->steps = 0;
    memcpy(S->at, at, sizeof S->at);
    P->open = P->sat = false; P->mount = -1; P->hint = 0;
    const unsigned char b = HERE;
    say(HOP, &b, 1);
    playerHopTo(dim, at);
    return true;
}
bool hostHop(Reader r) {
    const int to = r.get<unsigned char>() - 1;
    const bool dead = r.get<unsigned char>() != 0;
    int bed[3];
    for (int& k : bed) k = r.get<int>();
    LocalPlayer* p = guestPlayer();
    if (!r.ok || to > 1 || abs(bed[0]) > 2048 || abs(bed[2]) > 2048 || bed[1] < -1 || bed[1] >= WORLD_H) return false;
    if (!p || S->hop || !S->ready) return true;
    if (bed[1] >= 0) p->setRespawnPosition(bed[0], bed[1], bed[2]);
    S->hop = true;
    g_level.setCurrentPlayer(guestSlot());
    if (dead) g_dimHopRespawn = true;
    playerRequestDimensionChange(to);
    g_level.setCurrentPlayer(0);
    return true;
}

bool worldAway() { return !g_worldBuilt || (gameProgressScreenUp() && !(s_saving == SAVE_ASKED && !S->bagIn)) || (gameSettling() && !(g_dimSplit && dimAllUp())) || g_dimHopTarget != DIM_NO_HOP; }

bool handle(MenuState& s, int type, Reader r) {
    bool ok = true;
    if (type == PING) return true;
    if (type == REFUSE) {
        char why[64];
        r.text(why, sizeof why);
        snprintf(s_says, sizeof s_says, "%s", why);
        printf("net: %s\n", why);
        S->lost = S->refused = true;
        return true;
    }
    if (S->stage == GREETING) {
        if (s_listen >= 0 && type == HELLO && (worldAway() || gameSettling())) return false;
        ok = s_listen >= 0 ? type == HELLO && hostHello(r) : type == BAG ? readBag(r) : type == WELCOME && s.screen != SCREEN_GAME && guestWelcome(s, r);
    } else if (g_netHost && type == HOP && r.n == 1) {
        S->hop = false;
    } else if (g_netHost && S->hop && type != BAG && type != GEAR) {
        return true;
    } else if (g_netHost && type != MOVE && type != CHUNK_ASK && worldAway()) {
        return false;
    } else if (type == MOVE) {
        ok = readPose(r, &S->pose);
        S->steps = 3;
    } else if (type == GEAR) {
        ok = readGear(r, g_netHost ? guestPlayer() : hostBody());
    } else if (type == SLOT) {
        ok = readSlot(r);
    } else if (g_netHost) switch (type) {
        case CHUNK_ASK: S->askX = r.get<short>(); S->askZ = r.get<short>(); S->asked = ok = r.ok; break;
        case READY: S->ready = true; if (LocalPlayer* p = guestPlayer()) p->yBodyRot = p->yBodyRotO = S->pose.yRot; break;
        case EDIT: ok = hostEdit(r); break;
        case SLOT_TRY: ok = hostSlot(r); break;
        case ACT: ok = hostAct(r); break;
        case STEER: ok = hostSteer(r); break;
        case TRADE: ok = hostTrade(r); break;
        case HOP: ok = hostHop(r); break;
        case MAKE: ok = hostMake(r); break;
        case SKIN: case SKIN_ASK: case SKIN_DATA: ok = readSkin(type, r); break;
        case CRACK: ok = readCrack(r); break;
        case BROKE: ok = readBroke(r); break;
        case LOOK: ok = readLook(r); break;
        case RIGHTS: ok = hostRights(r); break;
        case OPEN: ok = hostOpen(r); break;
        case TILE: ok = hostTile(r); break;
        case BAG: ok = readBag(r); break;
        case LOST: {
            const int id = r.get<int>();
            for (int i = 0; i < P->nSeen; i++) if (P->seen[i].id == id) { P->seen[i] = P->seen[--P->nSeen]; break; }
        } break;
        default: ok = false;
    } else switch (type) {
        case CHUNK_HEAD: {
            const int cx = r.get<short>(), cz = r.get<short>(), len = r.get<int>();
            ok = r.ok;
            if (s_fetch != ASKED || cx != s_fetchX || cz != s_fetchZ) break;
            if (len <= 0 || len > s_fetchCap) s_fetch = FAILED;
            else s_fetchLen = len;
        } break;
        case CHUNK_DATA:
            if (s_fetch != ASKED || s_fetchLen < 0) break;
            if (r.n > s_fetchLen - s_fetchAt) { ok = false; break; }
            memcpy(s_fetchTo + s_fetchAt, r.p, r.n);
            s_fetchAt = s_fetchAt + r.n;
            if (s_fetchAt == s_fetchLen) { sysBarrier(); s_fetch = DONE; }
            break;
        case BLOCKS: return guestBlocks(r);
        case SPAWN: ok = guestSpawn(r); break;
        case ENTS: ok = guestEnts(r); break;
        case GONE: while (r.n && ok) { const int id = r.get<int>(); ok = r.ok; if (Entity* e = guestFind(id)) mirrorGone(e); } break;
        case DATA: ok = readData(r); break;
        case RIDE: ok = guestRide(r); break;
        case TRADE: ok = guestTrade(r); break;
        case BOLT: {
            const int x = r.get<short>(), y = r.get<unsigned char>(), z = r.get<short>();
            ok = r.ok;
            if (ok && g_worldBuilt && Entity::hasFreeSlot()) g_level.addEntity(new LightningBolt(&g_level, (float)x, (float)y, (float)z));
            break;
        }
        case SKIN: case SKIN_ASK: case SKIN_DATA: ok = readSkin(type, r); break;
        case CRACK: ok = readCrack(r); break;
        case BROKE: ok = readBroke(r); break;
        case TAKE: ok = readTake(r); break;
        case LOOK: ok = readLook(r); break;
        case RIGHTS: ok = guestRights(r); break;
        case FX: ok = readFx(r); break;
        case EFFECT: {
            const int id = r.get<unsigned char>(), amp = r.get<unsigned char>(), ticks = r.get<int>();
            const bool ambient = r.get<unsigned char>() != 0;
            ok = r.ok && ticks > 0 && (id == 255 || (MobEffect::get(id) && amp < 8));
            LocalPlayer* me = ok ? g_level.players[0] : 0;
            if (!me || me->health <= 0) break;
            if (id == 255) me->heal(ticks > 1000 ? 1000 : ticks);
            else me->addEffect(MobEffectInstance(id, ticks, amp, ambient));
        } break;
        case CRIT: {
            const int id = r.get<int>();
            const bool magic = r.get<unsigned char>() != 0;
            ok = r.ok;
            Entity* e = id >= 0 ? guestFind(id) : id == -1 ? g_level.players[0] : id >= -1 - NET_BODIES ? netBody(-2 - id) : 0;
            if (ok && e) particlesCritEmitter(e->entityId, magic);
            break;
        }
        case BAG: ok = readBag(r); break;
        case AWARD: {
            const int what = r.get<unsigned char>(), a = r.get<short>(), bits = r.get<unsigned char>();
            const float x = r.get<float>(); r.get<float>(); const float z = r.get<float>();
            ok = r.ok;
            if (!ok || !g_worldBuilt) break;
            if (what == NET_AWARD) achievementAward(a);
            else if (what == NET_AWARD_WOLF) achievementsOnTamedWolf();
            else if (what == NET_AWARD_KILL) achievementsOnKill(a, bits & 1, bits & 2, x, z);
        } break;
        case SLOT_IS: ok = guestSlotIs(r); break;
        case BAG_ASK: P->bagAsked = 1 + (r.get<unsigned char>() != 0); ok = r.ok; break;
        case MATE: case MATE_MOVE: case MATE_GEAR: ok = guestMate(type, r); break;
        case HOP: if (!g_worldBuilt || gameSettling()) return false; ok = guestHop(r); break;
        case GIVE: case HAND: {
            r.get<unsigned char>();
            ItemInstance it;
            LocalPlayer* me = g_level.players[0];
            ok = readItem(r, &it);
            if (!ok || !me) break;
            if (type == HAND) {
                const int at = me->inventory->firstGridSlot() + me->inventory->selected;
                if (!me->inventory->isCreative()) { if (it.isNull()) me->inventory->clearSlot(at); else me->inventory->setItem(at, &it); }
                P->gear[0] = itemHash(&it);
            } else if (!it.isNull()) {
                achievementsOnPickup(it.id, it.data);
                me->inventory->add(it);
                if (!it.isNull() && !me->inventory->isCreative()) me->drop(new ItemInstance(it), false);
            }
        } break;
        case XP: { const int n = r.get<short>(); ok = r.ok && n > 0; if (ok && g_level.players[0]) { g_level.players[0]->increaseXp(n); soundPlay("random.orb", 0.1f, 0.9f); } } break;
        case PUSH: {
            const float x = r.get<float>(), y = r.get<float>(), z = r.get<float>();
            ok = r.ok && fabsf(x) < 10 && fabsf(y) < 10 && fabsf(z) < 10;
            LocalPlayer* me = ok ? g_level.players[0] : 0;
            if (me && r.n == 2) {
                const int s = r.get<short>();
                if (s > 0 && s < 60 && me->health > 0 && !me->inventory->isCreative()) me->setOnFire(s);
            } else if (me && r.n) {
                const float tx = r.get<float>(), ty = r.get<float>(), tz = r.get<float>();
                ok = r.ok && fabsf(tx) < 2048 && fabsf(ty) < 512 && fabsf(tz) < 2048;
                if (!ok || me->health <= 0) break;
                me->setPos(tx, ty, tz);
                me->xo = me->xOld = me->x; me->yo = me->yOld = me->y; me->zo = me->zOld = me->z;
                me->fallDistance = 0;
            }
            if (me) { me->xd += x; me->yd += y; me->zd += z; }
        } break;
        case HURT: {
            const int msg = r.get<unsigned char>(), bits = r.get<unsigned char>(), dmg = r.get<short>(), by = r.get<int>();
            ok = r.ok && msg <= DamageSource::Thorns;
            if (!ok || !g_level.players[0]) break;
            DamageSource src((DamageSource::Msg)msg);
            src.bypassArmor_ = bits & 1; src.bypassInvul_ = bits & 2; src.isFireSource = bits & 4;
            src.isProjectile_ = bits & 8; src.scalesWithDifficulty_ = bits & 16; src.isMagic_ = bits & 32;
            if (by >= 0) src.entity = guestFind(by);
            else if (by == -2) src.entity = S->body;
            else if (by <= -3 && by >= -2 - MATES && S->mate[-3 - by]) src.entity = S->mate[-3 - by]->body;
            g_level.players[0]->hurt(src, dmg);
        } break;
        case SOUND: {
            const float x = r.get<short>() / 8.0f, y = r.get<short>() / 8.0f, z = r.get<short>() / 8.0f;
            const float vol = r.get<unsigned char>() / 16.0f, pitch = r.get<unsigned char>() / 64.0f;
            char name[48];
            r.text(name, sizeof name);
            ok = r.ok;
            if (ok && !strncmp(name, "records.", 8)) guiPlayRecord(atoi(name + 8), Mth::floor(x), Mth::floor(y), Mth::floor(z));
            else if (ok) g_level.playSound(x, y, z, name, vol, pitch);
        } break;
        case STALE: {
            const int cx = r.get<short>(), cz = r.get<short>();
            ok = r.ok;
            if (!g_worldBuilt) return false;
            if (ok && !fetching(cx, cz) && !worldDropChunk(&g_world, cx, cz)) return false;
        } break;
        case TIME: {
            const long long t = r.get<long long>(), d = r.get<long long>();
            const int weather = r.get<unsigned char>();
            S->difficulty = r.get<unsigned char>() & 3;
            const int radius = r.get<unsigned char>();
            ok = r.ok && radius >= 1 && radius <= WORLD_CHUNKS_X / 2;
            if (ok) S->radius = radius;
            S->time = t; S->dayTime = d;
            if (ok && (weather & 4) && g_worldBuilt && g_level.players[0]) g_level.players[0]->stopSleepInBed(false, true);
            if (!ok || !g_worldBuilt) break;
            g_world.time = t; g_world.dayTime = d;
            g_world.raining = weather & 1; g_world.thundering = (weather & 2) != 0;
        } break;
        default: ok = false;
    }
    if (!ok) { printf("net: bad message %d\n", type); S->lost = true; }
    return true;
}

void receive(MenuState& s) {
    bool waiting = false;
    for (int turns = 0; turns < 32 && !S->lost && !waiting; turns++) {
        if (S->rxN < RX) {
            const int n = net::sockRecv(S->sock, S->rx + S->rxN, RX - S->rxN);
            if (n < 0) { S->lost = true; break; }
            if (!n && !S->rxN) break;
            if (n) S->heard = sysTimeUs();
#if defined(PLATFORM_GC)

            if (n && !S->txN && say(PING, 0, 0)) flush();
#endif
            S->rxN += n;
            if (!n) turns = 32;
        }
        int at = 0;
        while (S->rxN - at >= HEAD && !S->lost) {
            unsigned short len;
            getLE(len, S->rx + at + 1);
            if (len > MAX_TAG) { S->lost = true; break; }
            if (S->rxN - at < HEAD + len) break;
            if (!handle(s, S->rx[at], Reader{ S->rx + at + HEAD, len })) { waiting = true; break; }
            at += HEAD + len;
        }
        if (at) { memmove(S->rx, S->rx + at, S->rxN - at); S->rxN -= at; }
    }
    if (waiting) S->heard = sysTimeUs();
}

void bodyTick(LocalPlayer* p, const Pose& to, int& steps, bool& swing) {
    p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z;
    p->yRotO = p->yRot; p->xRotO = p->xRot;
    const float far = fabsf(to.x - p->x) + fabsf(to.y - p->y) + fabsf(to.z - p->z);
    const bool seated = g_netHost && p->riding;
    if (seated) steps = 0;
    else if (far > 16.0f) { steps = 1; p->yBodyRot = p->yBodyRotO = to.yRot; }
    if (steps > 0) {
        const float k = 1.0f / steps--;
        p->setPos(p->x + (to.x - p->x) * k, p->y + (to.y - p->y) * k, p->z + (to.z - p->z) * k);
        p->yRot += remainderf(to.yRot - p->yRot, 360.0f) * k;
        p->xRot += (to.xRot - p->xRot) * k;
        if (far > 16.0f) { p->xo = p->xOld = p->x; p->yo = p->yOld = p->y; p->zo = p->zOld = p->z; }
    }
    p->aimX = to.x; p->aimY = to.y; p->aimZ = to.z;
    poseFlagsTo(p, to.flags, swing);
    if (p->effectColor || (g_netHost && (to.flags & SPRINT))) {
        s_deaf = g_netHost ? S : 0;
        { FxQuiet own; p->effectSwirl(); }
        if (g_netHost && (to.flags & SPRINT)) p->sprintDust(p->x - p->xo, p->z - p->zo);
        s_deaf = 0;
    }
    lineTo(p, to);
    p->xd = p->yd = p->zd = 0;
    if (seated) { p->xd = P->steerX; p->zd = P->steerZ; p->yRot = to.yRot; p->xRot = to.xRot; }
    p->fallDistance = 0;
    const float dx = p->x - p->xo, dz = p->z - p->zo, dist = sqrtf(dx * dx + dz * dz);
    float legs = dist * 4.0f;
    if (legs > 1.0f) legs = 1.0f;
    p->walkAnimSpeedO = p->walkAnimSpeed;
    p->walkAnimSpeed += (legs - p->walkAnimSpeed) * 0.4f;
    p->walkAnimPosO = p->walkAnimPos;
    p->walkAnimPos += p->walkAnimSpeed;
    p->yBodyRotO = p->yBodyRot;
    const float want = p->attackAnim > 0 ? p->yRot : dist > 0.05f ? atan2f(-dx, dz) * 57.29578f : p->yBodyRot;
    p->yBodyRot += remainderf(want - p->yBodyRot, 360.0f) * 0.3f;
    float head = remainderf(p->yRot - p->yBodyRot, 360.0f);
    if (head < -75.0f) head = -75.0f;
    if (head > 75.0f) head = 75.0f;
    p->yBodyRot = p->yRot - head;
    while (p->yBodyRot - p->yBodyRotO < -180) p->yBodyRotO -= 360;
    while (p->yBodyRot - p->yBodyRotO >= 180) p->yBodyRotO += 360;
}

void accept() {
    net::Sock k = net::sockAccept(s_listen);
    if (k < 0) return;
    int at = 0;
    const int most = netGuestsHere();
    while (at < most && s_all[at]) at++;
    if (at == most || !g_worldBuilt || g_netClient) { net::sockClose(k); return; }
    With w(0);
    if (!openSession(k, GREETING)) return;
    S->place = at; S->id = ++s_ids;
    s_all[at] = S;
}

#if MAX_LOCAL_PLAYERS == 1
bool playerCanJoin(bool) { return false; }
#endif
void findAnswer() {
    const auto tell = [](unsigned int ip, int port) {
        if (!playerCanJoin(true) || g_level.playerCount > netGuestsHere()) return;
        unsigned char b[128], *o = b;
        memcpy(o, MAGIC, 4); o += 4;
        *o++ = VERSION; *o++ = '!';
        put<unsigned short>(o, (unsigned short)s_wantPort);
        putText(o, playerShownName(0), NAME);
        putText(o, LevelStorage::getActiveName(), 40);
        net::udpSend(s_udp, ip, port, b, (int)(o - b));
    };
    unsigned char b[128];
    unsigned int ip;
    int port;
    for (int i = 0; i < 4 && net::udpRecv(s_udp, b, sizeof b, &ip, &port) >= 6; i++)
        if (!memcmp(b, MAGIC, 4) && b[5] == '?') tell(ip, port);

    if (sysTimeUs() - s_asked < 1000000) return;
    s_asked = sysTimeUs();
    tell(~0u, NET_TOLD_PORT);
}
void findAsk() {
    const unsigned int now = sysTimeUs();
    if (s_udp < 0) { s_udp = net::udpOpen(NET_TOLD_PORT); if (s_udp < 0) s_udp = net::udpOpen(0); s_asked = now - 1000000; }
    if (now - s_asked >= 1000000) {
        s_asked = now;
        unsigned char q[6];
        memcpy(q, MAGIC, 4); q[4] = VERSION; q[5] = '?';
        net::udpSend(s_udp, ~0u, NET_FIND_PORT, q, 6);
#if defined(PLATFORM_PC)
        net::udpSend(s_udp, 0x7F000001, NET_FIND_PORT, q, 6);
#endif
    }
    for (int i = 0; i < s_nFound; i++) if (now - s_found[i].heard > 4000000) s_found[i--] = s_found[--s_nFound];
    unsigned char b[128];
    unsigned int ip;
    int port, n;
    for (int k = 0; k < 8 && (n = net::udpRecv(s_udp, b, sizeof b, &ip, &port)) > 0; k++) {
        Reader r = { b, n };
        char magic[4], who[NAME], world[40];
        for (char& c : magic) c = r.get<char>();
        const int ver = r.get<unsigned char>(), what = r.get<char>();
        const int at = r.get<unsigned short>();
        r.text(who, NAME);
        r.text(world, sizeof world);
        if (!r.ok || memcmp(magic, MAGIC, 4) || what != '!' || !at) continue;
        int i = 0;
        char name[64];
        snprintf(name, sizeof name, "%s%s - %s", ver == VERSION ? "" : "(Other version) ", world, who);
        while (i < s_nFound && (s_found[i].port != at || (s_found[i].ip != ip && strcmp(s_found[i].name, name)))) i++;
        if (i == FOUND) continue;
        if (i == s_nFound) { s_nFound++; s_found[i].ip = ip; s_found[i].port = at; }
        s_found[i].heard = now;
        snprintf(s_found[i].name, sizeof s_found[i].name, "%s", name);
    }
}

void keepNet() {
    const bool host = s_wantPort && g_worldBuilt && !g_netClient;
    if (!host && !s_finding && !s_joinIp && !S && !g_netHost) {
        if (s_listen >= 0) net::sockClose(s_listen);
        if (s_udp >= 0) net::sockClose(s_udp);
        if (s_netOn && !s_wantPort) s_netOn = !net::sockDown();
        return;
    }
    if (!net::sockLocal(NET_LOCAL && g_netLocal)) {
        if (S || g_netHost) return;
        if (s_listen >= 0) net::sockClose(s_listen);
        if (s_udp >= 0) net::sockClose(s_udp);
        s_nFound = 0;
        net::sockDown();
        return;
    }
    s_netOn = true;
    const int up = net::sockUp();
    if (!up) return;
    if (up < 0) {
        if (host) { s_wantPort = 0; hudChatMessage("No network: nobody can join this world."); }
        if (s_joinIp) { s_joinIp = 0; snprintf(s_says, sizeof s_says, "This console is not connected to a network."); }
        return;
    }
    if (host && s_listen < 0) {
        s_listen = net::sockListen(s_wantPort);
        if (s_udp >= 0) net::sockClose(s_udp);
        s_udp = net::udpOpen(NET_FIND_PORT);
        printf(s_listen >= 0 ? "net: open to others on port %d\n" : "net: port %d is taken\n", s_wantPort);
        if (s_listen < 0) { s_wantPort = 0; hudChatMessage("The port is taken: nobody can join this world."); }
    }
    if (s_listen >= 0) { if (s_udp >= 0) findAnswer(); accept(); }
    else if (s_finding) findAsk();
    if (s_joinIp && !S) {
        net::Sock k = net::sockConnect(s_joinIp, s_joinPort);
        s_joinIp = 0;
        if (k < 0 || !openSession(k, CONNECTING)) snprintf(s_says, sizeof s_says, "Could not connect to the host.");
    }
}
}

void netHostOpen(int port) { s_wantPort = port; g_netWanted = port != 0; }
bool netJoinAddress(const char* text) {
    char ip[24];
    snprintf(ip, sizeof ip, "%s", text);
    int port = NET_PORT;
    if (char* c = strchr(ip, ':')) { *c = 0; port = atoi(c + 1); }
    const unsigned int to = net::ipFrom(ip);
    if (!to || port <= 0 || port > 65535 || S) return false;
    s_joinIp = to; s_joinPort = port;
    snprintf(s_says, sizeof s_says, "Connecting to host...");
    return true;
}
void netFind(bool on) { s_finding = on; if (!on) s_nFound = 0; }
int netFound() { return s_nFound; }
const char* netFoundName(int i) { return i >= 0 && i < s_nFound ? s_found[i].name : ""; }
void netJoinFound(int i) {
    if (i < 0 || i >= s_nFound || S) return;
    s_joinIp = s_found[i].ip; s_joinPort = s_found[i].port;
    snprintf(s_says, sizeof s_says, "Connecting to host...");
}
const char* netJoinSays() { return s_says[0] ? s_says : 0; }
bool netJoining() { return s_joinIp || (S && !g_netHost && !S->lost && S->stage != PLAYING); }
void netJoinForget() {
    s_joinIp = 0;
    s_says[0] = 0;
    if (S && !g_netHost && !g_netClient && s_listen < 0) closeSession();
}

static void pump(MenuState& s);
static volatile bool s_hopped = false, s_rebuilt = false;
static void tellHopped();
void netPump(MenuState& s) {
    s_menu = &s;
    if (s_mainThread < 0) s_mainThread = sysThreadId();
    keepNet();
    if (S) { pump(s); return; }
    if (!g_saveRequested) s_saving = SAVE_NO;
    if (s_hopped) tellHopped();
    for (int i = 0; i < NET_GUESTS; i++) if (s_all[i]) { With w(s_all[i]); pump(s); }
}
static void pump(MenuState& s) {
    if (S->stage == CONNECTING) {
        const int c = net::sockConnected(S->sock);
        if (c < 0) S->lost = true;
        if (c > 0) {
            unsigned char b[160], *o = b;
            memcpy(o, MAGIC, 4); o += 4;
            *o++ = VERSION;
            putText(o, playerShownName(0), NAME);
            putText(o, skinNetOption(), 96); strcpy(S->skinSaid, skinNetOption());
            put<unsigned int>(o, netIdOption());
            S->stage = GREETING;
            say(HELLO, b, (int)(o - b));
        }
    }
    if (S->stage != CONNECTING && !S->lost) {
        receive(s);

        const unsigned int t0 = sysTimeUs();
        while (g_netClient && !g_worldBuilt && !S->lost && (s_fetch == WANT || s_fetch == ASKED) && sysTimeUs() - t0 < 12000) {
            guestAsk(); flush();
            net::sockWait(S->sock, 2);
            receive(s);
        }
        if (!S->lost && g_netClient) {
            guestAsk();
            if (!S->ready && g_worldBuilt && !gameSettling()) S->ready = say(READY, 0, 0);
        }
        if (!S->lost) bagPump();
        if (!S->lost && g_netHost) { hostChanges(); hostChunks(); }
        if (!S->lost && sysTimeUs() - S->said > PING_US) say(PING, 0, 0);
        if (!S->lost) flush();
    }
    const unsigned int now = sysTimeUs();
    if (now - S->heard > SILENT_US || (S->txN && now - S->drained > STUCK_US)) S->lost = true;
    if (!S->lost) return;
    if (s_fetch == WANT || s_fetch == ASKED) s_fetch = FAILED;
    if (S->me) {
#if MAX_LOCAL_PLAYERS > 1
        if (gameProgressScreenUp()) return;
        joinSay("left");
        printf("net: %s is gone (silent %u ms, %d bytes waiting)\n", S->name, (now - S->heard) / 1000, S->txN);
        playerGuestUnseat(S->me);
#endif
        closeSession();
        g_netHost = false;
        EACH_GUEST(o) g_netHost = true;
    } else if (g_netClient) {
        if (!g_worldBuilt && s.screen == SCREEN_GAME) return;
        if (!S->refused) snprintf(s_says, sizeof s_says, "Connection to the host was lost.");
        printf("net: connection lost\n");
        if (g_worldBuilt) { quitToMenuNoSave(s); lceGoTo(g_lce, LCE_STARTGAME); }
        else netWorldClosed();
    } else {
        if (s_listen < 0 && !strncmp(s_says, "Connecting", 10)) snprintf(s_says, sizeof s_says, "Could not connect to the host.");
        closeSession();
        printf("net: no connection\n");
    }
}

static void sessionTick();
void netTick() {
    s_tick++;
    if (S) sessionTick();
    else EACH_GUEST(s) { With w(s); sessionTick(); }
    s_fx.clear();
}
static void sessionTick() {
    if (S->lost || S->stage != PLAYING || !g_level.player) return;
    if (S->ready) sayPose(g_level.players[0], false);
    if (g_netHost && S->ready && s_tick % 20 == 0) {
        unsigned char b[19], *o = b;
        put<long long>(o, g_world.time); put<long long>(o, g_world.dayTime);
        *o++ = (unsigned char)((g_world.raining ? 1 : 0) | (g_world.thundering ? 2 : 0) | (S->wake ? 4 : 0));
        S->wake = false;
        *o++ = (unsigned char)g_level.getDifficulty();
        S->radius = worldLoadRadius(&g_world) - 1;
        *o++ = (unsigned char)S->radius;
        say(TIME, b, 19);
    }
    if (g_netClient && S->ready) {
        for (Mate* m : S->mate) if (m && (m->body || m->steps)) bodyTick(bodyAt(m->body, m->pose), m->pose, m->steps, m->swing);
        if (S->body || S->steps) bodyTick(hostBody(), S->pose, S->steps, P->swing);
    }
    playTick();
}
void netGuestTick() {
    LocalPlayer* p = g_level.player;
    Session* s = sessionOf(p);
    if (!s) return;
    With w(s);
    hostTouch(p);
    bodyTick(p, S->pose, S->steps, P->swing);
    if (p->sleeping) p->nightPasses();
}

bool netSaveWait() {
    if (!g_netHost || s_saving == SAVE_RUNS) return false;
    if (s_saving == SAVE_NO) {
        s_saving = SAVE_ASKED; s_saveAsked = sysTimeUs();
        const unsigned char leaving = g_quitAfterSave;
        EACH_GUEST(s) { With w(s); S->refused = false; S->bagIn = !S->ready || S->hop || S->lost || !say(BAG_ASK, &leaving, 1); }
    }
    bool wait = false;
    if (sysTimeUs() - s_saveAsked < 2000000u) EACH_GUEST(s) wait |= !s->bagIn && !s->lost;
    if (!wait) s_saving = SAVE_RUNS;
    return wait;
}

bool netAward(Entity* who, int what, int a, int bits, float x, float y, float z) {
    if (!g_netHost || !onMain()) return false;
    if (!who) who = s_doer ? s_doer->me : g_level.player;
    EACH_GUEST(s) {
        if ((Entity*)s->me != who || !who) continue;
        With w(s);
        unsigned char b[16], *o = b;
        *o++ = (unsigned char)what; put<short>(o, (short)a); *o++ = (unsigned char)bits;
        put(o, x - wireShift()); put(o, y); put(o, z);
        say(AWARD, b, (int)(o - b));
        return true;
    }
    return false;
}
void netBroke(int x, int y, int z, int id, int data) {
    if (s_hearing || !onMain()) return;
    if (!g_netHost) { if (S && S->ready) sayBroke(x, y, z, id, data); return; }
    EACH_GUEST(s) { With w(s); if (S->ready && S != s_deaf) sayBroke(x, y, z, id, data); }
}
void netTook(ItemEntity* e, LocalPlayer* p) {
    EACH_GUEST(s) {
        With w(s);
        bool knows = false;
        for (int i = 0; i < P->nSeen && !knows; i++) knows = P->seen[i].id == e->entityId;
        if (!S->ready || !knows) continue;
        const Session* them = sessionOf(p);
        unsigned char b[6], *o = b;
        put<int>(o, e->entityId);
        *o++ = (unsigned char)(them == S ? 0 : !them ? 1 : 2 + them->place);
        *o++ = e->item.count <= 0;
        if (them == S) handOver(false);
        say(TAKE, b, 6);
    }
}
void netFx(int kind, float x, float y, float z, float a, float b, float c, int d) {
    if (s_fx.size() >= 160 || !onMain() || fabsf(x) > 4000 || fabsf(z) > 4000) return;
    s_fx.push_back(Fx{ (unsigned char)kind, (unsigned short)d, { x, y, z, a, b, c }, s_deaf });
}
bool netEffect(Mob* m, const MobEffectInstance& e) {
    Session* s = sessionOf(m);
    if (!s) return false;
    With w(s);
    sayEffect(e.id, e.amplifier, e.duration, e.ambient);
    return true;
}
bool netHeal(Mob* m, int amount) {
    Session* s = sessionOf(m);
    if (!s) return false;
    With w(s);
    sayEffect(255, 0, amount, false);
    return true;
}
void netAwake() { EACH_GUEST(s) s->wake = true; }
void netFilterSave(MenuState& s) {
    if (!g_netClient) return;
    const bool leaving = g_quitAfterSave;
    if (g_dimHopTarget != DIM_NO_HOP && S && S->ready && !S->hop && !leaving) {
        unsigned char b[16], *o = b;
        const LocalPlayer* p = g_level.players[0];
        const bool bed = p->respawnY >= 0 && p->respawnY < WORLD_H;
        *o++ = (unsigned char)(g_dimHopTarget + 1);
        *o++ = g_dimHopRespawn;
        put<int>(o, bed ? p->respawnX : 0); put<int>(o, bed ? p->respawnY : -1); put<int>(o, bed ? p->respawnZ : 0);
        S->hop = say(HOP, b, 14);
    }
    g_saveRequested = g_quitAfterSave = false;
    g_dimHopTarget = DIM_NO_HOP;
    g_dimHopRespawn = false;
    if (leaving && g_worldBuilt) quitToMenuNoSave(s);
}

void netWorldClosed() {
    if (S && !S->lost && g_netClient && S->ready && g_level.players[0]) {
        for (int i = 0; i < 2000; i++) {
            if (i == 0 || P->bagAsked) { P->bagAsked = P->bagOut.empty() && P->after.empty() ? 0 : 1; if (!P->bagAsked) guestHandIn(false, true); }
            bagPump(); flush();
            if (S->lost || (!S->txN && P->bagOut.empty() && P->after.empty() && !P->bagAsked) || sysTimeUs() - S->drained > 2000000u) break;
            sysSleepUs(5000);
        }
    }
    LevelStorage::netBagForget();
    closeSession();
    for (Session* s : s_all) if (s) { With w(s); closeSession(); }
    playerModelGuestFree();
    g_netHost = g_netClient = false;
    netHostOpen(0);
    if (s_listen >= 0) net::sockClose(s_listen);
    if (s_udp >= 0) net::sockClose(s_udp);
    s_fetch = IDLE;
}

void netBlockWritten(int x, int y, int z) {
    if (s_applying) return;
    if (g_netHost && !onMain()) return;
    if (g_netHost) { EACH_GUEST(s) if (s != s_from) { With w(s); changed(x, y, z); } return; }
    if (!S || S->stage != PLAYING) return;
    if (!S->ready || !settled(x >> 4, z >> 4)) return;
    unsigned char b[8], *o = b;
    put<short>(o, (short)x); *o++ = (unsigned char)y; put<short>(o, (short)z);
    *o++ = worldBlock(&g_world, x, y, z); *o++ = (unsigned char)worldData(&g_world, x, y, z);
    if (!say(EDIT, b, (int)(o - b))) S->lost = true;
}

LocalPlayer* netBody(int i) {
    if (!S || !g_netClient) return 0;
    if (!i) return S->pose.flags & AWAY ? 0 : S->body;
    const Mate* m = i <= MATES ? S->mate[i - 1] : 0;
    return m && !(m->pose.flags & AWAY) ? m->body : 0;
}
const char* netBodyName(int i) { return !S ? "" : !i ? S->name : i <= MATES && S->mate[i - 1] ? S->mate[i - 1]->name : ""; }
int netBodyOf(const LocalPlayer* p) { const Session* s = sessionOf(p); return s ? s->place + 1 : 0; }
const char* netNameOf(const LocalPlayer* p) { const Session* s = sessionOf(p); return s ? s->name : ""; }
int netDimension() { return S ? S->dim : DIM_OVERWORLD; }
int netRadius() { return S ? S->radius : 1; }

int netChunkFetch(int cx, int cz, unsigned char* out, int cap) {
    if (s_fetchAbort || !S || S->lost) return -1;
    s_fetchX = cx; s_fetchZ = cz; s_fetchTo = out; s_fetchCap = cap; s_fetchLen = -1;
    sysBarrier();
    s_fetch = WANT;
    while ((s_fetch == WANT || s_fetch == ASKED) && !s_fetchAbort) {
        if (sysThreadId() == s_mainThread) {
            if (S->lost) break;
            guestAsk();
            if (sysTimeUs() - S->said > PING_US) say(PING, 0, 0);
            flush();
            net::sockWait(S->sock, 5);
            receive(*s_menu);
            if (sysTimeUs() - S->heard > SILENT_US) S->lost = true;
        } else sysSleepUs(1000);
    }
    sysBarrier();
    const int n = s_fetch == DONE ? s_fetchLen : -1;
    s_fetch = IDLE;
    return n;
}
void netFetchAbort(bool on) { s_fetchAbort = on; }

int netDifficulty() { return S ? S->difficulty : 0; }
int netOptions() { return S ? S->options : 0; }
int netRules() { return S ? S->rules : 0; }
void netKick(const LocalPlayer* p) { if (Session* s = sessionOf(p)) { With w(s); refuse("You were kicked from the game"); } }
int netWorldType() { return S ? S->worldType : 0; }
int netGameType() { return S ? S->gameType : 1; }
bool netLoad(World* w) {
    if (!S || !LevelStorage::loadRemote(w, S->seed, S->dim, S->at)) return false;
    g_level.setSpawnPos(S->spawn[0], S->spawn[1], S->spawn[2]);
    if (!P->bag.empty()) {
        Tag0 t(readTag(&P->bag[0], (int)P->bag.size()));
        if (t.t) LevelStorage::netBagRead(t.t);
        std::vector<unsigned char>().swap(P->bag);
    }
    w->time = S->time; w->dayTime = S->dayTime;
    worldUpdateSkyDarken(w);
    return !S->lost;
}

void netEntityTick(Entity* e) {
    if (e->isItemEntity() && !e->getEntityTypeId()) { e->tick(); return; }
    if (told(e)) { if (e->isItemEntity()) glideTick((ItemEntity*)e); else flyTick(e); if (!++e->invulnerableTime) e->removed = true; return; }
    if (e->entityId & REMOTE) { mirrorTick(e); return; }
    if (e->entityRendererId == ER_LIGHTNING_RENDERER) { e->tick(); return; }
    if (e->getEntityTypeId() == EntityTypes::IdFishingHook) { e->tick(); return; }

    if (e->removed) return;
    Tag0 t;
    if (!S || !S->ready || !room(MAX_TAG) || (e->isItemEntity() && !P->tries.empty())) return;
    if (!e->save(t.t)) { e->removed = true; return; }
    ItemEntity* it = e->isItemEntity() ? (ItemEntity*)e : 0;
    if (!++P->tag) P->tag = 1;
    const unsigned char head[2] = { (unsigned char)(it ? it->throwTime : 0), P->tag };
    if (!sayTag(MAKE, head, 2, t.t)) return;
    if (!it && !flies(e)) { e->removed = true; return; }
    e->invulnerableTime = -60;
    if (it) { it->throwTime = P->tag; glideTick(it); }
    else { flightTag(e) = P->tag; flyTick(e); }
}
bool netUse(Entity* e, bool attack) {
    int body = -1;
    for (int i = 0; i < NET_BODIES; i++) if (e && (void*)e == (void*)netBody(i)) body = i;
    if (!S || !S->ready || !(body >= 0 || (e->entityId & REMOTE))) return false;
    sayGear(g_level.players[0]);
    unsigned char b[8], *o = b;
    *o++ = attack ? 0 : 1;
    put<int>(o, body >= 0 ? -2 - body : e->entityId & ~REMOTE);
    if (attack) {
        const Player::Blow w = g_level.players[0]->blow();
        *o++ = (unsigned char)((w.crit ? 1 : 0) | (w.sprint ? 2 : 0)); put<short>(o, (short)Mth::clamp(w.more, -64, 64));
    }
    say(ACT, b, (int)(o - b));
    if (attack || !e->isMob()) return attack;
    const int t = e->getEntityTypeId();
    if (t == EntityTypes::IdVillager || (t == EntityTypes::IdPig && ((Pig*)e)->hasSaddle())) return true;

    const ItemInstance* it = g_level.players[0]->inventory->getSelected();
    return t >= EntityTypes::IdChicken && t <= EntityTypes::IdOcelot && (!it || it->isNull() || !it->getItem()->isFood() ||
           t == EntityTypes::IdWolf || t == EntityTypes::IdOcelot);
}
bool netHurtGuest(Player* p, const DamageSource& src, int dmg) {
    Session* s = sessionOf(p);
    if (!s || !s->ready) return false;
    With w(s);
    if (p->health <= 0 || P->creative) return true;
    Entity* by = src.getEntity();
    unsigned char b[8], *o = b;
    *o++ = (unsigned char)src.msg;
    *o++ = (unsigned char)((src.bypassArmor_ ? 1 : 0) | (src.bypassInvul_ ? 2 : 0) | (src.isFireSource ? 4 : 0) | (src.isProjectile_ ? 8 : 0) |
                           (src.scalesWithDifficulty() ? 16 : 0) | (src.isMagic_ ? 32 : 0));
    put<short>(o, (short)(dmg > 30000 ? 30000 : dmg));
    put<int>(o, !by ? -1 : (void*)by == (void*)g_level.players[0] ? -2 : sessionOf(by) ? -3 - sessionOf(by)->place : by->entityId);
    say(HURT, b, 8);
    return true;
}
void netMovedGuest(LocalPlayer* p) {
    Session* s = sessionOf(p);
    if (!s || !s->ready) return;
    With w(s);
    if (S->hop || !inTheirs(p->x)) return;
    unsigned char b[24] = {}, *o = b + 12;
    put(o, p->x - wireShift()); put(o, p->y); put(o, p->z);
    say(PUSH, b, 24);
}
void netBurnGuest(Entity* e, int seconds) {
    Session* s = sessionOf(e);
    if (!s || !s->ready) return;
    With w(s);
    unsigned char b[14] = {}, *o = b + 12;
    put<short>(o, (short)(seconds > 59 ? 59 : seconds));
    say(PUSH, b, 14);
}
bool netGuestFull(LocalPlayer* p) { const Session* s = sessionOf(p); return s && s->play->full; }
void netBolt(int x, int y, int z) {
    if (!g_netHost || !onMain()) return;
    EACH_GUEST(s) {
        With w(s);
        if (!S->ready || !inTheirs((float)x)) continue;
        unsigned char b[5], *o = b;
        put<short>(o, (short)(x - wireShift())); *o++ = (unsigned char)y; put<short>(o, (short)z);
        say(BOLT, b, 5);
    }
}

void netCrit(Entity* e, bool magic) {
    if (!g_netHost || !onMain()) return;
    EACH_GUEST(s) {
        With w(s);
        if (!S->ready || !inTheirs(e->x)) continue;
        const Session* them = sessionOf(e);
        unsigned char b[5], *o = b;
        put<int>(o, (void*)e == (void*)g_level.players[0] ? -2 : them == s ? -1 : them ? -3 - them->place : e->entityId);
        *o++ = magic;
        say(CRIT, b, 5);
    }
}
static void saySound(float x, float y, float z, const char* name, float volume, float pitch);
void netSound(float x, float y, float z, const char* name, float volume, float pitch) {
    if (!g_netHost || !onMain() || !strcmp(name, "random.eat") || !strcmp(name, "random.drink")) return;
    EACH_GUEST(s) { With w(s); saySound(x, y, z, name, volume, pitch); }
}
static void saySound(float x, float y, float z, const char* name, float volume, float pitch) {
    if (!S->ready || S == s_deaf || S->txN > TX / 2 || !inTheirs(x)) return;
    const float reach = 16.0f * (volume > 1 ? volume : 1), dx = x - S->pose.x, dy = y - S->pose.y, dz = z - S->pose.z;
    if (dx * dx + dy * dy + dz * dz > reach * reach || strlen(name) > 40 || fabsf(x) > 4000 || fabsf(z) > 4000) return;
    unsigned char b[64], *o = b;
    put<short>(o, (short)((x - wireShift()) * 8)); put<short>(o, (short)(y * 8)); put<short>(o, (short)(z * 8));
    *o++ = (unsigned char)(volume > 15 ? 240 : volume * 16);
    *o++ = (unsigned char)(pitch > 3.9f ? 250 : pitch * 64);
    putText(o, name, 48);
    say(SOUND, b, (int)(o - b));
}
void netOpened(Container* c) {
    if (!S || !S->ready) return;
    P->cart = -1;
    for (Entity* e : g_level.entities) {
        if (e->getEntityTypeId() != EntityTypes::IdMinecart || (Container*)(Minecart*)e != c) continue;
        P->open = true;
        P->cart = e->entityId;
        slotsKnown(c);
        unsigned char b[9] = { 0, 0, 0, 0, 0 }, *o = b + 5;
        put<int>(o, e->entityId & ~REMOTE);
        say(OPEN, b, 9);
        return;
    }
    for (TileEntity* te : g_level.tileEntities) {
        if (te->removed || hopper::containerOf(te) != c) continue;
        P->open = true;
        P->ox = te->x; P->oy = te->y; P->oz = te->z;
        slotsKnown(c);
        unsigned char b[5], *o = b;
        put<short>(o, (short)te->x); *o++ = (unsigned char)te->y; put<short>(o, (short)te->z);
        say(OPEN, b, 5);
        return;
    }
}
void netTileChanged(int x, int y, int z) {
    if (g_netHost && !onMain()) return;
    if (g_netHost) {
        EACH_GUEST(s) {
            With w(s);
            if (s == s_from || !inTheirs(x)) continue;
            const int bit = chunkBit((x - wireShift()) >> 4, z >> 4);
            if (bitGet(S->sent, bit)) { bitSet(S->stale, bit); S->anyStale = true; }
        }
        return;
    }
    if (!S || S->stage != PLAYING) return;
    TileEntity* te = g_level.getTileEntity(x, y, z);
    if (!S->ready || !te) return;
    Tag0 t;
    te->save(t.t);
    unsigned char b[5], *o = b;
    put<short>(o, (short)x); *o++ = (unsigned char)y; put<short>(o, (short)z);
    sayTag(TILE, b, 5, t.t);
}

bool netUseHere(Entity* e) {
    const int t = e->getEntityTypeId();
    if (t == EntityTypes::IdMinecart && ((Minecart*)e)->isContainer()) return e->interact();
    if (t != EntityTypes::IdMinecart && t != EntityTypes::IdBoat && !e->isHangingEntity()) return false;
    netUse(e, false);
    return true;
}
void netTraded(Villager* v, int offer) {
    if (!S || !S->ready || !(v->entityId & REMOTE)) return;
    unsigned char b[6], *o = b;
    put<int>(o, v->entityId & ~REMOTE); put<short>(o, (short)offer);
    say(TRADE, b, 6);
}
void netPull(Entity* e, float x, float y, float z) {
    if (!S || !S->ready || !(e->entityId & REMOTE)) return;
    unsigned char b[17], *o = b;
    *o++ = 2; put<int>(o, e->entityId & ~REMOTE); put(o, x); put(o, y); put(o, z);
    say(ACT, b, 17);
}

static void hopped();

void netHopped(const LocalPlayer* who) {
    if (!who) s_rebuilt = true;
    for (int i = 0; i < NET_GUESTS; i++) if (s_all[i] && (!who || s_all[i]->me == who)) s_all[i]->landed = true;
    s_hopped = true;
}
static void tellHopped() { s_hopped = false; if (g_netHost) EACH_GUEST(s) if (s->landed) { With w(s); S->landed = false; hopped(); } s_rebuilt = false; }
static void hopped() {
    LocalPlayer* p = S->me;
    const int dim = g_dimSplit ? dimAtX((int)p->x) : g_dimension;
    S->pose.x = p->x; S->pose.y = p->y; S->pose.z = p->z;
    P->mount = -1;
    if (!S->hop && dim == S->dim) {

        if (s_rebuilt) { memcpy(S->stale, S->sent, sizeof S->stale); S->anyStale = true; }
        return;
    }
    S->dim = dim;
    S->hop = true;
    S->ready = S->asked = S->anyStale = P->open = false;
    S->nChanges = P->nSeen = S->recLen = S->recAt = S->steps = 0;
    memset(S->sent, 0, sizeof S->sent); memset(S->stale, 0, sizeof S->stale);
    unsigned char b[17], *o = b;
    *o++ = (unsigned char)(dim + 1);
    put(o, p->x - wireShift()); put(o, p->y); put(o, p->z); put(o, p->yRot);
    if (!say(HOP, b, 17)) S->lost = true;
}
