#include "client/renderer/particle.h"
#include "world/level/tile/portal_tile.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/dimension.h"
#include "world/level/tile/material.h"
#include "world/entity/entity.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "util/mth.h"
#include <stdlib.h>

extern Level g_level;

PortalTile::PortalTile(unsigned char id) : Tile(id, Material::portal, false) {
    shape = SHAPE_PORTAL;
    solidPhys = false;
    cube = false;
    randomTicks = true;
}

void PortalTile::getTexture(unsigned char, int, int* col, int* row, unsigned int* tint) {
    *col = 14; *row = 0;
    *tint = 0xFFFFFFFFu;
}

void PortalTile::randomTick(World* w, int x, int y, int z) {
    if (!dimIsNatural() || rand() % 2000 >= g_level.getDifficulty()) return;
    int y0 = y;
    while (!isTopSolidBlocking(w, x, y0, z) && y0 > 0) y0--;
    if (y0 <= 0 || isOpaque(worldBlock(w, x, y0 + 1, z))) return;
    if (!g_level.canCreateMore(EntityTypes::IdPigZombie, Level::SPAWN_EGG)) return;
    Mob* m = MobFactory::createMob(EntityTypes::IdPigZombie, &g_level);
    if (!m) return;
    m->moveTo(x + 0.5f, y0 + 1.1f, z + 0.5f, (float)(rand() % 360), 0.0f);
    m->setDespawnProtected();
    g_level.addEntity(m);
    m->playAmbientSound();
}

bool PortalTile::trySpawnPortal(World* w, int x, int y, int z, bool actuallySpawn) {
    int xd = 0, zd = 0;
    if (worldBlock(w, x - 1, y, z) == BLOCK_OBSIDIAN || worldBlock(w, x + 1, y, z) == BLOCK_OBSIDIAN) xd = 1;
    if (worldBlock(w, x, y, z - 1) == BLOCK_OBSIDIAN || worldBlock(w, x, y, z + 1) == BLOCK_OBSIDIAN) zd = 1;
    if (xd == zd) return false;
    if (worldBlock(w, x - xd, y, z - zd) == BLOCK_AIR) { x -= xd; z -= zd; }

    for (int xx = -1; xx <= 2; xx++)
        for (int yy = -1; yy <= 3; yy++) {
            const bool edge = (xx == -1) || (xx == 2) || (yy == -1) || (yy == 3);
            if ((xx == -1 || xx == 2) && (yy == -1 || yy == 3)) continue;
            const int t = worldBlock(w, x + xd * xx, y + yy, z + zd * xx);
            if (edge) { if (t != BLOCK_OBSIDIAN) return false; }
            else if (t != BLOCK_AIR && t != BLOCK_FIRE) return false;
        }
    if (!actuallySpawn) return true;

    for (int xx = 0; xx < 2; xx++)
        for (int yy = 0; yy < 3; yy++)
            worldSetBlockAndData(w, x + xd * xx, y + yy, z + zd * xx, BLOCK_PORTAL, 0);
    worldUpdateLights(w);
    return true;
}

void PortalTile::neighborChanged(World* w, int x, int y, int z) {
    int xd = 0, zd = 1;
    if (worldBlock(w, x - 1, y, z) == id || worldBlock(w, x + 1, y, z) == id) { xd = 1; zd = 0; }
    int yBottom = y;
    while (worldBlock(w, x, yBottom - 1, z) == id) yBottom--;
    bool ok = worldBlock(w, x, yBottom - 1, z) == BLOCK_OBSIDIAN;
    if (ok) {
        int height = 1;
        while (height < 4 && worldBlock(w, x, yBottom + height, z) == id) height++;
        ok = height == 3 && worldBlock(w, x, yBottom + height, z) == BLOCK_OBSIDIAN;
    }
    if (ok) {
        const bool we = worldBlock(w, x - 1, y, z) == id || worldBlock(w, x + 1, y, z) == id;
        const bool ns = worldBlock(w, x, y, z - 1) == id || worldBlock(w, x, y, z + 1) == id;
        ok = !(we && ns);
    }
    if (ok)
        ok = (worldBlock(w, x + xd, y, z + zd) == BLOCK_OBSIDIAN && worldBlock(w, x - xd, y, z - zd) == id) ||
             (worldBlock(w, x - xd, y, z - zd) == BLOCK_OBSIDIAN && worldBlock(w, x + xd, y, z + zd) == id);
    if (!ok) worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
}

void PortalTile::entityInside(World*, int, int, int, Entity* e) {
    if (e && !e->riding && !e->rider) e->handleInsidePortal();
}

static inline bool emptyAt(World* w, int x, int y, int z) { return worldBlock(w, x, y, z) == BLOCK_AIR; }

static void standAt(Entity* e, float x, float y, float z) {
    e->moveTo(x, y, z, e->yRot, 0);
    e->xd = e->yd = e->zd = 0;
}

static bool findPortal(World* w, Entity* e) {

    const int r = dimIsNether() ? 16 * 3 : 16 * 8;
    float closest = -1;
    int xTarget = 0, yTarget = 0, zTarget = 0;
    const float ey = e->y - e->heightOffset;
    const int xc = Mth::floor(e->x), zc = Mth::floor(e->z);
    for (int x = xc - r; x <= xc + r; x++) {
        const float xd = (x + 0.5f) - e->x;
        for (int z = zc - r; z <= zc + r; z++) {
            if (!worldReady(w, x, z)) continue;
            const float zd = (z + 0.5f) - e->z;
            for (int y = WORLD_H - 1; y >= 0; y--) {
                if (worldBlock(w, x, y, z) != BLOCK_PORTAL) continue;
                while (worldBlock(w, x, y - 1, z) == BLOCK_PORTAL) y--;
                const float yd = (y + 0.5f) - ey;
                const float dist = xd * xd + yd * yd + zd * zd;
                if (closest < 0 || dist < closest) { closest = dist; xTarget = x; yTarget = y; zTarget = z; }
            }
        }
    }
    if (closest < 0) return false;
    float xt = xTarget + 0.5f, yt = yTarget + 0.5f, zt = zTarget + 0.5f;
    if (worldBlock(w, xTarget - 1, yTarget, zTarget) == BLOCK_PORTAL) xt -= 0.5f;
    if (worldBlock(w, xTarget + 1, yTarget, zTarget) == BLOCK_PORTAL) xt += 0.5f;
    if (worldBlock(w, xTarget, yTarget, zTarget - 1) == BLOCK_PORTAL) zt -= 0.5f;
    if (worldBlock(w, xTarget, yTarget, zTarget + 1) == BLOCK_PORTAL) zt += 0.5f;
    standAt(e, xt, yt, zt);
    return true;
}

static bool frameFits(World* w, int x, int y, int z, int dir, int depth, int XZOFFSET) {
    int xa = dir % 2, za = 1 - xa;
    if (dir % 4 >= 2) { xa = -xa; za = -za; }
    const int shift = dimShiftX(g_dimension);
    for (int b = 0; b < depth; b++)
        for (int s = 0; s < 4; s++)
            for (int h = -1; h < 4; h++) {
                const int xt = x + (s - 1) * xa + b * za;
                const int yt = y + h;
                const int zt = z + (s - 1) * za - b * xa;

                if (xt - shift < -XZOFFSET || xt - shift >= XZOFFSET || zt < -XZOFFSET || zt >= XZOFFSET) return false;
                if (h < 0 && !materialOf(worldBlock(w, xt, yt, zt)).isSolid()) return false;
                if (h >= 0 && !emptyAt(w, xt, yt, zt)) return false;
            }
    return true;
}

static void createPortal(World* w, Entity* e) {

    const int r = 16 * 3;
    float closest = -1;
    const float ey = e->y - e->heightOffset;
    int xc = Mth::floor(e->x), yc = Mth::floor(ey), zc = Mth::floor(e->z);

    const int XZSIZE = g_worldChunks * 16;
    const int XZOFFSET = (XZSIZE / 2) - 4, shift = dimShiftX(g_dimension);
    xc -= shift;
    if ((xc - r) < -XZOFFSET)      xc -= ((xc - r) + XZOFFSET);
    else if ((xc + r) >= XZOFFSET) xc -= ((xc + r) - XZOFFSET);
    if ((zc - r) < -XZOFFSET)      zc -= ((zc - r) + XZOFFSET);
    else if ((zc + r) >= XZOFFSET) zc -= ((zc + r) - XZOFFSET);

    xc += shift;

    int xTarget = xc, yTarget = yc, zTarget = zc, dirTarget = 0;
    const int dirOffs = rand() % 4;

    for (int pass = 0; pass < 2 && closest < 0; pass++) {
        const int dirs = pass == 0 ? 4 : 2;
        const int depth = pass == 0 ? 3 : 1;
        for (int x = xc - r; x <= xc + r; x++) {
            const float xd = (x + 0.5f) - e->x;
            for (int z = zc - r; z <= zc + r; z++) {
                if (!worldReady(w, x, z)) continue;
                const float zd = (z + 0.5f) - e->z;
                for (int y = WORLD_H - 1; y >= 0; y--) {
                    if (!emptyAt(w, x, y, z)) continue;
                    while (y > 0 && emptyAt(w, x, y - 1, z)) y--;
                    for (int dir = dirOffs; dir < dirOffs + dirs; dir++) {

                        const int d = pass == 0 ? dir : dir % 2;
                        if (!frameFits(w, x, y, z, d, depth, XZOFFSET)) continue;
                        const float yd = (y + 0.5f) - ey;
                        const float dist = xd * xd + yd * yd + zd * zd;
                        if (closest < 0 || dist < closest) {
                            closest = dist; xTarget = x; yTarget = y; zTarget = z;
                            dirTarget = pass == 0 ? dir % 4 : dir % 2;
                        }
                    }
                }
            }
        }
    }

    const int dir = dirTarget;
    int x = xTarget, y = yTarget, z = zTarget;
    int xa = dir % 2, za = 1 - xa;
    if (dir % 4 >= 2) { xa = -xa; za = -za; }

    if (closest < 0) {
        if (yTarget < 70) yTarget = 70;
        if (yTarget > WORLD_H - 10) yTarget = WORLD_H - 10;
        y = yTarget;
        for (int b = -1; b <= 1; b++)
            for (int s = 1; s < 3; s++)
                for (int h = -1; h < 3; h++) {
                    const int xt = x + (s - 1) * xa + b * za;
                    const int yt = y + h;
                    const int zt = z + (s - 1) * za - b * xa;
                    worldSetBlockAndData(w, xt, yt, zt, h < 0 ? BLOCK_OBSIDIAN : BLOCK_AIR, 0);
                }
    }

    for (int s = 0; s < 4; s++)
        for (int h = -1; h < 4; h++) {
            const bool border = s == 0 || s == 3 || h == -1 || h == 3;
            worldSetBlockAndData(w, x + (s - 1) * xa, y + h, z + (s - 1) * za,
                                 border ? BLOCK_OBSIDIAN : BLOCK_PORTAL, 0);
        }
    for (int s = 0; s < 4; s++)
        for (int h = -1; h < 4; h++)
            worldNotifyNeighborsChanged(w, x + (s - 1) * xa, y + h, z + (s - 1) * za);
    worldUpdateLights(w);
}

void portalForce(World* w, Entity* e) {

    if (dimIsEnd()) {
        const int x = Mth::floor(e->x);
        const int y = Mth::floor(e->y - e->heightOffset) - 1;
        const int z = Mth::floor(e->z);
        const int xa = 1, za = 0;
        for (int b = -2; b <= 2; b++)
            for (int s = -2; s <= 2; s++)
                for (int h = -1; h < 3; h++) {
                    const bool border = h < 0;
                    worldSetBlockAndData(w, x + s * xa + b * za, y + h, z + s * za - b * xa,
                                         border ? BLOCK_OBSIDIAN : BLOCK_AIR, 0);
                }
        worldUpdateLights(w);
        standAt(e, (float)x, (float)y, (float)z);
        return;
    }
    if (findPortal(w, e)) return;
    createPortal(w, e);
    findPortal(w, e);
}

void PortalTile::animateTick(World* w, int x, int y, int z) { particlesPortalAnimate(w, x, y, z); }
