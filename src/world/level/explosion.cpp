
#include "world/level/game_options.h"
#include "world/item/enchantment/protection_enchantment.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile.h"
#include "world/level/level.h"
#include "world/entity/minecart.h"
#include "world/entity/boss/wither_skull.h"
#include "world/entity/primed_tnt.h"
#include "world/phys/aabb.h"
#include "client/player/player_state.h"
#include "client/renderer/particle.h"

#include <cmath>
#include <cstdlib>
#include <cstring>

extern Level g_level;

static inline float frand() { return (float)rand() / (float)RAND_MAX; }

static inline float explosionResistance(unsigned char id) {
    return Tile::tiles[id]->explosionResistance;
}

static bool rayBlocked(World* w, float ax, float ay, float az, float bx, float by, float bz) {
    float dx = bx - ax, dy = by - ay, dz = bz - az;
    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 1e-4f) return false;
    int steps = (int)(len / 0.3f) + 1;
    for (int i = 0; i <= steps; i++) {
        float t = (float)i / steps;
        if (isSolidPhys(worldBlock(w, (int)floorf(ax + dx * t), (int)floorf(ay + dy * t), (int)floorf(az + dz * t))))
            return true;
    }
    return false;
}

static float seenPercent(World* w, float cx, float cy, float cz, const AABB& bb) {
    float xs = 1.0f / ((bb.x1 - bb.x0) * 2 + 1);
    float ys = 1.0f / ((bb.y1 - bb.y0) * 2 + 1);
    float zs = 1.0f / ((bb.z1 - bb.z0) * 2 + 1);
    int hits = 0, count = 0;
    for (float xx = 0; xx <= 1.0f; xx += xs)
    for (float yy = 0; yy <= 1.0f; yy += ys)
    for (float zz = 0; zz <= 1.0f; zz += zs) {
        float px = bb.x0 + (bb.x1 - bb.x0) * xx;
        float py = bb.y0 + (bb.y1 - bb.y0) * yy;
        float pz = bb.z0 + (bb.z1 - bb.z0) * zz;
        if (!rayBlocked(w, px, py, pz, cx, cy, cz)) hits++;
        count++;
    }
    return count ? hits / (float)count : 1.0f;
}

Entity* g_explosionSource = 0;

namespace {
struct ExplosionSourceScope {
    Entity* was;
    explicit ExplosionSourceScope(Entity* e) : was(g_explosionSource) { g_explosionSource = e; }
    ~ExplosionSourceScope() { g_explosionSource = was; }
};
}

void worldExplode(World* w, float x, float y, float z, float r, bool inWater, bool fire,
                  Entity* source, bool destroyBlocks) {
    ExplosionSourceScope sourceScope(source);
    const int cx = (int)floorf(x), cy = (int)floorf(y), cz = (int)floorf(z);

    const int R = 12, W = 2 * R + 1;
    static unsigned char visited[W * W * W];
    memset(visited, 0, sizeof(visited));
    #define VIS(lx, ly, lz) visited[((lx) * W + (ly)) * W + (lz)]

    static unsigned char cellId[W * W * W];
    const unsigned char KNOWN = 2;

    const bool sparesRails = source && source->getEntityTypeId() == EntityTypes::IdMinecart && ((Minecart*)source)->fuse >= 0;

    const bool softens = source && source->getEntityTypeId() == EntityTypes::IdWitherSkull && ((WitherSkull*)source)->dangerous;

    const int size = 16;
    const float stepSize = 0.3f;
    for (int xx = 0; xx < size; xx++)
    for (int yy = 0; yy < size; yy++)
    for (int zz = 0; zz < size; zz++) {
        if ((xx != 0 && xx != size - 1) && (yy != 0 && yy != size - 1) && (zz != 0 && zz != size - 1)) continue;
        float dx = xx / (size - 1.0f) * 2 - 1;
        float dy = yy / (size - 1.0f) * 2 - 1;
        float dz = zz / (size - 1.0f) * 2 - 1;
        float d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d < 1e-6f) continue;
        dx /= d; dy /= d; dz /= d;

        float power = r * (0.7f + frand() * 0.6f);
        float xp = x, yp = y, zp = z;
        int pxt = 0x7fffffff, pyt = 0, pzt = 0;
        unsigned char t = 0;
        bool spared = false;
        float cost = 0.0f;
        while (power > 0.0f) {
            int xt = (int)floorf(xp), yt = (int)floorf(yp), zt = (int)floorf(zp);
            const int lx = xt - cx + R, ly = yt - cy + R, lz = zt - cz + R;
            const bool inGrid = lx >= 0 && lx < W && ly >= 0 && ly < W && lz >= 0 && lz < W;
            if (xt != pxt || yt != pyt || zt != pzt) {
                pxt = xt; pyt = yt; pzt = zt;
                if (inGrid) {
                    const int i = (lx * W + ly) * W + lz;
                    if (!(visited[i] & KNOWN)) { visited[i] |= KNOWN; cellId[i] = worldBlock(w, xt, yt, zt); }
                    t = cellId[i];
                } else {
                    t = worldBlock(w, xt, yt, zt);
                }
                cost = t != BLOCK_AIR ? (explosionResistance(t) + 0.3f) * stepSize : 0.0f;
                if (softens && t != BLOCK_AIR && t != BLOCK_BEDROCK && t != BLOCK_END_PORTAL && t != BLOCK_END_PORTAL_FRAME) {
                    const float soft = (0.8f + 0.3f) * stepSize;
                    if (cost > soft) cost = soft;
                }
                spared = sparesRails && (isRail(t) || isRail(worldBlock(w, xt, yt + 1, zt)));
                if (spared) cost = 0.3f * stepSize;
            }
            power -= cost;
            if (power > 0.0f && inGrid && !spared) VIS(lx, ly, lz) |= 1;
            xp += dx * stepSize; yp += dy * stepSize; zp += dz * stepSize;
            power -= stepSize * 0.75f;
        }
    }

    for (int i = 0; i < W * W * W; i++) visited[i] &= 1;

    const float r2 = r * 2.0f;

    static EntityList caught;

    g_level.getEntities(0, AABB(x - r2 - 1.0f, y - r2 - 1.0f, z - r2 - 1.0f,
                                x + r2 + 1.0f, y + r2 + 1.0f, z + r2 + 1.0f), caught);

    auto canDamage = [&](const AABB& bb) {
        for (int bx = (int)floorf(bb.x0); bx < bb.x1; bx++)
        for (int by = (int)floorf(bb.y0); by < bb.y1; by++)
        for (int bz = (int)floorf(bb.z0); bz < bb.z1; bz++) {
            const int lx = bx - cx + R, ly = by - cy + R, lz = bz - cz + R;
            if (lx >= 0 && lx < W && ly >= 0 && ly < W && lz >= 0 && lz < W && VIS(lx, ly, lz)) return true;
        }
        return false;
    };
    for (size_t i = 0; i < caught.size(); i++) {
        Entity* e = caught[i];
        if (e->removed || e == source) continue;
        float dx = e->x - x, dy = e->y - y, dz = e->z - z;
        float dd = sqrtf(dx * dx + dy * dy + dz * dz);
        float dist = dd / r2;
        if (dist > 1.0f) continue;
        float inv = dd > 1e-4f ? 1.0f / dd : 0.0f;
        dx *= inv; dy *= inv; dz *= inv;
        float seen = seenPercent(w, x, y, z, e->bb);
        float pw = (1.0f - dist) * seen;

        if (canDamage(e->bb)) e->hurt(DamageSource::explosion, (int)((pw * pw + pw) / 2.0f * 8.0f * r2 + 1.0f));

        float kb = ProtectionEnchantment::getExplosionKnockbackAfterDampener(e, pw);
        e->xd += dx * kb; e->yd += dy * kb; e->zd += dz * kb;
    }

    if (g_level.player) {
        float dx = g_level.player->x - x, dy = g_level.player->y - y, dz = g_level.player->z - z;
        float dd = sqrtf(dx * dx + dy * dy + dz * dz);
        float dist = dd / r2;
        if (dist <= 1.0f) {
            float feet = g_level.player->y - PLAYER_EYE;
            AABB pbb(g_level.player->x - PLAYER_W * 0.5f, feet, g_level.player->z - PLAYER_W * 0.5f,
                     g_level.player->x + PLAYER_W * 0.5f, feet + PLAYER_H, g_level.player->z + PLAYER_W * 0.5f);
            float seen = seenPercent(w, x, y, z, pbb);
            float inv = dd > 1e-4f ? 1.0f / dd : 0.0f;
            float pw = (1.0f - dist) * seen;
            if (canDamage(pbb)) g_level.player->hurt(DamageSource::explosion, (int)((pw * pw + pw) / 2.0f * 8.0f * r2 + 1.0f));
            float kb = ProtectionEnchantment::getExplosionKnockbackAfterDampener((Entity*)g_level.player, pw);
            g_level.player->xd += dx * inv * kb; g_level.player->yd += dy * inv * kb; g_level.player->zd += dz * inv * kb;
        }
    }

    if (inWater) memset(visited, 0, sizeof(visited));

    {
        float r1 = rand() / (float)RAND_MAX, r2 = rand() / (float)RAND_MAX;
        g_level.playSound(x, y, z, "random.explode", 4.0f, (1.0f + (r1 - r2) * 0.2f) * 0.7f);
    }

    if (destroyBlocks) particlesExplosion(w, x, y, z);
    else               particlesLargeExplode(x, y, z);

    {
        const int MAX_EXPLODE_PARTICLES = 50;
        int count = 0;
        for (int i = 0; i < W * W * W; i++) count += visited[i];
        int fraction = count / MAX_EXPLODE_PARTICLES;
        if (fraction == 0) fraction = 1;
        int j = count - 1;
        for (int i = W * W * W - 1; i >= 0; i--) {
            if (!visited[i]) continue;
            if (j-- % fraction != 0) continue;
            int lz = i % W, ly = (i / W) % W, lx = i / (W * W);
            float xa = cx - R + lx + frand(), ya = cy - R + ly + frand(), za = cz - R + lz + frand();
            float xd = xa - x, yd = ya - y, zd = za - z;
            float dd = sqrtf(xd * xd + yd * yd + zd * zd);
            if (dd < 1e-4f) dd = 1e-4f;
            xd /= dd; yd /= dd; zd /= dd;
            float speed = 0.5f / (dd / r + 0.1f);
            speed *= frand() * frand() + 0.3f;
            xd *= speed; yd *= speed; zd *= speed;
            particlesExplodeBlast((xa + x) / 2, (ya + y) / 2, (za + z) / 2, xd, yd, zd);
            particlesSmoke(xa, ya, za, xd, yd, zd);
        }
    }

    int bx0 = cx + R, by0 = cy + R, bz0 = cz + R;
    int bx1 = cx - R, by1 = cy - R, bz1 = cz - R;
    for (int lx = 0; lx < W && destroyBlocks; lx++)
    for (int ly = 0; ly < W; ly++)
    for (int lz = 0; lz < W; lz++) {
        if (!VIS(lx, ly, lz)) continue;
        int bx = cx - R + lx, by = cy - R + ly, bz = cz - R + lz;
        unsigned char id = worldBlock(w, bx, by, bz);
        if (id == BLOCK_AIR) continue;

        worldSpawnResources(w, bx, by, bz, id, worldData(w, bx, by, bz), 0.3f);
        if (id == BLOCK_TNT) {

            worldPrimeTnt(w, bx, by, bz, rand() % 20 + 10, false);
        } else {
            worldSetBlockAndData(w, bx, by, bz, BLOCK_AIR, 0);
            worldNotifyNeighborsChanged(w, bx, by, bz);
            if (bx < bx0) bx0 = bx;
            if (bx > bx1) bx1 = bx;
            if (by < by0) by0 = by;
            if (by > by1) by1 = by;
            if (bz < bz0) bz0 = bz;
            if (bz > bz1) bz1 = bz;
        }
    }

    if (fire) {
        for (int i = W * W * W - 1; i >= 0; i--) {
            if (!visited[i]) continue;
            int lz = i % W, ly = (i / W) % W, lx = i / (W * W);
            int bx = cx - R + lx, by = cy - R + ly, bz = cz - R + lz;
            if (worldBlock(w, bx, by, bz) == BLOCK_AIR && isOpaque(worldBlock(w, bx, by - 1, bz)) &&
                rand() % 3 == 0) {
                worldSetBlockAndData(w, bx, by, bz, BLOCK_FIRE, 0);
                worldNotifyNeighborsChanged(w, bx, by, bz);
                if (bx < bx0) bx0 = bx;
                if (bx > bx1) bx1 = bx;
                if (by < by0) by0 = by;
                if (by > by1) by1 = by;
                if (bz < bz0) bz0 = bz;
                if (bz > bz1) bz1 = bz;
            }
        }
    }
    worldUpdateLights(w);

    if (bx1 >= bx0) worldRebuildRegionNow(w, bx0, by0, bz0, bx1, by1, bz1);
}

void tntSpawnPrimed(World* w, int x, int y, int z, int fuseTicks, bool playFuse) {
    (void)w;

    if (!gameOption(HOST_TNT)) return;
#if !defined(PLATFORM_PC)

    if (!Entity::hasFreeSlot()) { Tile::popResource(x, y, z, ItemInstance(BLOCK_TNT, 1, 0)); return; }
#endif
    g_level.addEntity(new PrimedTnt(&g_level, x + 0.5f, y + 0.5f, z + 0.5f, fuseTicks));

    if (playFuse)
        g_level.playSound(x + 0.5f, y + 0.5f, z + 0.5f, "random.fuse", 1.0f, 1.0f);
}

void worldPrimeTnt(World* w, int x, int y, int z, int fuseTicks, bool playFuse) {
    if (worldBlock(w, x, y, z) != BLOCK_TNT) return;
    worldSetBlockAndData(w, x, y, z, BLOCK_AIR, 0);
    worldNotifyNeighborsChanged(w, x, y, z);
    worldUpdateLights(w);
    worldRebuildAroundNow(w, x, y, z);
    tntSpawnPrimed(w, x, y, z, fuseTicks, playFuse);
}
