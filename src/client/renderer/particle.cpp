#include "render/render_manager.h"
#include "client/renderer/particle.h"
#include "gpu/item_icons.h"
#include "util/prof.h"

extern float g_camX, g_camY, g_camZ;
#include "world/level/world.h"
#include "world/level/levelgen/level_source.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "world/level/level.h"
#include "world/entity/entity.h"
#include "world/entity/local_player.h"
#include "net/net_game.h"
#include "world/item/item_instance.h"

#include "world/entity/tripod_camera.h"
#include "world/level/weather.h"
#include "world/level/tile/tile_shapes.h"
#include "world/level/tile/material.h"
#include "world/level/levelgen/gen_random.h"
#include <cmath>
#include <cstdlib>

void tileForBlock(unsigned char id, unsigned char data, int f, int* col, int* row, unsigned int* tint);

static void particleTile(unsigned char id, unsigned char data, int f, int* col, int* row, unsigned int* tint) {
    tileForBlock(id, data, f, col, row, tint);
    if (id == BLOCK_REDSTONE_WIRE) *tint = 0xFF000080u;
}

extern unsigned int g_brightColor[16];

int g_particles = 1;
extern int g_cloudTicks;

namespace {

enum Kind { K_TERRAIN, K_FLAME, K_SMOKE, K_BUBBLE, K_REDDUST, K_EXPLODE, K_LAVA, K_CRIT, K_SPLASH, K_HEART,
            K_SUSPEND,
            K_HUGE_SEED,
            K_LARGE_EXPLODE,
            K_RAIN,
            K_PORTAL,
            K_SNOWSHOVEL,
            K_NOTE,
            K_SPELL,
            K_ENCHANT,
            K_DRAGONBREATH,
            K_DRIP };

struct P {
    float x, y, z, xo, yo, zo, xd, yd, zd;
    float size, oSize, gravity;
    float r, g, b;
    int   age, lifetime;
    int   tex;
    float uo, vo;
    unsigned char kind;
    bool  active, onGround, noPhysics, terrainAtlas, fullBright;
    bool  itemsAtlas;
    bool  nearCull;
    float xs, ys, zs;
    bool  hitGround;
    int   stuckTime;
};

int passOf(const P* p) {
    if (p->kind == K_HUGE_SEED) return -1;
    if (p->kind == K_LARGE_EXPLODE) return 3;
    return p->itemsAtlas ? 2 : p->terrainAtlas ? 1 : 0;
}

const int MAX_PARTICLES = 384;
P g_pool[MAX_PARTICLES];
void fireworksReset();
void tickFireworks(World* w);

inline float frand() { return (float)rand() / (float)RAND_MAX; }

inline float frandGauss() {
    float u = frand(); if (u < 1e-6f) u = 1e-6f;
    return sqrtf(-2.0f * logf(u)) * cosf(6.2831853f * frand());
}

int s_firstFree = 0;
P* alloc() {
    if (!g_particles) return 0;
    for (int& i = s_firstFree; i < MAX_PARTICLES; i++)
        if (!g_pool[i].active) { g_pool[i] = P(); g_pool[i].active = true; return &g_pool[i++]; }
    return 0;
}

static inline bool tooFar(float x, float y, float z) {
    const float particleDistance = 16.0f;
    float xd = g_camX - x, yd = g_camY - y, zd = g_camZ - z;
    return xd * xd + yd * yd + zd * zd > particleDistance * particleDistance;
}

void baseInit(P* p, float x, float y, float z, float xa, float ya, float za) {
    p->x = p->xo = x; p->y = p->yo = y; p->z = p->zo = z;
    p->r = p->g = p->b = 1.0f;
    p->size = (frand() * 0.5f + 0.5f) * 2.0f;
    p->gravity = 0.0f;
    p->age = 0;
    p->uo = frand() * 3.0f; p->vo = frand() * 3.0f;
    p->lifetime = (int)(4.0f / (frand() * 0.9f + 0.1f));
    p->xd = xa + (frand() * 2 - 1) * 0.4f;
    p->yd = ya + (frand() * 2 - 1) * 0.4f;
    p->zd = za + (frand() * 2 - 1) * 0.4f;
    float speed = (frand() + frand() + 1) * 0.15f;
    float dd = sqrtf(p->xd * p->xd + p->yd * p->yd + p->zd * p->zd);
    if (dd < 1e-4f) dd = 1e-4f;
    float mul = 0.4f * speed / dd;
    p->xd = p->xd * mul;
    p->yd = p->yd * mul + 0.1f;
    p->zd = p->zd * mul;
}

static bool pointInShape(World* w, float x, float y, float z) {
    int bx = (int)x, by = (int)y, bz = (int)z;
    bx -= bx > x; by -= by > y; bz -= bz > z;
    const unsigned char id = worldBlock(w, bx, by, bz);
    if (!isSolidPhys(id)) return false;
    float b[TILE_MAX_BOXES][6];
    const int n = tileShapeBoxes(w, bx, by, bz, id, worldData(w, bx, by, bz), b);
    for (int i = 0; i < n; i++)
        if (x >= b[i][0] && x < b[i][3] && y >= b[i][1] && y < b[i][4] && z >= b[i][2] && z < b[i][5])
            return true;
    return false;
}
static inline bool enters(World* w, float ox, float oy, float oz, float nx, float ny, float nz) {
    return pointInShape(w, nx, ny, nz) && !pointInShape(w, ox, oy, oz);
}

void move(World* w, P* p) {
    if (p->noPhysics) { p->x += p->xd; p->y += p->yd; p->z += p->zd; p->onGround = false; return; }
    float nx = p->x + p->xd;
    if (enters(w, p->x, p->y, p->z, nx, p->y, p->z)) p->xd = 0;
    else p->x = nx;
    float nz = p->z + p->zd;
    if (enters(w, p->x, p->y, p->z, p->x, p->y, nz)) p->zd = 0;
    else p->z = nz;
    float ny = p->y + p->yd;
    if (enters(w, p->x, p->y, p->z, p->x, ny, p->z)) {
        p->onGround = (p->yd < 0); p->yd = 0;
    } else { p->y = ny; p->onGround = false; }
}

void spawnLargeExplode(float x, float y, float z, float xa);

void tickOne(World* w, P* p) {
    p->xo = p->x; p->yo = p->y; p->zo = p->z;

    if (p->kind == K_HUGE_SEED) {
        for (int i = 0; i < 6; i++)
            spawnLargeExplode(p->x + (frand() - frand()) * 4, p->y + (frand() - frand()) * 4,
                              p->z + (frand() - frand()) * 4, p->age / (float)p->lifetime);
        if (++p->age == p->lifetime) p->active = false;
        return;
    }
    if (p->kind == K_LARGE_EXPLODE) {
        if (++p->age == p->lifetime) p->active = false;
        return;
    }
    if (p->age++ >= p->lifetime) { p->active = false; return; }

    switch (p->kind) {
    case K_FLAME:
        move(w, p);
        p->xd *= 0.96f; p->yd *= 0.96f; p->zd *= 0.96f;
        break;
    case K_SMOKE:
        p->tex = 7 - p->age * 8 / p->lifetime;
        p->yd += 0.004f;
        move(w, p);
        if (p->y == p->yo) { p->xd *= 1.1f; p->zd *= 1.1f; }
        p->xd *= 0.96f; p->yd *= 0.96f; p->zd *= 0.96f;
        break;
    case K_SNOWSHOVEL:
        p->tex = 7 - p->age * 8 / p->lifetime;
        p->yd -= 0.03f;
        move(w, p);
        p->xd *= 0.99f; p->yd *= 0.99f; p->zd *= 0.99f;
        if (p->onGround) { p->xd *= 0.7f; p->zd *= 0.7f; }
        break;
    case K_SPELL:
        p->tex = 128 + (7 - p->age * 8 / p->lifetime);
        p->yd += 0.004f;
        move(w, p);
        if (p->y == p->yo) { p->xd *= 1.1f; p->zd *= 1.1f; }
        p->xd *= 0.96f; p->yd *= 0.96f; p->zd *= 0.96f;
        break;
    case K_REDDUST:
        p->tex = 7 - p->age * 8 / p->lifetime;
        move(w, p);
        if (p->y == p->yo) { p->xd *= 1.1f; p->zd *= 1.1f; }
        p->xd *= 0.96f; p->yd *= 0.96f; p->zd *= 0.96f;
        break;
    case K_EXPLODE:
        p->tex = 7 - p->age * 8 / p->lifetime;
        p->yd += 0.004f;
        move(w, p);
        p->xd *= 0.90f; p->yd *= 0.90f; p->zd *= 0.90f;
        if (p->onGround) { p->xd *= 0.7f; p->zd *= 0.7f; }
        break;
    case K_LAVA: {
        float odds = p->age / (float)p->lifetime;
        if (frand() > odds) {
            P* s = alloc();
            if (s) { baseInit(s, p->x, p->y, p->z, p->xd, p->yd, p->zd);
                s->kind = K_SMOKE; s->r = s->g = s->b = frand() * 0.5f;
                s->size *= 0.75f; s->oSize = s->size;
                s->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f)); }
        }
        p->yd -= 0.03f;
        move(w, p);
        p->xd *= 0.999f; p->yd *= 0.999f; p->zd *= 0.999f;
        break;
    }
    case K_PORTAL: {
        float pos = (p->age - 1) / (float)p->lifetime;
        float a = pos;
        pos = -pos + pos * pos * 2;
        pos = 1 - pos;
        p->x = p->xs + p->xd * pos;
        p->y = p->ys + p->yd * pos + (1 - a);
        p->z = p->zs + p->zd * pos;
        break;
    }
    case K_ENCHANT: {
        float pos = (p->age - 1) / (float)p->lifetime;
        pos = 1 - pos;
        float pp = 1 - pos;
        pp = pp * pp; pp = pp * pp;
        p->x = p->xs + p->xd * pos;
        p->y = p->ys + p->yd * pos - pp * 1.2f;
        p->z = p->zs + p->zd * pos;
        break;
    }
    case K_SUSPEND:
        move(w, p);
        p->xd *= 0.99f;
        p->yd *= 0.99f;
        p->zd *= 0.99f;
        break;
    case K_BUBBLE:
        p->yd += 0.002f;
        move(w, p);
        p->xd *= 0.85f; p->yd *= 0.85f; p->zd *= 0.85f;
        if (!isWaterId(worldBlock(w, (int)floorf(p->x), (int)floorf(p->y), (int)floorf(p->z))))
            p->active = false;
        break;
    case K_NOTE:
        move(w, p);
        if (p->y == p->yo) { p->xd *= 1.1f; p->zd *= 1.1f; }
        p->xd *= 0.66f; p->yd *= 0.66f; p->zd *= 0.66f;
        break;
    case K_HEART:
        move(w, p);
        if (p->y == p->yo) { p->xd *= 1.1f; p->zd *= 1.1f; }
        p->xd *= 0.86f; p->yd *= 0.86f; p->zd *= 0.86f;
        break;
    case K_CRIT:
        move(w, p);
        p->g *= 0.96f; p->b *= 0.9f;
        p->xd *= 0.70f; p->yd *= 0.70f; p->zd *= 0.70f;
        p->yd -= 0.02f;
        break;
    case K_SPLASH: {
        p->yd -= 0.04f * p->gravity;
        move(w, p);
        p->xd *= 0.98f; p->yd *= 0.98f; p->zd *= 0.98f;
        int bx = (int)floorf(p->x), by = (int)floorf(p->y), bz = (int)floorf(p->z);
        const Material& m = materialOf(worldBlock(w, bx, by, bz));
        if (m.isLiquid() || m.isSolid()) {
            int d = worldData(w, bx, by, bz);
            float y0 = by + 1.0f - (d >= 8 ? 0 : d + 1) / 9.0f;
            if (p->y < y0) p->active = false;
        }
        break;
    }
    case K_DRAGONBREATH:
        p->tex = (3 * p->age / p->lifetime) + 5;
        if (p->onGround) { p->yd = 0; p->hitGround = true; }
        if (p->hitGround) p->yd += 0.002f;
        move(w, p);
        if (p->y == p->yo) { p->xd *= 1.1f; p->zd *= 1.1f; }
        p->xd *= 0.96f; p->zd *= 0.96f;
        if (p->hitGround) p->yd *= 0.96f;
        return;
    case K_DRIP: {
        p->yd -= p->gravity;
        if (p->stuckTime-- > 0) {
            p->xd *= 0.02f; p->yd *= 0.02f; p->zd *= 0.02f;
            p->tex = 16 * 7 + 1;
        } else {
            p->tex = 16 * 7 + 0;
        }
        move(w, p);
        p->xd *= 0.98f; p->yd *= 0.98f; p->zd *= 0.98f;
        if (p->onGround) {
            p->active = false;
            particlesSplash(p->x, p->y, p->z, 0, 0, 0);
            return;
        }
        int bx = (int)floorf(p->x), by = (int)floorf(p->y), bz = (int)floorf(p->z);
        const Material& m = materialOf(worldBlock(w, bx, by, bz));
        if (m.isLiquid() || m.isSolid()) {
            int d = worldData(w, bx, by, bz);
            float y0 = by + 1.0f - (d >= 8 ? 0 : d + 1) / 9.0f;
            if (p->y < y0) p->active = false;
        }
        return;
    }
    case K_RAIN: {
        p->yd -= p->gravity;
        move(w, p);
        p->xd *= 0.98f; p->yd *= 0.98f; p->zd *= 0.98f;
        int bx = (int)floorf(p->x), by = (int)floorf(p->y), bz = (int)floorf(p->z);
        unsigned char id = worldBlock(w, bx, by, bz);
        const Material& m = materialOf(id);
        if (m.isLiquid() || m.isSolid()) {

            int d = worldData(w, bx, by, bz);
            float y0 = by + 1.0f - (d >= 8 ? 0 : d + 1) / 9.0f;
            if (p->y < y0) p->active = false;
        }
        break;
    }
    default:
        p->yd -= 0.04f * p->gravity;
        move(w, p);
        p->xd *= 0.98f; p->yd *= 0.98f; p->zd *= 0.98f;
        break;
    }
    if (p->onGround) { p->xd *= 0.7f; p->zd *= 0.7f; }
}

}

struct CritEmitter { int entityId; int life; bool magic; };
static CritEmitter g_critEmitters[8];

namespace { struct TellFx {
    TellFx(int kind, float x, float y, float z, float a = 0, float b = 0, float c = 0, int d = 0) { if (!g_fxQuiet++ && g_netHost) netFx(kind, x, y, z, a, b, c, d); }
    ~TellFx() { g_fxQuiet--; }
}; }
void particlesReplay(World* w, int kind, float x, float y, float z, float a, float b, float c, int d) {
    const int X = (int)floorf(x + .5f), Y = (int)floorf(y + .5f), Z = (int)floorf(z + .5f);
    switch (kind) {
        case FX_THROW_POOF: particlesThrowPoof(x, y, z, d); break;
        case FX_BREAKING_ITEM: particlesBreakingItem(x, y, z, d, a, b, c); break;
        case FX_EXPLOSION: particlesExplosion(w, x, y, z); break;
        case FX_LARGE_EXPLODE: particlesLargeExplode(x, y, z); break;
        case FX_EXPLODE_BLAST: particlesExplodeBlast(x, y, z, a, b, c); break;
        case FX_MOB_DEATH: particlesMobDeath(x, y, z, a, b); break;
        case FX_REDSTONE_POOF: particlesRedstonePoof(w, X, Y, Z); break;
        case FX_FLAME: particlesFlame(x, y, z, a, b, c); break;
        case FX_FLAME_SMOKE: particlesFlameSmoke(x, y, z); break;
        case FX_MOB_TILE_SPAWN: particlesMobTileSpawn(X, Y, Z); break;
        case FX_ENDER: particlesEnder(x, y, z, a, b, c); break;
        case FX_HAPPY_VILLAGER: particlesHappyVillager(x, y, z, a, b, c); break;
        case FX_BUBBLE: particlesBubble(x, y, z, a, b, c); break;
        case FX_HEART: particlesHeart(x, y, z, a, b, c); break;
        case FX_ANGRY_VILLAGER: particlesAngryVillager(x, y, z, a, b, c); break;
        case FX_NOTE: particlesNote(x, y, z, a); break;
        case FX_HEART_BURST: particlesHeartBurst(x, y, z, a, b); break;
        case FX_SPLASH: particlesSplash(x, y, z, a, b, c); break;
        case FX_CRIT: particlesCrit(x, y, z, a, b, c); break;
        case FX_MAGIC_CRIT: particlesMagicCrit(x, y, z, a, b, c); break;
        case FX_SMOKE: particlesSmoke(x, y, z, a, b, c); break;
        case FX_DRAGON_BREATH: particlesDragonBreath(x, y, z, a, b, c, d / 64.0f); break;
        case FX_SNOW_SHOVEL: particlesSnowShovel(x, y, z, a, b, c); break;
        case FX_LARGE_SMOKE: particlesLargeSmoke(x, y, z); break;
        case FX_FIREWORK_TRAIL: particlesFireworkTrail(x, y, z, a, b, c); break;
        case FX_MOB_SPELL: particlesMobSpell(x, y, z, a, b, c); break;
        case FX_POTION_SPLASH: particlesPotionSplash(x, y, z, d, (unsigned)(a * 64 + .5f) << 16 | (unsigned)(b * 64 + .5f) << 8 | (unsigned)(c * 64 + .5f)); break;
        case FX_TILE_CRACK: particlesTileCrack(x, y, z, (unsigned char)d, (unsigned char)(d >> 8), a, b, c); break;
    }
}

void particlesReset() {
    for (int i = 0; i < MAX_PARTICLES; i++) g_pool[i].active = false;
    s_firstFree = 0;
    for (int i = 0; i < 8; i++) g_critEmitters[i].life = 0;
    fireworksReset();
}

inline void rotX(float& x, float& y, float& z, float a) {
    float c = cosf(a), s = sinf(a); float ny = y * c + z * s, nz = z * c - y * s; (void)x; y = ny; z = nz;
}
inline void rotY(float& x, float& y, float& z, float a) {
    float c = cosf(a), s = sinf(a); float nx = x * c + z * s, nz = z * c - x * s; (void)y; x = nx; z = nz;
}

void particlesDestroyBlock(World* w, int x, int y, int z, unsigned char id, unsigned char data) {
    if (g_netHost || g_netClient) netBroke(x, y, z, id, data);
    if (tooFar((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f)) return;
    if (id == BLOCK_AIR) return;
    int col = 1, row = 0; unsigned int tint = 0xFFFFFFFFu;
    particleTile(id, data, 1 , &col, &row, &tint);
    int tex = row * 16 + col;

    float tr = 0.6f * ((tint) & 0xff) / 255.0f;
    float tg = 0.6f * ((tint >> 8) & 0xff) / 255.0f;
    float tb = 0.6f * ((tint >> 16) & 0xff) / 255.0f;
    const int SD = 3;
    for (int xx = 0; xx < SD; xx++)
    for (int yy = 1; yy < SD; yy++)
    for (int zz = 0; zz < SD; zz++) {
        float xp = x + (xx + 0.5f) / SD, yp = y + (yy + 0.5f) / SD, zp = z + (zz + 0.5f) / SD;
        P* p = alloc(); if (!p) return;
        baseInit(p, xp, yp, zp, 2 * (xp - x - 0.5f), 2 * (yp - y - 0.5f), 2 * (zp - z - 0.5f));
        p->kind = K_TERRAIN; p->terrainAtlas = true;
        p->tex = tex; p->gravity = 1.0f; p->size /= 2.0f;
        p->r = tr; p->g = tg; p->b = tb;
    }
}

void particlesCrackHit(World* w, int x, int y, int z, unsigned char id, unsigned char data, int face) {
    if (tooFar((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f)) return;
    (void)w;
    if (id == BLOCK_AIR) return;
    int col = 1, row = 0; unsigned int tint = 0xFFFFFFFFu;
    particleTile(id, data, face, &col, &row, &tint);
    int tex = row * 16 + col;
    float tr = 0.6f * ((tint) & 0xff) / 255.0f;
    float tg = 0.6f * ((tint >> 8) & 0xff) / 255.0f;
    float tb = 0.6f * ((tint >> 16) & 0xff) / 255.0f;
    if (face < 0 || face > 5) face = F_TOP;
    const signed char* nrm = kFaceNeighbor[face];

    const float r = 0.1f;
    float xp = x + (nrm[0] ? (nrm[0] > 0 ? 1.0f + r : -r) : r + (1.0f - 2 * r) * frand());
    float yp = y + (nrm[1] ? (nrm[1] > 0 ? 1.0f + r : -r) : r + (1.0f - 2 * r) * frand());
    float zp = z + (nrm[2] ? (nrm[2] > 0 ? 1.0f + r : -r) : r + (1.0f - 2 * r) * frand());
    P* p = alloc(); if (!p) return;
    baseInit(p, xp, yp, zp, 0, 0, 0);
    p->xd *= 0.2f; p->yd = (p->yd - 0.1f) * 0.2f + 0.1f; p->zd *= 0.2f;
    p->kind = K_TERRAIN; p->terrainAtlas = true;
    p->tex = tex; p->gravity = 1.0f; p->size *= 0.6f;
    p->r = tr; p->g = tg; p->b = tb;
}

void particlesTileCrack(float x, float y, float z, unsigned char id, unsigned char data,
                        float xa, float ya, float za) {
    TellFx fx(FX_TILE_CRACK, x, y, z, xa, ya, za, id | data << 8);
    if (id == BLOCK_AIR || tooFar(x, y, z)) return;
    int col = 1, row = 0; unsigned int tint = 0xFFFFFFFFu;
    particleTile(id, data, F_DOWN, &col, &row, &tint);
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, xa, ya, za);
    p->kind = K_TERRAIN; p->terrainAtlas = true;
    p->tex = row * 16 + col; p->gravity = 1.0f; p->size /= 2;
    p->r = 0.6f * ((tint) & 0xff) / 255.0f;
    p->g = 0.6f * ((tint >> 8) & 0xff) / 255.0f;
    p->b = 0.6f * ((tint >> 16) & 0xff) / 255.0f;
}

void particlesEat(float px, float py, float pz, float yawDeg, float pitchDeg,
                  int iconCell, int count) {
    if (tooFar(px, py, pz)) return;
    const float D2R = 3.14159265f / 180.0f;

    float xx = pitchDeg * D2R, yy = -yawDeg * D2R;
    for (int i = 0; i < count; i++) {

        float dx = (frand() - 0.5f) * 0.1f, dy = frand() * 0.1f + 0.1f, dz = 0.0f;
        rotX(dx, dy, dz, xx); rotY(dx, dy, dz, yy);

        float ox = (frand() - 0.5f) * 0.3f, oy = -frand() * 0.6f - 0.3f, oz = 0.6f;
        rotX(ox, oy, oz, xx); rotY(ox, oy, oz, yy);
        P* p = alloc(); if (!p) return;
        baseInit(p, px + ox, py + oy, pz + oz, 0, 0, 0);

        p->xd = dx; p->yd = dy + 0.05f; p->zd = dz;
        p->kind = K_TERRAIN;
        p->itemsAtlas = true;
        p->tex = iconCell;
        p->gravity = 1.0f;
        p->size /= 2.0f;
    }
}

void particlesThrowPoof(float x, float y, float z, int iconCell) {
    TellFx fx(FX_THROW_POOF, x, y, z, 0, 0, 0, iconCell);
    if (tooFar(x, y, z)) return;
    if (iconCell < 0) return;
    for (int i = 0; i < 8; i++) {
        P* p = alloc(); if (!p) return;
        baseInit(p, x, y, z, (frand() - 0.5f) * 0.4f, frand() * 0.3f, (frand() - 0.5f) * 0.4f);
        p->kind = K_TERRAIN;
        p->itemsAtlas = true;
        p->tex = iconCell;
        p->gravity = 1.0f;
        p->size /= 2.0f;
    }
}

void particlesBreakingItem(float x, float y, float z, int iconCell, float xa, float ya, float za) {
    TellFx fx(FX_BREAKING_ITEM, x, y, z, xa, ya, za, iconCell);
    if (tooFar(x, y, z)) return;
    if (iconCell < 0) return;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, xa, ya, za);
    p->kind = K_TERRAIN;
    p->itemsAtlas = true;
    p->tex = iconCell;
    p->gravity = 1.0f;
    p->size /= 2.0f;
}

void particlesExplosion(World* w, float x, float y, float z) {
    TellFx fx(FX_EXPLOSION, x, y, z);
    (void)w;
    P* p = alloc(); if (!p) return;
    p->x = p->xo = x; p->y = p->yo = y; p->z = p->zo = z;
    p->kind = K_HUGE_SEED;
    p->lifetime = 8;
    p->noPhysics = true;
}

namespace {

void spawnLargeExplode(float x, float y, float z, float xa) {
    P* p = alloc(); if (!p) return;
    p->x = p->xo = x; p->y = p->yo = y; p->z = p->zo = z;
    p->kind = K_LARGE_EXPLODE;
    p->lifetime = 6 + rand() % 4;
    p->r = p->g = p->b = (float)0x99 / 255.0f * (frand() * 0.6f + 0.4f);
    p->size = 1.0f - xa * 0.5f;
    p->fullBright = true;
    p->noPhysics = true;
    p->nearCull = true;
}
}

void particlesLargeExplode(float x, float y, float z) {
    TellFx fx(FX_LARGE_EXPLODE, x, y, z);
    if (tooFar(x, y, z)) return;
    spawnLargeExplode(x, y, z, 0.0f);
}

void particlesExplodeBlast(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_EXPLODE_BLAST, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, xa, ya, za);
    p->kind = K_EXPLODE;
    p->xd = xa + (frand() * 2 - 1) * 0.05f;
    p->yd = ya + (frand() * 2 - 1) * 0.05f;
    p->zd = za + (frand() * 2 - 1) * 0.05f;
    p->r = p->g = p->b = frand() * 0.3f + 0.7f;
    p->size = frand() * frand() * 6.0f + 1.0f;
    p->lifetime = (int)(16.0f / (frand() * 0.8f + 0.2f)) + 2;
    p->nearCull = true;
}

void particlesMobDeath(float x, float y, float z, float w, float h) {
    TellFx fx(FX_MOB_DEATH, x, y, z, w, h);
    if (tooFar(x, y, z)) return;
    for (int i = 0; i < 20; i++) {
        P* p = alloc(); if (!p) return;
        baseInit(p, x + (frand() * 2 - 1) * w, y + frand() * h, z + (frand() * 2 - 1) * w,
                 (frand() * 2 - 1) * 0.02f, (frand() * 2 - 1) * 0.02f, (frand() * 2 - 1) * 0.02f);
        p->kind = K_EXPLODE;
        p->r = p->g = p->b = frand() * 0.3f + 0.7f;
        p->size = frand() * frand() * 4.0f + 2.0f;
        p->oSize = p->size;
        p->lifetime = (int)(16.0f / (frand() * 0.8f + 0.2f)) + 2;
    }
}

void particlesRedstonePoof(World* w, int x, int y, int z) {
    TellFx fx(FX_REDSTONE_POOF, (float)x, (float)y, (float)z);
    if (tooFar((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f)) return;
    const float r = 1 / 16.0f;
    for (int i = 0; i < 6; i++) {
        float xx = x + frand(), yy = y + frand(), zz = z + frand();
        if (i == 0 && !isSolidBlocking(worldBlock(w, x, y + 1, z))) yy = y + 1 + r;
        if (i == 1 && !isSolidBlocking(worldBlock(w, x, y - 1, z))) yy = y + 0 - r;
        if (i == 2 && !isSolidBlocking(worldBlock(w, x, y, z + 1))) zz = z + 1 + r;
        if (i == 3 && !isSolidBlocking(worldBlock(w, x, y, z - 1))) zz = z + 0 - r;
        if (i == 4 && !isSolidBlocking(worldBlock(w, x + 1, y, z))) xx = x + 1 + r;
        if (i == 5 && !isSolidBlocking(worldBlock(w, x - 1, y, z))) xx = x + 0 - r;
        if (xx < x || xx > x + 1 || yy < 0 || yy > y + 1 || zz < z || zz > z + 1) {
            P* p = alloc(); if (!p) return;
            baseInit(p, xx, yy, zz, 0, 0, 0);
            p->kind = K_REDDUST; p->xd *= 0.1f; p->yd *= 0.1f; p->zd *= 0.1f;
            p->r = 1.0f; p->g = p->b = frand() * 0.1f;
            p->size *= 0.75f; p->oSize = p->size;
            p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
        }
    }
}

static void flameAt(float fx, float fy, float fz, float xa, float ya, float za) {
    P* p = alloc();
    if (p) { baseInit(p, fx, fy, fz, 0, 0, 0);
        p->kind = K_FLAME; p->noPhysics = true; p->fullBright = true;
        p->xd = p->xd * 0.01f + xa; p->yd = p->yd * 0.01f + ya; p->zd = p->zd * 0.01f + za;
        p->x += (frand() - frand()) * 0.05f;
        p->y += (frand() - frand()) * 0.05f;
        p->z += (frand() - frand()) * 0.05f;
        p->xo = p->x; p->yo = p->y; p->zo = p->z;
        p->oSize = p->size; p->tex = 48;
        p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f)) + 4; }
}

void particlesFlame(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_FLAME, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
    flameAt(x, y, z, xa, ya, za);
}

static void flameSmokeAt(float fx, float fy, float fz) {
    P* p = alloc();
    if (p) { baseInit(p, fx, fy, fz, 0, 0, 0);
        p->kind = K_SMOKE;
        p->xd *= 0.1f; p->yd *= 0.1f; p->zd *= 0.1f;
        p->r = p->g = p->b = frand() * 0.5f; p->size *= 0.75f; p->oSize = p->size;
        p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f)); }
    flameAt(fx, fy, fz, 0, 0, 0);
}

void particlesFlameSmoke(float x, float y, float z) {
    TellFx fx(FX_FLAME_SMOKE, x, y, z); flameSmokeAt(x, y, z); }

void particlesMobTileSpawn(int x, int y, int z) {
    TellFx fx(FX_MOB_TILE_SPAWN, (float)x, (float)y, (float)z);
    for (int i = 0; i < 20; i++) {
        float xP = x + 0.5f + (frand() - 0.5f) * 2;
        float yP = y + 0.5f + (frand() - 0.5f) * 2;
        float zP = z + 0.5f + (frand() - 0.5f) * 2;
        flameSmokeAt(xP, yP, zP);
    }
}

void particlesPortalAnimate(World* w, int xt, int yt, int zt) {
    if (rand() % 100 == 0)
        g_level.playSound(xt + 0.5f, yt + 0.5f, zt + 0.5f, "portal.portal", 0.5f, frand() * 0.4f + 0.8f);
    const bool alongX = worldBlock(w, xt - 1, yt, zt) == BLOCK_PORTAL || worldBlock(w, xt + 1, yt, zt) == BLOCK_PORTAL;
    for (int i = 0; i < 4; i++) {
        float x = xt + frand(), y = yt + frand(), z = zt + frand();
        const int flip = (rand() % 2) * 2 - 1;
        float xa = (frand() - 0.5f) * 0.5f, ya = (frand() - 0.5f) * 0.5f, za = (frand() - 0.5f) * 0.5f;
        if (alongX) { z = zt + 0.5f + 0.25f * flip; za = (frand() * 2) * flip; }
        else        { x = xt + 0.5f + 0.25f * flip; xa = (frand() * 2) * flip; }
        if (tooFar(x, y, z)) continue;
        P* p = alloc(); if (!p) return;

        p->x = p->xo = p->xs = x; p->y = p->yo = p->ys = y; p->z = p->zo = p->zs = z;
        p->xd = xa; p->yd = ya; p->zd = za;
        const float br = frand() * 0.6f + 0.4f;
        p->r = 0.9f * br; p->g = 0.3f * br; p->b = 1.0f * br;
        p->size = p->oSize = frand() * 0.2f + 0.5f;
        p->lifetime = (int)(frand() * 10) + 40;
        p->noPhysics = true;
        p->tex = (int)(frand() * 8);
        p->kind = K_PORTAL;
    }
}

void particlesEnder(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_ENDER, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    p->x = p->xo = p->xs = x; p->y = p->yo = p->ys = y; p->z = p->zo = p->zs = z;
    p->xd = xa; p->yd = ya; p->zd = za;
    const float br = frand() * 0.6f + 0.4f;
    p->r = (0xE5 / 255.0f) * br; p->g = (0x4C / 255.0f) * br; p->b = (0xFF / 255.0f) * br;
    p->size = p->oSize = frand() * 0.2f + 0.5f;
    p->lifetime = (int)(frand() * 10) + 40;
    p->noPhysics = true;
    p->tex = (int)(frand() * 8);
    p->kind = K_PORTAL;
}

unsigned int redstoneDustColour(int data);

static void redDustAt(float x, float y, float z, float rCol, float gCol, float bCol) {
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_REDDUST; p->xd *= 0.1f; p->yd *= 0.1f; p->zd *= 0.1f;
    if (rCol == 0 && gCol == 0 && bCol == 0) rCol = 1;
    float brr = frand() * 0.4f + 0.6f;
    p->r = (frand() * 0.2f + 0.8f) * rCol * brr;
    p->g = (frand() * 0.2f + 0.8f) * gCol * brr;
    p->b = (frand() * 0.2f + 0.8f) * bCol * brr;
    p->size *= 0.75f; p->oSize = p->size;
    p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
}

void particlesRedstoneAnimate(World* w, int x, int y, int z, int id) {
    int data = worldData(w, x, y, z);
    if (id == BLOCK_REDSTONE_WIRE) {
        if (data <= 0) return;
        unsigned int c = redstoneDustColour(data);
        redDustAt(x + 0.5f + (frand() - 0.5f) * 0.2f, y + 1 / 16.0f, z + 0.5f + (frand() - 0.5f) * 0.2f,
                  ((c >> 16) & 0xFF) / 255.0f, ((c >> 8) & 0xFF) / 255.0f, (c & 0xFF) / 255.0f);
    } else if (id == BLOCK_REDSTONE_TORCH_ON) {
        float fx = x + 0.5f + (frand() - 0.5f) * 0.2f, fy = y + 0.7f + (frand() - 0.5f) * 0.2f,
              fz = z + 0.5f + (frand() - 0.5f) * 0.2f;
        const float h = 0.22f, r = 0.27f;
        if      (data == 1) { fx -= r; fy += h; }
        else if (data == 2) { fx += r; fy += h; }
        else if (data == 3) { fz -= r; fy += h; }
        else if (data == 4) { fz += r; fy += h; }
        redDustAt(fx, fy, fz, 0, 0, 0);
    } else {
        static const float OFF[4] = { -1.0f / 16, 1.0f / 16, 3.0f / 16, 5.0f / 16 };
        int dir = data & 3;
        float fx = x + 0.5f + (frand() - 0.5f) * 0.2f, fy = y + 0.4f + (frand() - 0.5f) * 0.2f,
              fz = z + 0.5f + (frand() - 0.5f) * 0.2f, xo = 0, zo = 0;
        float o = (rand() % 2 == 0) ? 5.0f / 16 : -OFF[(data >> 2) & 3];
        if (dir == 0) zo = -o; else if (dir == 2) zo = o; else if (dir == 3) xo = -o; else xo = o;
        redDustAt(fx + xo, fy, fz + zo, 0, 0, 0);
    }
}

void particlesTorchAnimate(World* w, int x, int y, int z, unsigned char dir) {
    float fx = x + 0.5f, fy = y + 0.7f, fz = z + 0.5f;
    const float h = 0.22f, r = 0.27f;
    if      (dir == 1) { fx -= r; fy += h; }
    else if (dir == 2) { fx += r; fy += h; }
    else if (dir == 3) { fz -= r; fy += h; }
    else if (dir == 4) { fz += r; fy += h; }
    flameSmokeAt(fx, fy, fz);
}

void particlesFurnaceFire(int x, int y, int z, unsigned char dir) {
    if (tooFar((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f)) return;
    const float r = 0.52f;
    float fx = x + 0.5f, fz = z + 0.5f;
    float fy = y + frand() * 6.0f / 16.0f;
    float ss = frand() * 0.6f - 0.3f;
    if      (dir == 4) { fx -= r; fz += ss; }
    else if (dir == 5) { fx += r; fz += ss; }
    else if (dir == 2) { fx += ss; fz -= r; }
    else if (dir == 3) { fx += ss; fz += r; }
    else return;
    flameSmokeAt(fx, fy, fz);
}

static P* suspendedTown(float x, float y, float z, float xa, float ya, float za) {
    P* p = alloc(); if (!p) return 0;
    baseInit(p, x, y, z, xa, ya, za);
    float br = frand() * 0.1f + 0.2f;
    p->r = p->g = p->b = br;
    p->tex = 0;
    p->kind = K_SUSPEND;
    p->noPhysics = true;
    p->gravity = 0.0f;
    p->size *= frand() * 0.6f + 0.5f;
    p->xd *= 0.02f; p->yd *= 0.02f; p->zd *= 0.02f;
    p->lifetime = (int)(20.0f / (frand() * 0.8f + 0.2f));
    return p;
}

void particlesSuspended(float x, float y, float z) { suspendedTown(x, y, z, 0, 0, 0); }

void particlesHappyVillager(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_HAPPY_VILLAGER, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
    P* p = suspendedTown(x, y, z, xa, ya, za);
    if (!p) return;
    p->tex = 2 + 16 * 5;
    p->r = p->g = p->b = 1.0f;
}

void particlesBubble(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_BUBBLE, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_BUBBLE; p->tex = 32;
    p->r = p->g = p->b = 1.0f;
    p->size = p->size * (frand() * 0.6f + 0.2f);
    p->xd = xa * 0.2f + (frand() * 2 - 1) * 0.02f;
    p->yd = ya * 0.2f + (frand() * 2 - 1) * 0.02f;
    p->zd = za * 0.2f + (frand() * 2 - 1) * 0.02f;
    p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
}

static P* heartParticle(float x, float y, float z, float xa, float ya, float za) {
    if (tooFar(x, y, z)) return 0;
    P* p = alloc(); if (!p) return 0;
    baseInit(p, x, y, z, xa, ya, za);
    p->kind = K_HEART; p->tex = 80;
    p->r = p->g = p->b = 1.0f;

    p->xd *= 0.01f; p->zd *= 0.01f;
    p->yd = p->yd * 0.01f + 0.1f;
    p->size *= 1.5f;
    p->oSize = p->size;
    p->lifetime = 16;

    return p;
}

void particlesHeart(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_HEART, x, y, z, xa, ya, za);
    heartParticle(x, y, z, xa, ya, za);
}

void particlesAngryVillager(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_ANGRY_VILLAGER, x, y, z, xa, ya, za);
    P* p = heartParticle(x, y + 0.5f, z, xa, ya, za);
    if (p) p->tex = 1 + 16 * 5;
}

void particlesNote(float x, float y, float z, float noteFrac) {
    TellFx fx(FX_NOTE, x, y, z, noteFrac);
    if (tooFar(x, y, z)) return;
    static const unsigned int COL[25] = {
        0x59E800, 0x84CE00, 0xACAC00, 0xCE8400, 0xE85900, 0xF92E00, 0xFF0606, 0xF9002E,
        0xE80059, 0xCE0084, 0xAC00AC, 0x8400CE, 0x5900E8, 0x2E00F9, 0x0606FE, 0x002EF9,
        0x0059E8, 0x0084CE, 0x00ACAC, 0x00CE84, 0x00E859, 0x00F92E, 0x06FE06, 0x2EF900, 0x59E800 };
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_NOTE; p->tex = 64;
    p->xd *= 0.01f; p->yd *= 0.01f; p->zd *= 0.01f;
    p->yd += 0.2f;
    int note = (int)floorf(0.5f + noteFrac * 24.0f);
    if (note < 0) note = 0;
    if (note > 24) note = 24;
    p->r = ((COL[note] >> 16) & 0xFF) / 255.0f;
    p->g = ((COL[note] >> 8) & 0xFF) / 255.0f;
    p->b = (COL[note] & 0xFF) / 255.0f;
    p->size *= 0.75f * 2; p->oSize = p->size;
    p->lifetime = 6;
}

void particlesHeartBurst(float x, float feetY, float z, float w, float h) {
    TellFx fx(FX_HEART_BURST, x, feetY, z, w, h);
    if (tooFar(x, feetY, z)) return;
    for (int i = 0; i < 7; i++) {

        float ja = (frand() * 2 - 1) * 0.02f;
        float jb = (frand() * 2 - 1) * 0.02f;
        float jc = (frand() * 2 - 1) * 0.02f;
        particlesHeart(x + frand() * w * 2.0f - w,
                       feetY + 0.5f + frand() * h,
                       z + frand() * w * 2.0f - w, ja, jb, jc);
    }
}

void particlesSplash(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_SPLASH, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_SPLASH; p->tex = 20;
    p->noPhysics = true;
    p->r = p->g = p->b = 1.0f;

    p->xd *= 0.3f; p->zd *= 0.3f;
    p->yd = frand() * 0.2f + 0.1f;

    p->gravity = 1.0f;
    if (ya == 0 && (xa != 0 || za != 0)) { p->xd = xa; p->yd = ya + 0.1f; p->zd = za; }
    p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
}

static int s_dripsThisTick = 0;
void particlesDripWater(float x, float y, float z) {
    const int DRIPS_PER_TICK = 1;
    if (s_dripsThisTick >= DRIPS_PER_TICK) return;
    if (tooFar(x, y, z)) return;
    s_dripsThisTick++;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_DRIP; p->tex = 16 * 7 + 1;
    p->r = 0x33 / 255.0f; p->g = 0x4c / 255.0f; p->b = 1.0f;
    p->xd = p->yd = p->zd = 0;
    p->gravity = 0.06f;
    p->stuckTime = 40;
    p->lifetime = (int)(64.0f / (frand() * 0.8f + 0.2f));
}

static P* critParticle(float x, float y, float z, float xa, float ya, float za) {
    if (tooFar(x, y, z)) return 0;
    P* p = alloc(); if (!p) return 0;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_CRIT; p->tex = 16 * 4 + 1;
    p->xd = p->xd * 0.1f + xa * 0.4f;
    p->yd = p->yd * 0.1f + ya * 0.4f;
    p->zd = p->zd * 0.1f + za * 0.4f;
    p->r = p->g = p->b = frand() * 0.3f + 0.6f;
    p->size *= 0.75f; p->oSize = p->size;
    p->lifetime = (int)(6.0f / (frand() * 0.8f + 0.6f));
    return p;
}

void particlesCrit(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_CRIT, x, y, z, xa, ya, za);
    critParticle(x, y, z, xa, ya, za);
}

void particlesMagicCrit(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_MAGIC_CRIT, x, y, z, xa, ya, za);
    P* p = critParticle(x, y, z, xa, ya, za);
    if (!p) return;
    p->r *= 0.3f; p->g *= 0.8f;
    p->tex++;
}

void particlesEnchantmentTable(float x, float y, float z, float xa, float ya, float za) {
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    p->x = p->xo = p->xs = x; p->y = p->yo = p->ys = y; p->z = p->zo = p->zs = z;
    p->xd = xa; p->yd = ya; p->zd = za;
    const float br = frand() * 0.6f + 0.4f;
    p->r = (0xE5 / 255.0f) * br; p->g = (0xE5 / 255.0f) * br; p->b = (0xFF / 255.0f) * br;
    p->size = p->oSize = frand() * 0.5f + 0.2f;
    p->lifetime = (int)(frand() * 10) + 30;
    p->noPhysics = true;
    p->tex = (int)(frand() * 26 + 1 + 14 * 16);
    p->kind = K_ENCHANT;
}

void particlesLava(float x, float y, float z) {
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_LAVA; p->fullBright = true; p->tex = 49;
    p->xd *= 0.8f; p->zd *= 0.8f;
    p->yd = frand() * 0.4f + 0.05f;
    p->size *= (frand() * 2.0f + 0.2f); p->oSize = p->size;
    p->lifetime = (int)(16.0f / (frand() * 0.8f + 0.2f));
}

void particlesCritEmitter(int entityId, bool magic) {
    for (int i = 0; i < 8; i++) {
        if (g_critEmitters[i].life > 0) continue;
        g_critEmitters[i].entityId = entityId;
        g_critEmitters[i].life = 3;
        g_critEmitters[i].magic = magic;
        return;
    }
}

static void tickCritEmitters() {
    for (int k = 0; k < 8; k++) {
        CritEmitter& c = g_critEmitters[k];
        if (c.life <= 0) continue;
        c.life--;
        Entity* e = g_level.getEntity(c.entityId);
        for (int i = 0; i < NET_BODIES && !e && g_netClient; i++) if (LocalPlayer* o = netBody(i)) if (o->entityId == c.entityId) e = o;
        if (!e) { c.life = 0; continue; }
        for (int i = 0; i < 16; i++) {
            float xa = frand() * 2 - 1, ya = frand() * 2 - 1, za = frand() * 2 - 1;
            if (xa * xa + ya * ya + za * za > 1) continue;
            float x = e->x + xa * e->bbWidth / 4;
            float y = e->bb.y0 + e->bbHeight / 2 + ya * e->bbHeight / 4;
            float z = e->z + za * e->bbWidth / 4;
            if (c.magic) particlesMagicCrit(x, y, z, xa, ya + 0.2f, za);
            else         particlesCrit(x, y, z, xa, ya + 0.2f, za);
        }
    }
}

void particlesEntityFlame(int entityId, float x, float feetY, float z,
                          float w, float h, float xd, float zd) {
    if (tooFar(x, feetY, z)) return;
    static int s_tick = 0;

    float rx = x + (frand() - 0.5f) * w;
    float ry = feetY + frand() * h;
    float rz = z + (frand() - 0.5f) * w;

    if (s_tick & 1) {

        float lift = (ry < feetY) ? 1.0f : 0.0f;
        P* p = alloc();
        if (p) { baseInit(p, rx, ry + lift, rz, 0, 0, 0);
            p->kind = K_SMOKE;
            p->xd = p->xd * 0.1f + xd * 0.5f;
            p->yd *= 0.1f;
            p->zd = p->zd * 0.1f + zd * 0.5f;
            p->r = p->g = p->b = frand() * 0.5f; p->size *= 0.75f; p->oSize = p->size;
            p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f)) / 2 + 1;
        }
    }
    s_tick++;
}

static P* smokeParticle(float x, float y, float z, float xa, float ya, float za) {
    if (tooFar(x, y, z)) return 0;
    P* p = alloc(); if (!p) return 0;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_SMOKE;
    p->xd = p->xd * 0.1f + xa; p->yd = p->yd * 0.1f + ya; p->zd = p->zd * 0.1f + za;
    p->r = p->g = p->b = frand() * 0.5f; p->size *= 0.75f; p->oSize = p->size;
    p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
    return p;
}
void particlesSmoke(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_SMOKE, x, y, z, xa, ya, za); smokeParticle(x, y, z, xa, ya, za); }

void particlesDragonBreath(float x, float y, float z, float xa, float ya, float za, float power) {
    TellFx fx(FX_DRAGON_BREATH, x, y, z, xa, ya, za, (int)(power * 64));
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_DRAGONBREATH;
    p->xd = xa; p->yd = ya; p->zd = za;
    p->r = (0xdf - 0xb7) / 255.0f * frand() + 0xb7 / 255.0f;
    p->g = 0;
    p->b = (0xf9 - 0xd2) / 255.0f * frand() + 0xd2 / 255.0f;
    p->size *= 0.75f; p->oSize = p->size;
    p->lifetime = (int)(20 / (frand() * 0.8f + 0.2f));
    p->noPhysics = false;
    p->fullBright = true;
    p->hitGround = false;
    p->tex = 5;
    if (power != 1.0f) {
        p->xd *= power;
        p->yd = (p->yd - 0.1f) * power + 0.1f;
        p->zd *= power;
    }
}

void particlesEndPortal(float x, float y, float z) {
    P* p = smokeParticle(x, y, z, 0, 0, 0);
    if (p) p->r = p->g = p->b = 0x4C / 255.0f;
}

void particlesSnowShovel(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_SNOW_SHOVEL, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, xa, ya, za);
    p->kind = K_SNOWSHOVEL;
    p->xd = p->xd * 0.1f + xa; p->yd = p->yd * 0.1f + ya; p->zd = p->zd * 0.1f + za;
    p->r = p->g = p->b = 1 - frand() * 0.3f;
    p->size *= 0.75f; p->oSize = p->size;
    p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
}

void particlesLargeSmoke(float x, float y, float z) {
    TellFx fx(FX_LARGE_SMOKE, x, y, z);
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    const float scale = 2.5f;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_SMOKE;
    p->xd *= 0.1f; p->yd *= 0.1f; p->zd *= 0.1f;
    p->r = p->g = p->b = frand() * 0.5f;
    p->size *= 0.75f * scale; p->oSize = p->size;
    p->lifetime = (int)(scale * 8.0f / (frand() * 0.8f + 0.2f));
}

static void emitAmbient(World* w, float px, float py, float pz) {
    int cx = (int)floorf(px), cy = (int)floorf(py), cz = (int)floorf(pz);
    const int r = 16;

    int freeSlots = 0;
    for (int k = 0; k < MAX_PARTICLES; k++) if (!g_pool[k].active) freeSlots++;
    int susp = 0;

    const bool bedrockFog = activeLevelSource().hasBedrockFog();
    for (int i = 0; i < 100; i++) {
        int bx = cx + (rand() % r) - (rand() % r);
        int by = cy + (rand() % r) - (rand() % r);
        int bz = cz + (rand() % r) - (rand() % r);
        unsigned char id = worldBlock(w, bx, by, bz);

        if (id == BLOCK_AIR) {

            const int RESERVE = 96;
            int budget = (freeSlots - RESERVE) / 24;
            if (budget > 12) budget = 12;
            if (bedrockFog && susp < budget && (rand() % 8) > by) {
                particlesSuspended(bx + frand(), by + frand(), bz + frand());
                susp++;
            }
        } else if (id != BLOCK_AIR) {

            Tile::tiles[id]->animateTick(w, bx, by, bz);
        }

    }
}

static void tickRain(World* w, float px, float py, float pz) {
    static int rainSoundTime = 0;
    float rainLevel = weatherRainLevel(w, 1);
    if (rainLevel == 0) return;
    rainLevel /= 2;

    gen::Random random((long long)g_cloudTicks * 312987231LL);
    int x0 = (int)floorf(px), y0 = (int)floorf(py), z0 = (int)floorf(pz);
    const int r = 10;
    float rainPosX = 0, rainPosY = 0, rainPosZ = 0;
    int rainPosSamples = 0;

    int rainCount = g_particles ? (int)(100 * rainLevel * rainLevel) : 0;
#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    const int RAIN_SAMPLES = 25;
#else
    const int RAIN_SAMPLES = 8;
#endif
    if (rainCount > RAIN_SAMPLES) rainCount = RAIN_SAMPLES;

    const int RESERVE = 96, RAIN_SHARE = 16;
    int freeSlots = 0;
    for (int k = 0; k < MAX_PARTICLES; k++) if (!g_pool[k].active) freeSlots++;
    int budget = (freeSlots - RESERVE) / RAIN_SHARE, spent = 0;

#if defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    const int RAIN_DROPS_PER_TICK = 8;
#else
    const int RAIN_DROPS_PER_TICK = 2;
#endif
    if (budget > RAIN_DROPS_PER_TICK) budget = RAIN_DROPS_PER_TICK;

    for (int i = 0; i < rainCount; i++) {
        int x = x0 + random.nextInt(r) - random.nextInt(r);
        int z = z0 + random.nextInt(r) - random.nextInt(r);
        int y = worldTopRainBlock(w, x, z);
        int t = worldBlock(w, x, y - 1, z);
        if (y <= y0 + r && y >= y0 - r && weatherBiomeRains(w, x, z) && weatherBiomeTemperature(w, x, z) >= 0.2f) {
            float xa = random.nextFloat(), za = random.nextFloat();
            if (t > 0) {
                float box[TILE_MAX_BOXES][6];
                float shapeY0 = tileShapeBoxes(w, x, y - 1, z, (unsigned char)t, worldData(w, x, y - 1, z), box) > 0
                                ? box[0][1] - (y - 1) : 0.0f;
                float yy = y + 0.1f - shapeY0;
                if (isLavaId((unsigned char)t)) {
                    particlesSmoke(x + xa, yy, z + za);
                } else {
                    if (random.nextInt(++rainPosSamples) == 0) {
                        rainPosX = x + xa; rainPosY = yy; rainPosZ = z + za;
                    }
                    if (spent < budget) {
                        P* p = alloc();
                        if (p) {
                            baseInit(p, x + xa, yy, z + za, 0, 0, 0);
                            p->kind = K_RAIN;
                            p->xd *= 0.3f;
                            p->yd = frand() * 0.2f + 0.1f;
                            p->zd *= 0.3f;
                            p->r = p->g = p->b = 1.0f;
                            p->tex = 16 + 3 + random.nextInt(4);
                            p->gravity = 0.06f;
                            p->noPhysics = true;
                            p->lifetime = (int)(8 / (frand() * 0.8f + 0.2f));
                            spent++;
                        }
                    }
                }
            }
        }
    }
    profAdd(PROFC_RAINDROPS, spent);

    if (rainPosSamples > 0 && random.nextInt(3) < rainSoundTime++) {
        rainSoundTime = 0;
        if (rainPosY > py + 1 && worldTopRainBlock(w, x0, z0) > y0)
            g_level.playSound(rainPosX, rainPosY, rainPosZ, "ambient.weather.rain", 0.1f, 0.5f);
        else
            g_level.playSound(rainPosX, rainPosY, rainPosZ, "ambient.weather.rain", 0.2f, 1.0f);
    }
}

void particlesTick(World* w, float px, float py, float pz) {
    FxQuiet own;
    s_dripsThisTick = 0;
    for (int i = 0; i < MAX_PARTICLES; i++)
        if (g_pool[i].active) tickOne(w, &g_pool[i]);
    s_firstFree = 0;
    tickCritEmitters();
    tickFireworks(w);
    emitAmbient(w, px, py, pz);
    tickRain(w, px, py, pz);
}

namespace {
#if defined(PLATFORM_PC)
const int MAX_SPARKS = 4000;
#else
const int MAX_SPARKS = 320;
#endif
struct Spark {
    float x, y, z, xo, yo, zo, xd, yd, zd, size;
    short age, lifetime;
    unsigned char kind;
    unsigned char r, g, b, fr, fg, fb;
    bool fades, trail, flicker;
};
Spark g_sparks[MAX_SPARKS];
int   g_sparkCount = 0, g_sparkNext = 0;

Spark* sparkAlloc() {
    if (!g_particles || g_sparkCount >= MAX_SPARKS) return 0;
    while (g_sparks[g_sparkNext].kind) g_sparkNext = (g_sparkNext + 1) % MAX_SPARKS;
    g_sparkCount++;
    return &g_sparks[g_sparkNext];
}
Spark* sparkNew(float x, float y, float z, float xa, float ya, float za) {
    Spark* s = sparkAlloc();
    if (!s) return 0;
    s->x = s->xo = x; s->y = s->yo = y; s->z = s->zo = z;
    s->xd = xa; s->yd = ya; s->zd = za;
    s->size = (frand() * 0.5f + 0.5f) * 2.0f * 0.75f;
#if !defined(PLATFORM_PC)
    s->size *= 2;
#endif
    s->age = 0; s->lifetime = (short)(48 + rand() % 12);
    s->kind = 1;
    s->r = s->g = s->b = 255;
    s->fades = s->trail = s->flicker = false;
    return s;
}

void sparkTick(World* w, Spark* s) {
    s->xo = s->x; s->yo = s->y; s->zo = s->z;
    if (s->age++ >= s->lifetime) { s->kind = 0; g_sparkCount--; return; }
    if (s->kind == 2) return;
    if (s->fades && s->age > s->lifetime / 2) {
        s->r = (unsigned char)(s->r + (s->fr - s->r) * 0.2f);
        s->g = (unsigned char)(s->g + (s->fg - s->g) * 0.2f);
        s->b = (unsigned char)(s->b + (s->fb - s->b) * 0.2f);
    }
    s->yd -= 0.004f;
    const float nx = s->x + s->xd, ny = s->y + s->yd, nz = s->z + s->zd;

    if (isSolidPhys(worldBlock(w, (int)floorf(nx), (int)floorf(ny), (int)floorf(nz)))) s->xd = s->yd = s->zd = 0;
    else { s->x = nx; s->y = ny; s->z = nz; }
    s->xd *= 0.91f; s->yd *= 0.91f; s->zd *= 0.91f;
#if defined(PLATFORM_PC)
    const int every = 2, room = 0;
#else
    const int every = 8, room = MAX_SPARKS / 2;
#endif
    if (s->trail && s->age < s->lifetime / 2 && (s->age + s->lifetime) % every == 0 &&
        MAX_SPARKS - g_sparkCount > room) {
        if (Spark* t = sparkNew(s->x, s->y, s->z, 0, 0, 0)) {
            t->r = s->r; t->g = s->g; t->b = s->b;
            t->age = t->lifetime / 2;
            t->fades = s->fades; t->fr = s->fr; t->fg = s->fg; t->fb = s->fb;
            t->flicker = s->flicker;
        }
    }
}

struct Burst { bool on, twinkle; float x, y, z, xd, yd, zd; int age, life; Firework fw; };
const int MAX_BURSTS = 16;
Burst g_bursts[MAX_BURSTS];

struct LateSound { const char* name; float x, y, z, pitch; int delay; };
LateSound g_late[MAX_BURSTS * 2];

float camDistSq(float x, float y, float z) {
    const float dx = g_camX - x, dy = g_camY - y, dz = g_camZ - z;
    return dx * dx + dy * dy + dz * dz;
}
const float BLAST_RANGE = 16.0f * 20;

void blastSound(const Burst& b, const char* near, const char* far, float pitch) {
    const float d2 = camDistSq(b.x, b.y, b.z);
    const char* name = d2 < 256.0f ? near : far;
    if (d2 <= 100.0f) { g_level.playSound(b.x, b.y, b.z, name, 1.0f, pitch, BLAST_RANGE); return; }
    for (unsigned i = 0; i < sizeof g_late / sizeof g_late[0]; i++)
        if (!g_late[i].name) {
            g_late[i] = (LateSound){ name, b.x, b.y, b.z, pitch, (int)(sqrtf(d2) / 40.0f * 20.0f) };
            return;
        }
}

struct Sparkler {
    const Burst& b; const FireworkStar& s; float keep, acc;
    Sparkler(const Burst& b, const FireworkStar& s, int total) : b(b), s(s), keep(1), acc(0.999f) {
#if !defined(PLATFORM_PC)
        const float d2 = camDistSq(b.x, b.y, b.z);
        int want = d2 < 32 * 32 ? 130 : d2 < 64 * 64 ? 80 : 40;
        const int share = (MAX_SPARKS - g_sparkCount) / 2;
        if (want > share) want = share;
        keep = want / (float)total;
#else
        (void)total;
#endif
    }
    void add(float xa, float ya, float za) {
        acc += keep;
        if (acc < 1) return;
        acc -= 1;
        Spark* p = sparkNew(b.x, b.y, b.z, xa, ya, za);
        if (!p) return;
        const int c = dyeRgb(s.color[rand() % s.nColors]);
        p->r = (unsigned char)(c >> 16); p->g = (unsigned char)(c >> 8); p->b = (unsigned char)c;
        p->trail = s.trail; p->flicker = s.flicker;
        if (s.nFade) {
            const int f = dyeRgb(s.fade[rand() % s.nFade]);
            p->fades = true;
            p->fr = (unsigned char)(f >> 16); p->fg = (unsigned char)(f >> 8); p->fb = (unsigned char)f;
        }
    }
    void ball(float speed, int r) {
        for (int y = -r; y <= r; y++)
            for (int x = -r; x <= r; x++)
                for (int z = -r; z <= r; z++) {
                    const float xa = x + (frand() - frand()) * 0.5f, ya = y + (frand() - frand()) * 0.5f,
                                za = z + (frand() - frand()) * 0.5f;
                    float d = sqrtf(xa * xa + ya * ya + za * za) / speed + frandGauss() * 0.05f;
                    if (fabsf(d) < 0.01f) d = 0.01f;
                    add(xa / d, ya / d, za / d);
                    if (y != -r && y != r && x != -r && x != r) z += r * 2 - 1;
                }
    }
    void shape(const float (*pt)[2], int n, float turn) {
        const float speed = 0.5f, spin = frand() * 3.14159265f;
        add(pt[0][0] * speed, pt[0][1] * speed, 0);
        for (int k = 0; k < 3; k++) {
            const float a = spin + k * 3.14159265f * turn, sa = sinf(a), ca = cosf(a);
            for (int i = 1; i < n; i++)
                for (int q = 1; q <= 4; q++) {
                    const float px = (pt[i - 1][0] + (pt[i][0] - pt[i - 1][0]) * q * 0.25f) * speed;
                    const float py = (pt[i - 1][1] + (pt[i][1] - pt[i - 1][1]) * q * 0.25f) * speed;
                    add(-px * ca, py, -px * sa);
                    add(px * ca, py, px * sa);
                }
        }
    }
    void burst() {
        const float ox = frandGauss() * 0.05f, oz = frandGauss() * 0.05f;
        for (int i = 0; i < 70; i++)
            add(b.xd * 0.5f + frandGauss() * 0.15f + ox, b.yd * 0.5f + frand() * 0.5f,
                b.zd * 0.5f + frandGauss() * 0.15f + oz);
    }
};

void explodeStar(const Burst& b, const FireworkStar& s) {
    static const float kStar[6][2] = { { 0, 1 }, { 0.3455f, 0.309f }, { 0.9511f, 0.309f }, { 0.37959f, -0.12653f },
                                       { 0.61224f, -0.80408f }, { 0, -0.35918f } };
    static const float kCreeper[12][2] = { { 0, .2f }, { .2f, .2f }, { .2f, .6f }, { .6f, .6f }, { .6f, .2f }, { .2f, .2f },
                                           { .2f, 0 }, { .4f, 0 }, { .4f, -.6f }, { .2f, -.6f }, { .2f, -.4f }, { 0, -.4f } };
    switch (s.type) {
        case 1:  Sparkler(b, s, 386).ball(0.5f, 4); break;
        case 2:  Sparkler(b, s, 121).shape(kStar, 6, 0.34f); break;
        case 3:  Sparkler(b, s, 265).shape(kCreeper, 12, 0.034f); break;
        case 4:  Sparkler(b, s, 70).burst(); break;
        default: Sparkler(b, s, 98).ball(0.25f, 2); break;
    }
    if (Spark* f = sparkNew(b.x, b.y, b.z, 0, 0, 0)) {
        const int c = dyeRgb(s.color[0]);
        f->kind = 2; f->lifetime = 4;
        f->r = (unsigned char)(c >> 16); f->g = (unsigned char)(c >> 8); f->b = (unsigned char)c;
    }
}

void fireworksReset() {
    for (int i = 0; i < MAX_SPARKS; i++) g_sparks[i].kind = 0;
    for (int i = 0; i < MAX_BURSTS; i++) g_bursts[i].on = false;
    for (unsigned i = 0; i < sizeof g_late / sizeof g_late[0]; i++) g_late[i].name = 0;
    g_sparkCount = 0;
}

void tickFireworks(World* w) {
    for (int i = 0; i < MAX_BURSTS; i++) {
        Burst& b = g_bursts[i];
        if (!b.on) continue;
        if (b.age == 0) {
            bool large = b.fw.n >= 3;
            for (int k = 0; k < b.fw.n; k++) if (b.fw.star[k].type == 1) large = true;
            blastSound(b, large ? "fireworks.large" : "fireworks.blast",
                       large ? "fireworks.large_far" : "fireworks.blast_far", 0.95f + frand() * 0.1f);
        }
        if (b.age % 2 == 0 && b.age / 2 < b.fw.n) explodeStar(b, b.fw.star[b.age / 2]);
        if (++b.age > b.life) {
            if (b.twinkle) blastSound(b, "fireworks.twinkle", "fireworks.twinkle_far", 0.9f + frand() * 0.15f);
            b.on = false;
        }
    }
    for (unsigned i = 0; i < sizeof g_late / sizeof g_late[0]; i++)
        if (g_late[i].name && --g_late[i].delay <= 0) {
            g_level.playSound(g_late[i].x, g_late[i].y, g_late[i].z, g_late[i].name, 1.0f, g_late[i].pitch, BLAST_RANGE);
            g_late[i].name = 0;
        }
    if (g_sparkCount)
        for (int i = 0; i < MAX_SPARKS; i++)
            if (g_sparks[i].kind) sparkTick(w, &g_sparks[i]);
}
}

int particlesSparkCount() { return g_sparkCount; }

void particlesFireworkTrail(float x, float y, float z, float xa, float ya, float za) {
    TellFx fx(FX_FIREWORK_TRAIL, x, y, z, xa, ya, za);
    if (tooFar(x, y, z)) return;
#if !defined(PLATFORM_PC)
    static unsigned char skip;
    if (++skip & 1) return;
#endif
    sparkNew(x, y, z, xa, ya, za);
}

void particlesFirework(float x, float y, float z, float xd, float yd, float zd, const ItemExtra& firework) {
    TellFx fx(FX_FIREWORK, x, y, z, xd, yd, zd);
    Firework fw;
    if (!fireworkGet(firework, &fw) || !fw.n) return;
    for (int i = 0; i < MAX_BURSTS; i++) {
        Burst& b = g_bursts[i];
        if (b.on) continue;
        b.on = true; b.twinkle = false;
        b.x = x; b.y = y; b.z = z; b.xd = xd; b.yd = yd; b.zd = zd;
        b.age = 0; b.life = fw.n * 2 - 1; b.fw = fw;
        for (int k = 0; k < fw.n; k++) if (fw.star[k].flicker) b.twinkle = true;
        if (b.twinkle) b.life += 15;
        return;
    }
}

namespace {
struct PVertex { float u, v; unsigned int color; float x, y, z; };
}

void particlesRender(World* w, float yawDeg, float pitchDeg, float alpha,
                     const Texture* terrain, const Texture* misc, const Texture* items,
                     const Texture* explosion) {

    int nPass[4] = { 0, 0, 0, 0 };
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!g_pool[i].active) continue;
        int pp = passOf(&g_pool[i]);
        if (pp >= 0) nPass[pp]++;
    }
    int total = nPass[0] + nPass[1] + nPass[2] + nPass[3] + g_sparkCount;
    if (total == 0) return;
    profAdd(PROFC_PARTICLES, total);

    const float D2R = 3.14159265f / 180.0f;
    float cy = cosf(yawDeg * D2R), sy = sinf(yawDeg * D2R);
    float cp = cosf(pitchDeg * D2R), sp = sinf(pitchDeg * D2R);
    float fx = -cp * sy, fy = sp, fz = cp * cy;
    float rx = cy, ry = 0.0f, rz = sy;
    float ux = fy * rz, uy = fz * rx - fx * rz, uz = -fy * rx;

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixSetIdentity();
    { RenderVec3 b = { -g_relBaseX, -g_relBaseY, -g_relBaseZ }; g_renderer.MatrixTranslateV(&b); }
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);

    for (int pass = 0; pass < 4; pass++) {
        bool terr = (pass == 1);
        int count = nPass[pass];
        if (count == 0) continue;
        const Texture* tx = pass == 0 ? misc : pass == 1 ? terrain : pass == 2 ? items : explosion;
        if (tx) textureBindNoMip(tx); else continue;

        PVertex* v = (PVertex*)g_renderer.FrameAlloc(count * 6 * sizeof(PVertex));
        if (!v) break;

        int n = 0;
        for (int i = 0; i < MAX_PARTICLES; i++) {
            P* p = &g_pool[i];
            if (!p->active) continue;
            if (passOf(p) != pass) continue;

            if (p->kind == K_SMOKE && g_photoPending && !g_photoIsIcon) {
                float dx = p->x - g_photoX, dz = p->z - g_photoZ;
                if (dx * dx + dz * dz < 1.0f && p->y > g_photoY - 0.5f) continue;
            }

            float sz = p->size;
            float sfrac = (p->age + alpha) / (float)p->lifetime;
            if (p->kind == K_FLAME) sz = p->oSize * (1 - sfrac * sfrac * 0.5f);
            else if (p->kind == K_LAVA) sz = p->oSize * (1 - sfrac * sfrac);
            else if (p->kind == K_PORTAL) { float s = 1 - sfrac; s = s * s; sz = p->oSize * (1 - s); }
            else if (p->kind == K_SMOKE || p->kind == K_REDDUST || p->kind == K_CRIT ||
                     p->kind == K_SNOWSHOVEL || p->kind == K_DRAGONBREATH) {
                float l = sfrac * 32.0f; if (l > 1) l = 1; if (l < 0) l = 0; sz = p->oSize * l;
            }
            float r = 0.1f * sz;

            float x = p->xo + (p->x - p->xo) * alpha;
            float y = p->yo + (p->y - p->yo) * alpha;
            float z = p->zo + (p->z - p->zo) * alpha;

            if (p->nearCull) {
                float dx = x - g_camX, dy = y - g_camY, dz = z - g_camZ;
                if (dx * dx + dy * dy + dz * dz < 3.0f * 3.0f) continue;
            }

            const float uoPx = floorf(p->uo * 4.0f), voPx = floorf(p->vo * 4.0f);
            float u0, u1, v0, v1;
            if (pass == 3) {

                int tex = (int)((p->age + alpha) * 15 / p->lifetime);
                if (tex > 15) continue;
                const float HTE = (1.0f / 128.0f) / 64.0f;
                u0 = (tex % 4) / 4.0f + HTE; u1 = u0 + 0.25f - 2 * HTE;
                v0 = (tex / 4) / 4.0f + HTE; v1 = v0 + 0.25f - 2 * HTE;
                r = 2.0f * p->size;
            } else if (p->itemsAtlas) {

                const float INV = 1.0f / 512.0f, HT = INV / 64.0f;
                float cx, cy; flatIconCell(p->tex, &cx, &cy);
                float ub = (cx + uoPx) * INV;
                float vb = (cy + voPx) * INV;
                u0 = ub + HT; u1 = ub + 4.0f * INV - HT;
                v0 = vb + HT; v1 = vb + 4.0f * INV - HT;
            } else if (terr) {
                const float HTT = (1.0f / 256.0f) / 64.0f;
                float ub = ((p->tex & 15) + uoPx / 16.0f) / 16.0f;
                float vb = ((p->tex >> 4) + voPx / 16.0f) / 16.0f;
                u0 = ub + HTT; u1 = ub + 1.0f / 16.0f / 4 - HTT;
                v0 = vb + HTT; v1 = vb + 1.0f / 16.0f / 4 - HTT;
            } else {
                const float HTM = (1.0f / 128.0f) / 64.0f;
                float ub = (p->tex % 16) / 16.0f, vb = (p->tex / 16) / 16.0f;
                u0 = ub + HTM; u1 = ub + 1.0f / 16.0f - HTM;
                v0 = vb + HTM; v1 = vb + 1.0f / 16.0f - HTM;
            }

            unsigned int M = 255, MG = 255, MB = 255;
            if (!p->fullBright) {
                const unsigned int lc = lightColorAt(w, (int)floorf(p->x), (int)floorf(p->y), (int)floorf(p->z));
                M = lc & 0xFF; MG = (lc >> 8) & 0xFF; MB = (lc >> 16) & 0xFF;

                if (p->kind == K_PORTAL || p->kind == K_ENCHANT) {
                    float pos = p->age / (float)p->lifetime;
                    pos = pos * pos; pos = pos * pos;
                    M  = (unsigned int)(M  * (1 - pos) + 255 * pos);
                    MG = (unsigned int)(MG * (1 - pos) + 255 * pos);
                    MB = (unsigned int)(MB * (1 - pos) + 255 * pos);
                }
            }
            unsigned int R = (unsigned int)(p->r * M); if (R > 255) R = 255;
            unsigned int G = (unsigned int)(p->g * MG); if (G > 255) G = 255;
            unsigned int B = (unsigned int)(p->b * MB); if (B > 255) B = 255;
            unsigned int col = 0xFF000000u | (B << 16) | (G << 8) | R;

            float TLx = x - rx*r + ux*r, TLy = y - ry*r + uy*r, TLz = z - rz*r + uz*r;
            float TRx = x + rx*r + ux*r, TRy = y + ry*r + uy*r, TRz = z + rz*r + uz*r;
            float BRx = x + rx*r - ux*r, BRy = y + ry*r - uy*r, BRz = z + rz*r - uz*r;
            float BLx = x - rx*r - ux*r, BLy = y - ry*r - uy*r, BLz = z - rz*r - uz*r;

            v[n++] = (PVertex){ u0, v0, col, TLx, TLy, TLz };
            v[n++] = (PVertex){ u1, v0, col, TRx, TRy, TRz };
            v[n++] = (PVertex){ u1, v1, col, BRx, BRy, BRz };
            v[n++] = (PVertex){ u0, v0, col, TLx, TLy, TLz };
            v[n++] = (PVertex){ u1, v1, col, BRx, BRy, BRz };
            v[n++] = (PVertex){ u0, v1, col, BLx, BLy, BLz };
        }
        if (n)
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PCT);
    }

    PVertex* v = g_sparkCount && misc ? (PVertex*)g_renderer.FrameAlloc(g_sparkCount * 6 * sizeof(PVertex)) : 0;
    if (v) {
        textureBindNoMip(misc);
        int n = 0;
        for (int i = 0; i < MAX_SPARKS; i++) {
            const Spark* s = &g_sparks[i];
            if (!s->kind) continue;
            float r, a, u0, v0, cell;
            const float T = (1.0f / 128.0f) / 64.0f;
            if (s->kind == 2) {
                const float t = s->age + alpha - 1.0f;
                r = 7.1f * sinf(t * 0.25f * 3.14159265f);
                a = 0.6f - t * 0.125f;
                if (r <= 0 || a <= 0) continue;
                u0 = 0.25f; v0 = 0.125f; cell = 0.25f;
            } else {
                if (s->flicker && s->age >= s->lifetime / 3 && ((s->age + s->lifetime) / 3) % 2 != 0) continue;
                const int tex = 160 + 7 - s->age * 8 / s->lifetime;
                r = 0.1f * s->size;
                a = s->age > s->lifetime / 2 ? 1.0f - (s->age - s->lifetime / 2) / (float)s->lifetime : 1.0f;
                u0 = (tex & 15) / 16.0f; v0 = (tex >> 4) / 16.0f; cell = 1.0f / 16.0f;
            }
            const float u1 = u0 + cell - T, v1 = v0 + cell - T;
            u0 += T; v0 += T;
            const float x = s->xo + (s->x - s->xo) * alpha, y = s->yo + (s->y - s->yo) * alpha,
                        z = s->zo + (s->z - s->zo) * alpha;
            const unsigned int col = ((unsigned int)(a * 255.0f) << 24) | (s->b << 16) | (s->g << 8) | s->r;
            const float ax = (rx + ux) * r, ay = (ry + uy) * r, az = (rz + uz) * r;
            const float bx = (rx - ux) * r, by = (ry - uy) * r, bz = (rz - uz) * r;
            const PVertex tl = { u0, v0, col, x - bx, y - by, z - bz }, tr = { u1, v0, col, x + ax, y + ay, z + az },
                          br = { u1, v1, col, x + bx, y + by, z + bz }, bl = { u0, v1, col, x - ax, y - ay, z - az };
            v[n++] = tl; v[n++] = tr; v[n++] = br; v[n++] = tl; v[n++] = br; v[n++] = bl;
        }
#if !defined(PLATFORM_PC)

        g_renderer.StateSetFogEnable(false);
#endif
        if (n) g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PCT);
        g_renderer.StateSetFogEnable(true);
    }

    g_renderer.StateSetFaceCull(true);
}

void particlesMobSpell(float x, float y, float z, float r, float g, float b) {
    TellFx fx(FX_MOB_SPELL, x, y, z, r, g, b);
    if (tooFar(x, y, z)) return;
    P* p = alloc(); if (!p) return;
    baseInit(p, x, y, z, 0, 0, 0);
    p->kind = K_SPELL; p->tex = 128 + 7;
    p->yd *= 0.2f;
    p->xd *= 0.1f; p->zd *= 0.1f;
    p->size *= 0.75f; p->oSize = p->size;
    p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
    p->r = r; p->g = g; p->b = b;
}

void particlesPotionSplash(float x, float y, float z, int bottleIcon, unsigned int rgb) {
    TellFx fx(FX_POTION_SPLASH, x, y, z, (float)(rgb >> 16 & 255) / 64, (float)(rgb >> 8 & 255) / 64, (float)(rgb & 255) / 64, bottleIcon);
    if (tooFar(x, y, z)) return;
    for (int i = 0; i < 8; i++)
        particlesBreakingItem(x, y, z, bottleIcon, frandGauss() * 0.15f, frand() * 0.2f, frandGauss() * 0.15f);
    const float red = ((rgb >> 16) & 0xff) / 255.0f, green = ((rgb >> 8) & 0xff) / 255.0f,
                blue = (rgb & 0xff) / 255.0f;
    for (int i = 0; i < 100; i++) {
        float dist = frand() * 4.0f;
        float angle = frand() * 3.14159265f * 2;
        float xs = cosf(angle) * dist, ys = 0.01f + frand() * 0.5f, zs = sinf(angle) * dist;
        P* p = alloc(); if (!p) return;

        baseInit(p, x + xs * 0.1f, y + 0.3f, z + zs * 0.1f, xs, ys, zs);
        p->kind = K_SPELL; p->tex = 128 + 7;
        p->yd *= 0.2f;
        p->size *= 0.75f; p->oSize = p->size;
        p->lifetime = (int)(8.0f / (frand() * 0.8f + 0.2f));
        float br = 0.75f + frand() * 0.25f;
        p->r = red * br; p->g = green * br; p->b = blue * br;

        p->xd *= dist; p->yd = (p->yd - 0.1f) * dist + 0.1f; p->zd *= dist;
    }
}
