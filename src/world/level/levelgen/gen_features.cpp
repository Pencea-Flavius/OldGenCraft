#include "world/level/chunk/chunk_cache.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/levelgen/gen_level_source.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/material.h"

#include <math.h>
#include <vector>

void worldScheduleTick(World* w, int x, int y, int z, unsigned char tileId, int delay);

namespace gen {

static const float PI = 3.1415926535897932384626f;
static inline int iabs(int v) { return v < 0 ? -v : v; }
static inline int mfloor(float v) { int i = (int)v; return v < i ? i - 1 : i; }

enum {
    AIR = 0, ROCK = 1, GRASS = 2, DIRT = 3, SAND = 12, LOG = 17, LEAVES = 18,
    WATER = 8, CALM_WATER = 9, LAVA = 10, CALM_LAVA = 11,
    TALLGRASS = 31, FLOWER = 37, ROSE = 38, MUSHROOM_BROWN = 39, MUSHROOM_RED = 40,
    SNOW_LAYER = 78, ICE = 79, CACTUS = 81, CLAY = 82, REEDS = 83, PUMPKIN = 86, FARMLAND = 60,
    HUGE_MUSHROOM1 = 99, VINE = 106, MYCEL = 110, WATERLILY = 111, COCOA = 127
};
enum { VINE_SOUTH = 1, VINE_WEST = 2, VINE_NORTH = 4, VINE_EAST = 8 };

unsigned char genTile(World* w, int x, int y, int z) { return worldBlock(w, x, y, z); }
static inline int genData(World* w, int x, int y, int z) { return worldData(w, x, y, z); }
static inline bool isEmptyTile(World* w, int x, int y, int z) { return worldBlock(w, x, y, z) == AIR; }
static inline const Material& materialAt(World* w, int x, int y, int z) { return materialOf(worldBlock(w, x, y, z)); }
static inline bool solid(int t) { return isOpaque((unsigned char)t); }

void genSet(World* w, int x, int y, int z, int id, int data) {
    if (y < 0 || y >= WORLD_H) return;
    if (!worldReady(w, x, z)) { worldQueueGenWrite(x, y, z, (unsigned char)id, (unsigned char)data); return; }
    worldSetBlockAndData(w, x, y, z, (unsigned char)id, (unsigned char)data);
}

int genHeightmap(World* w, int x, int z) {
    if (!worldReady(w, x, z)) return 0;
    for (int y = WORLD_H - 1; y >= 0; y--)
        if (lightOpacity(worldBlock(w, x, y, z)) != 0) return y + 1;
    return 0;
}

int genTopSolidBlock(World* w, int x, int z) {
    for (int y = WORLD_H - 1; y > 0; y--) {
        int t = worldBlock(w, x, y, z);
        if (t == AIR) continue;
        const Material& m = materialOf((unsigned char)t);
        if (!m.blocksMotion() || &m == &Material::leaves) continue;
        return y + 1;
    }
    return -1;
}

int genTopRainBlock(World* w, int x, int z) {
    for (int y = WORLD_H - 1; y > 0; y--) {
        const Material& m = materialOf(worldBlock(w, x, y, z));
        if (m.blocksMotion() || m.isLiquid()) return y + 1;
    }
    return -1;
}

namespace {
struct Pending { int x, y, z; unsigned char tile, data; };
std::vector<Pending> s_pending;
const size_t PENDING_MAX = 4096;
}
static void pend(int x, int y, int z, int tile, int data) {
    if (s_pending.size() >= PENDING_MAX) return;
    Pending p = { x, y, z, (unsigned char)tile, (unsigned char)data };
    s_pending.push_back(p);
}

static bool bushMayPlaceOn(int tile, int data, int below) {
    if (tile == TALLGRASS && data == TG_DEAD_SHRUB) return below == SAND;
    return below == GRASS || below == DIRT || below == FARMLAND;
}

void dropPendingPlants() { std::vector<Pending>().swap(s_pending); }

void placePendingPlants(World* w) {
    for (size_t i = 0; i < s_pending.size(); i++) {
        const Pending& p = s_pending[i];
        if (!isEmptyTile(w, p.x, p.y, p.z)) continue;

        if (tutorial::intersects(p.x, p.y, p.z, p.x + 1, p.y + 1, p.z + 1)) continue;
        int below = genTile(w, p.x, p.y - 1, p.z);
        bool ok;
        if (p.tile == MUSHROOM_BROWN || p.tile == MUSHROOM_RED)
            ok = below == MYCEL || (lightDaytimeRawAt(w, p.x, p.y, p.z) < 13 && solid(below));
        else
            ok = (lightRawAt(w, p.x, p.y, p.z) >= 8 || worldCanSeeSky(w, p.x, p.y, p.z)) && bushMayPlaceOn(p.tile, p.data, below);
        if (ok) genSet(w, p.x, p.y, p.z, p.tile, p.data);
    }
    s_pending.clear();
}

static void addVine(World* w, int xx, int yy, int zz, int dir) {
    genSet(w, xx, yy, zz, VINE, dir);
    int maxDir = 4;
    while (genTile(w, xx, --yy, zz) == AIR && maxDir > 0) {
        genSet(w, xx, yy, zz, VINE, dir);
        maxDir--;
    }
}

static const int DIR_STEP_X[4] = { 0, -1, 0, 1 };
static const int DIR_STEP_Z[4] = { 1, 0, -1, 0 };
static const int DIR_OPPOSITE[4] = { 2, 3, 0, 1 };

bool treeFeature(World* w, Random& random, int x, int y, int z, int baseHeight, int trunkType, int leafType, bool addJungleFeatures) {
    int treeHeight = random.nextInt(3) + baseHeight;
    bool free = true;
    if (y < 1 || y + treeHeight + 1 > WORLD_H) return false;
    if (tutorial::intersects(x - 2, y - 1, z - 2, x + 2, y + treeHeight, z + 2)) return false;
    for (int yy = y; yy <= y + 1 + treeHeight; yy++) {
        int r = 1;
        if (yy == y) r = 0;
        if (yy >= y + 1 + treeHeight - 2) r = 2;
        for (int xx = x - r; xx <= x + r && free; xx++)
            for (int zz = z - r; zz <= z + r && free; zz++) {
                if (yy >= 0 && yy < WORLD_H) {
                    int tt = genTile(w, xx, yy, zz);
                    if (tt != 0 && tt != LEAVES && tt != GRASS && tt != DIRT && tt != LOG) free = false;
                } else {
                    free = false;
                }
            }
    }
    if (!free) return false;
    int belowTile = genTile(w, x, y - 1, z);
    if ((belowTile != GRASS && belowTile != DIRT) || y >= WORLD_H - treeHeight - 1) return false;
    genSet(w, x, y - 1, z, DIRT);
    const int grassHeight = 3, extraWidth = 0;

    for (int yy = y + treeHeight; yy >= y - grassHeight + treeHeight; yy--) {
        int yo = yy - (y + treeHeight);
        int offs = extraWidth + 1 - yo / 2;
        for (int xx = x - offs; xx <= x + offs; xx++) {
            int xo = xx - x;
            for (int zz = z - offs; zz <= z + offs; zz++) {
                int zo = zz - z;
                if (iabs(xo) == offs && iabs(zo) == offs && (random.nextInt(2) == 0 || yo == 0)) continue;
                if (!solid(genTile(w, xx, yy, zz))) genSet(w, xx, yy, zz, LEAVES, leafType);
            }
        }
    }
    for (int hh = 0; hh < treeHeight; hh++) {
        int t = genTile(w, x, y + hh, z);
        if (t == 0 || t == LEAVES) {
            genSet(w, x, y + hh, z, LOG, trunkType);
            if (addJungleFeatures && hh > 0) {
                if (random.nextInt(3) > 0 && isEmptyTile(w, x - 1, y + hh, z)) genSet(w, x - 1, y + hh, z, VINE, VINE_EAST);
                if (random.nextInt(3) > 0 && isEmptyTile(w, x + 1, y + hh, z)) genSet(w, x + 1, y + hh, z, VINE, VINE_WEST);
                if (random.nextInt(3) > 0 && isEmptyTile(w, x, y + hh, z - 1)) genSet(w, x, y + hh, z - 1, VINE, VINE_SOUTH);
                if (random.nextInt(3) > 0 && isEmptyTile(w, x, y + hh, z + 1)) genSet(w, x, y + hh, z + 1, VINE, VINE_NORTH);
            }
        }
    }
    if (addJungleFeatures) {
        for (int yy = y - 3 + treeHeight; yy <= y + treeHeight; yy++) {
            int yo = yy - (y + treeHeight);
            int offs = 2 - yo / 2;
            for (int xx = x - offs; xx <= x + offs; xx++)
                for (int zz = z - offs; zz <= z + offs; zz++)
                    if (genTile(w, xx, yy, zz) == LEAVES) {
                        if (random.nextInt(4) == 0 && genTile(w, xx - 1, yy, zz) == 0) addVine(w, xx - 1, yy, zz, VINE_EAST);
                        if (random.nextInt(4) == 0 && genTile(w, xx + 1, yy, zz) == 0) addVine(w, xx + 1, yy, zz, VINE_WEST);
                        if (random.nextInt(4) == 0 && genTile(w, xx, yy, zz - 1) == 0) addVine(w, xx, yy, zz - 1, VINE_SOUTH);
                        if (random.nextInt(4) == 0 && genTile(w, xx, yy, zz + 1) == 0) addVine(w, xx, yy, zz + 1, VINE_NORTH);
                    }
        }

        if (random.nextInt(5) == 0 && treeHeight > 5) {
            for (int rows = 0; rows < 2; rows++)
                for (int dir = 0; dir < 4; dir++)
                    if (random.nextInt(4 - rows) == 0) {
                        int age = random.nextInt(3);
                        genSet(w, x + DIR_STEP_X[DIR_OPPOSITE[dir]], y + treeHeight - 5 + rows,
                               z + DIR_STEP_Z[DIR_OPPOSITE[dir]], COCOA, (age << 2) | dir);
                    }
        }
    }
    return true;
}

bool birchFeature(World* w, Random& random, int x, int y, int z) {
    int treeHeight = random.nextInt(3) + 5;
    bool free = true;
    if (y < 1 || y + treeHeight + 1 > WORLD_H) return false;
    for (int yy = y; yy <= y + 1 + treeHeight; yy++) {
        int r = 1;
        if (yy == y) r = 0;
        if (yy >= y + 1 + treeHeight - 2) r = 2;
        for (int xx = x - r; xx <= x + r && free; xx++)
            for (int zz = z - r; zz <= z + r && free; zz++) {
                if (yy >= 0 && yy < WORLD_H) {
                    int tt = genTile(w, xx, yy, zz);
                    if (tt != 0 && tt != LEAVES) free = false;
                } else {
                    free = false;
                }
            }
    }
    if (!free) return false;
    int belowTile = genTile(w, x, y - 1, z);
    if ((belowTile != GRASS && belowTile != DIRT) || y >= WORLD_H - treeHeight - 1) return false;
    if (tutorial::intersects(x - 3, y - 1, z - 3, x + 3, y + treeHeight, z + 3)) return false;
    genSet(w, x, y - 1, z, DIRT);
    for (int yy = y - 3 + treeHeight; yy <= y + treeHeight; yy++) {
        int yo = yy - (y + treeHeight);
        int offs = 1 - yo / 2;
        for (int xx = x - offs; xx <= x + offs; xx++) {
            int xo = xx - x;
            for (int zz = z - offs; zz <= z + offs; zz++) {
                int zo = zz - z;
                if (iabs(xo) == offs && iabs(zo) == offs && (random.nextInt(2) == 0 || yo == 0)) continue;
                if (!solid(genTile(w, xx, yy, zz))) genSet(w, xx, yy, zz, LEAVES, 2);
            }
        }
    }
    for (int hh = 0; hh < treeHeight; hh++) {
        int t = genTile(w, x, y + hh, z);
        if (t == 0 || t == LEAVES) genSet(w, x, y + hh, z, LOG, 2);
    }
    return true;
}

bool spruceFeature(World* w, Random& random, int x, int y, int z) {
    int treeHeight = random.nextInt(4) + 6;
    int trunkHeight = 1 + random.nextInt(2);
    int topHeight = treeHeight - trunkHeight;
    int leafRadius = 2 + random.nextInt(2);
    bool free = true;
    if (y < 1 || y + treeHeight + 1 > WORLD_H) return false;
    if (tutorial::intersects(x - leafRadius, y - 1, z - leafRadius, x + leafRadius, y + treeHeight, z + leafRadius)) return false;
    for (int yy = y; yy <= y + 1 + treeHeight && free; yy++) {
        int r = ((yy - y) < trunkHeight) ? 0 : leafRadius;
        for (int xx = x - r; xx <= x + r && free; xx++)
            for (int zz = z - r; zz <= z + r && free; zz++) {
                if (yy >= 0 && yy < WORLD_H) {
                    int tt = genTile(w, xx, yy, zz);
                    if (tt != 0 && tt != LEAVES) free = false;
                } else {
                    free = false;
                }
            }
    }
    if (!free) return false;
    int belowTile = genTile(w, x, y - 1, z);
    if ((belowTile != GRASS && belowTile != DIRT) || y >= WORLD_H - treeHeight - 1) return false;
    genSet(w, x, y - 1, z, DIRT);
    int currentRadius = random.nextInt(2);
    int maxRadius = 1, minRadius = 0;
    for (int heightPos = 0; heightPos <= topHeight; heightPos++) {
        const int yy = y + treeHeight - heightPos;
        for (int xx = x - currentRadius; xx <= x + currentRadius; xx++) {
            int xo = xx - x;
            for (int zz = z - currentRadius; zz <= z + currentRadius; zz++) {
                int zo = zz - z;
                if (iabs(xo) == currentRadius && iabs(zo) == currentRadius && currentRadius > 0) continue;
                if (!solid(genTile(w, xx, yy, zz))) genSet(w, xx, yy, zz, LEAVES, 1);
            }
        }
        if (currentRadius >= maxRadius) {
            currentRadius = minRadius;
            minRadius = 1;
            maxRadius += 1;
            if (maxRadius > leafRadius) maxRadius = leafRadius;
        } else {
            currentRadius = currentRadius + 1;
        }
    }
    int topOffset = random.nextInt(3);
    for (int hh = 0; hh < treeHeight - topOffset; hh++) {
        int t = genTile(w, x, y + hh, z);
        if (t == 0 || t == LEAVES) genSet(w, x, y + hh, z, LOG, 1);
    }
    return true;
}

bool pineFeature(World* w, Random& random, int x, int y, int z) {
    int treeHeight = random.nextInt(5) + 7;
    int trunkHeight = treeHeight - random.nextInt(2) - 3;
    int topHeight = treeHeight - trunkHeight;
    int topRadius = 1 + random.nextInt(topHeight + 1);
    bool free = true;
    if (y < 1 || y + treeHeight + 1 > WORLD_H) return false;
    if (tutorial::intersects(x - topRadius, y - 1, z - topRadius, x + topRadius, y + treeHeight, z + topRadius)) return false;
    for (int yy = y; yy <= y + 1 + treeHeight && free; yy++) {
        int r = ((yy - y) < trunkHeight) ? 0 : topRadius;
        for (int xx = x - r; xx <= x + r && free; xx++)
            for (int zz = z - r; zz <= z + r && free; zz++) {
                if (yy >= 0 && yy < WORLD_H) {
                    int tt = genTile(w, xx, yy, zz);
                    if (tt != 0 && tt != LEAVES) free = false;
                } else {
                    free = false;
                }
            }
    }
    if (!free) return false;
    int belowTile = genTile(w, x, y - 1, z);
    if ((belowTile != GRASS && belowTile != DIRT) || y >= WORLD_H - treeHeight - 1) return false;
    genSet(w, x, y - 1, z, DIRT);
    int currentRadius = 0;
    for (int yy = y + treeHeight; yy >= y + trunkHeight; yy--) {
        for (int xx = x - currentRadius; xx <= x + currentRadius; xx++) {
            int xo = xx - x;
            for (int zz = z - currentRadius; zz <= z + currentRadius; zz++) {
                int zo = zz - z;
                if (iabs(xo) == currentRadius && iabs(zo) == currentRadius && currentRadius > 0) continue;
                if (!solid(genTile(w, xx, yy, zz))) genSet(w, xx, yy, zz, LEAVES, 1);
            }
        }
        if (currentRadius >= 1 && yy == (y + trunkHeight + 1)) currentRadius -= 1;
        else if (currentRadius < topRadius) currentRadius += 1;
    }
    for (int hh = 0; hh < treeHeight - 1; hh++) {
        int t = genTile(w, x, y + hh, z);
        if (t == 0 || t == LEAVES) genSet(w, x, y + hh, z, LOG, 1);
    }
    return true;
}

bool swampTreeFeature(World* w, Random& random, int x, int y, int z) {
    int treeHeight = random.nextInt(4) + 5;
    while (&materialAt(w, x, y - 1, z) == &Material::water) y--;
    bool free = true;
    if (y < 1 || y + treeHeight + 1 > WORLD_H) return false;
    for (int yy = y; yy <= y + 1 + treeHeight; yy++) {
        int r = 1;
        if (yy == y) r = 0;
        if (yy >= y + 1 + treeHeight - 2) r = 3;
        for (int xx = x - r; xx <= x + r && free; xx++)
            for (int zz = z - r; zz <= z + r && free; zz++) {
                if (yy >= 0 && yy < WORLD_H) {
                    int tt = genTile(w, xx, yy, zz);
                    if (tt != 0 && tt != LEAVES) {
                        if (tt == CALM_WATER || tt == WATER) {
                            if (yy > y) free = false;
                        } else {
                            free = false;
                        }
                    }
                } else {
                    free = false;
                }
            }
    }
    if (!free) return false;
    int belowTile = genTile(w, x, y - 1, z);
    if ((belowTile != GRASS && belowTile != DIRT) || y >= WORLD_H - treeHeight - 1) return false;
    genSet(w, x, y - 1, z, DIRT);
    for (int yy = y - 3 + treeHeight; yy <= y + treeHeight; yy++) {
        int yo = yy - (y + treeHeight);
        int offs = 2 - yo / 2;
        for (int xx = x - offs; xx <= x + offs; xx++) {
            int xo = xx - x;
            for (int zz = z - offs; zz <= z + offs; zz++) {
                int zo = zz - z;
                if (iabs(xo) == offs && iabs(zo) == offs && (random.nextInt(2) == 0 || yo == 0)) continue;
                if (!solid(genTile(w, xx, yy, zz))) genSet(w, xx, yy, zz, LEAVES);
            }
        }
    }
    for (int hh = 0; hh < treeHeight; hh++) {
        int t = genTile(w, x, y + hh, z);
        if (t == 0 || t == LEAVES || t == WATER || t == CALM_WATER) genSet(w, x, y + hh, z, LOG);
    }
    for (int yy = y - 3 + treeHeight; yy <= y + treeHeight; yy++) {
        int yo = yy - (y + treeHeight);
        int offs = 2 - yo / 2;
        for (int xx = x - offs; xx <= x + offs; xx++)
            for (int zz = z - offs; zz <= z + offs; zz++)
                if (genTile(w, xx, yy, zz) == LEAVES) {
                    if (random.nextInt(4) == 0 && genTile(w, xx - 1, yy, zz) == 0) addVine(w, xx - 1, yy, zz, VINE_EAST);
                    if (random.nextInt(4) == 0 && genTile(w, xx + 1, yy, zz) == 0) addVine(w, xx + 1, yy, zz, VINE_WEST);
                    if (random.nextInt(4) == 0 && genTile(w, xx, yy, zz - 1) == 0) addVine(w, xx, yy, zz - 1, VINE_SOUTH);
                    if (random.nextInt(4) == 0 && genTile(w, xx, yy, zz + 1) == 0) addVine(w, xx, yy, zz + 1, VINE_NORTH);
                }
    }
    return true;
}

bool groundBushFeature(World* w, Random& random, int x, int y, int z, int trunkType, int leafType) {
    int t = 0;
    while (((t = genTile(w, x, y, z)) == 0 || t == LEAVES) && y > 0) y--;
    int tile = genTile(w, x, y, z);
    if (tile == DIRT || tile == GRASS) {
        y++;
        genSet(w, x, y, z, LOG, trunkType);
        for (int yy = y; yy <= y + 2; yy++) {
            int yo = yy - y;
            int offs = 2 - yo;
            for (int xx = x - offs; xx <= x + offs; xx++) {
                int xo = xx - x;
                for (int zz = z - offs; zz <= z + offs; zz++) {
                    int zo = zz - z;
                    if (iabs(xo) == offs && iabs(zo) == offs && random.nextInt(2) == 0) continue;
                    if (!solid(genTile(w, xx, yy, zz))) genSet(w, xx, yy, zz, LEAVES, leafType);
                }
            }
        }
    }
    return true;
}

bool hugeMushroomFeature(World* w, Random& random, int x, int y, int z, int forcedType) {
    int type = random.nextInt(2);
    if (forcedType >= 0) type = forcedType;
    int treeHeight = random.nextInt(3) + 4;
    bool free = true;
    if (y < 1 || y + treeHeight + 1 >= WORLD_H) return false;
    for (int yy = y; yy <= y + 1 + treeHeight; yy++) {
        int r = 3;
        if (yy <= (y + 3)) r = 0;
        for (int xx = x - r; xx <= x + r && free; xx++)
            for (int zz = z - r; zz <= z + r && free; zz++) {
                if (yy >= 0 && yy < WORLD_H) {
                    int tt = genTile(w, xx, yy, zz);
                    if (tt != 0 && tt != LEAVES) free = false;
                } else {
                    free = false;
                }
            }
    }
    int belowTile = genTile(w, x, y - 1, z);
    if (belowTile != DIRT && belowTile != GRASS && belowTile != MYCEL) return false;
    if (!free) return false;
    int low = y + treeHeight;
    if (type == 1) low = y + treeHeight - 3;
    for (int yy = low; yy <= y + treeHeight; yy++) {
        int offs = 1;
        if (yy < y + treeHeight) offs += 1;
        if (type == 0) offs = 3;
        for (int xx = x - offs; xx <= x + offs; xx++)
            for (int zz = z - offs; zz <= z + offs; zz++) {
                int data = 5;
                if (xx == x - offs) data--;
                if (xx == x + offs) data++;
                if (zz == z - offs) data -= 3;
                if (zz == z + offs) data += 3;
                if (type == 0 || yy < y + treeHeight) {
                    if ((xx == x - offs || xx == x + offs) && (zz == z - offs || zz == z + offs)) continue;
                    if (xx == x - (offs - 1) && zz == z - offs) data = 1;
                    if (xx == x - offs && zz == z - (offs - 1)) data = 1;
                    if (xx == x + (offs - 1) && zz == z - offs) data = 3;
                    if (xx == x + offs && zz == z - (offs - 1)) data = 3;
                    if (xx == x - (offs - 1) && zz == z + offs) data = 7;
                    if (xx == x - offs && zz == z + (offs - 1)) data = 7;
                    if (xx == x + (offs - 1) && zz == z + offs) data = 9;
                    if (xx == x + offs && zz == z + (offs - 1)) data = 9;
                }
                if (data == 5 && yy < y + treeHeight) data = 0;

                if (data != 0 || y >= y + treeHeight - 1)
                    if (!solid(genTile(w, xx, yy, zz))) genSet(w, xx, yy, zz, HUGE_MUSHROOM1 + type, data);
            }
    }
    for (int hh = 0; hh < treeHeight; hh++) {
        int t = genTile(w, x, y + hh, z);
        if (!solid(t)) genSet(w, x, y + hh, z, HUGE_MUSHROOM1 + type, 10);
    }
    return true;
}

bool lakeFeature(World* w, Random& random, int x, int y, int z, int tile) {
    x -= 8;
    z -= 8;
    while (y > 5 && isEmptyTile(w, x, y, z)) y--;
    if (y <= 4) return false;
    y -= 4;
    if (tutorial::intersects(x, y, z, x + 16, y + 8, z + 16)) return false;
    bool grid[16 * 16 * 8] = { false };
    int spots = random.nextInt(4) + 4;
    for (int i = 0; i < spots; i++) {
        float xr = random.nextDouble() * 6 + 3;
        float yr = random.nextDouble() * 4 + 2;
        float zr = random.nextDouble() * 6 + 3;
        float xp = random.nextDouble() * (16 - xr - 2) + 1 + xr / 2;
        float yp = random.nextDouble() * (8 - yr - 4) + 2 + yr / 2;
        float zp = random.nextDouble() * (16 - zr - 2) + 1 + zr / 2;
        const float ixr = 2.0f / xr, iyr = 2.0f / yr, izr = 2.0f / zr;
        for (int xx = 1; xx < 15; xx++)
            for (int zz = 1; zz < 15; zz++)
                for (int yy = 1; yy < 7; yy++) {
                    float xd = (xx - xp) * ixr;
                    float yd = (yy - yp) * iyr;
                    float zd = (zz - zp) * izr;
                    float d = xd * xd + yd * yd + zd * zd;
                    if (d < 1) grid[((xx) * 16 + (zz)) * 8 + (yy)] = true;
                }
    }
#define G(xx, zz, yy) grid[((xx) * 16 + (zz)) * 8 + (yy)]
#define RIM(xx, zz, yy) (!G(xx, zz, yy) && (((xx) < 15 && G((xx) + 1, zz, yy)) || ((xx) > 0 && G((xx) - 1, zz, yy)) || \
        ((zz) < 15 && G(xx, (zz) + 1, yy)) || ((zz) > 0 && G(xx, (zz) - 1, yy)) || \
        ((yy) < 7 && G(xx, zz, (yy) + 1)) || ((yy) > 0 && G(xx, zz, (yy) - 1))))
    for (int xx = 0; xx < 16; xx++)
        for (int zz = 0; zz < 16; zz++)
            for (int yy = 0; yy < 8; yy++)
                if (RIM(xx, zz, yy)) {
                    const Material& m = materialAt(w, x + xx, y + yy, z + zz);
                    if (yy >= 4 && m.isLiquid()) return false;
                    if (yy < 4 && (!m.isSolid() && genTile(w, x + xx, y + yy, z + zz) != tile)) return false;
                }
    for (int xx = 0; xx < 16; xx++)
        for (int zz = 0; zz < 16; zz++)
            for (int yy = 0; yy < 8; yy++)
                if (G(xx, zz, yy)) genSet(w, x + xx, y + yy, z + zz, yy >= 4 ? 0 : tile);

    extern int genBiomeTopAt(int x, int z);
    for (int xx = 0; xx < 16; xx++)
        for (int zz = 0; zz < 16; zz++)
            for (int yy = 4; yy < 8; yy++)
                if (G(xx, zz, yy)) {

                    if (genTile(w, x + xx, y + yy - 1, z + zz) == DIRT && y + yy >= genHeightmap(w, x + xx, z + zz))
                        genSet(w, x + xx, y + yy - 1, z + zz, genBiomeTopAt(x + xx, z + zz) == MYCEL ? MYCEL : GRASS);
                }
    if (tile == LAVA || tile == CALM_LAVA) {
        for (int xx = 0; xx < 16; xx++)
            for (int zz = 0; zz < 16; zz++)
                for (int yy = 0; yy < 8; yy++)
                    if (RIM(xx, zz, yy))
                        if ((yy < 4 || random.nextInt(2) != 0) && materialAt(w, x + xx, y + yy, z + zz).isSolid())
                            genSet(w, x + xx, y + yy, z + zz, ROCK);
    }

    if (tile == WATER || tile == CALM_WATER) {
        extern float genBiomeTempAt(int x, int z);
        for (int xx = 0; xx < 16; xx++)
            for (int zz = 0; zz < 16; zz++) {
                int yy = 4;
                if (shouldFreeze(w, x + xx, y + yy, z + zz, genBiomeTempAt(x + xx, z + zz)))
                    genSet(w, x + xx, y + yy, z + zz, ICE);
            }
    }
#undef RIM
#undef G
    return true;
}

bool oreFeature(World* w, Random& random, int x, int y, int z, int tile, int count, int target) {
    float dir = random.nextFloat() * PI;
    float x0 = x + 8 + msin(dir) * count / 8;
    float x1 = x + 8 - msin(dir) * count / 8;
    float z0 = z + 8 + mcos(dir) * count / 8;
    float z1 = z + 8 - mcos(dir) * count / 8;
    float y0 = y + random.nextInt(3) - 2;
    float y1 = y + random.nextInt(3) - 2;

    bool collisionsExpected = false;
    if (tutorial::active()) {
        float maxr = (float)(count / 16) + 1;
        collisionsExpected = tutorial::intersects((int)(x0 - 1), (int)(y0 - 1), (int)(z0 - 1),
                                                  mfloor(x1 + maxr / 2), mfloor(y1 + maxr / 2), mfloor(z1 + maxr / 2));
    }

    const int stride = count >= 16 ? 2 : 1;
    for (int d = 0; d <= count; d += stride) {
        float xx = x0 + (x1 - x0) * d / count;
        float yy = y0 + (y1 - y0) * d / count;
        float zz = z0 + (z1 - z0) * d / count;
        float ss = random.nextDouble() * count / 16;
        float r = (msin(d * PI / count) + 1) * ss + 1;
        if (stride == 2 && d < count) {
            const float ss2 = random.nextDouble() * count / 16;
            const float r2 = (msin((d + 1) * PI / count) + 1) * ss2 + 1;
            if (r2 > r) r = r2;
        }
        float hr = r;
        int xt0 = mfloor(xx - r / 2), yt0 = mfloor(yy - hr / 2), zt0 = mfloor(zz - r / 2);
        int xt1 = mfloor(xx + r / 2), yt1 = mfloor(yy + hr / 2), zt1 = mfloor(zz + r / 2);
        if (collisionsExpected && tutorial::intersects(xt0, yt0, zt0, xt1, yt1, zt1)) continue;

        const float ir = 2.0f / r, ihr = 2.0f / hr;
        for (int x2 = xt0; x2 <= xt1; x2++) {
            float xd = ((x2 + 0.5f) - xx) * ir;
            if (xd * xd >= 1) continue;
            for (int y2 = yt0; y2 <= yt1; y2++) {
                float yd = ((y2 + 0.5f) - yy) * ihr;
                if (xd * xd + yd * yd >= 1) continue;
                for (int z2 = zt0; z2 <= zt1; z2++) {
                    float zd = ((z2 + 0.5f) - zz) * ir;
                    if (xd * xd + yd * yd + zd * zd < 1 && genTile(w, x2, y2, z2) == target)
                        genSet(w, x2, y2, z2, tile);
                }
            }
        }
    }
    return true;
}

bool sandFeature(World* w, Random& random, int x, int y, int z, int radius, int tile) {
    if (&materialAt(w, x, y, z) != &Material::water) return false;
    int r = random.nextInt(radius - 2) + 2;
    const int yr = 2;
    if (tutorial::intersects(x - r, y - yr, z - r, x + r, y + yr, z + r)) return false;
    for (int xx = x - r; xx <= x + r; xx++)
        for (int zz = z - r; zz <= z + r; zz++) {
            int xd = xx - x, zd = zz - z;
            if (xd * xd + zd * zd > r * r) continue;
            for (int yy = y - yr; yy <= y + yr; yy++) {
                int t = genTile(w, xx, yy, zz);
                if (t == DIRT || t == GRASS) genSet(w, xx, yy, zz, tile);
            }
        }
    return true;
}

bool clayFeature(World* w, Random& random, int x, int y, int z, int radius) {
    if (&materialAt(w, x, y, z) != &Material::water) return false;
    int r = random.nextInt(radius - 2) + 2;
    const int yr = 1;
    for (int xx = x - r; xx <= x + r; xx++)
        for (int zz = z - r; zz <= z + r; zz++) {
            int xd = xx - x, zd = zz - z;
            if (xd * xd + zd * zd > r * r) continue;
            for (int yy = y - yr; yy <= y + yr; yy++) {
                int t = genTile(w, xx, yy, zz);
                if (t == DIRT || t == CLAY) genSet(w, xx, yy, zz, CLAY);
            }
        }
    return true;
}

bool springFeature(World* w, Random& random, int x, int y, int z, int tile) {
    (void)random;
    if (tutorial::intersects(x, y, z, x, y, z)) return false;
    if (genTile(w, x, y + 1, z) != ROCK) return false;
    if (genTile(w, x, y - 1, z) != ROCK) return false;
    if (genTile(w, x, y, z) != 0 && genTile(w, x, y, z) != ROCK) return false;
    int rockCount = 0;
    if (genTile(w, x - 1, y, z) == ROCK) rockCount++;
    if (genTile(w, x + 1, y, z) == ROCK) rockCount++;
    if (genTile(w, x, y, z - 1) == ROCK) rockCount++;
    if (genTile(w, x, y, z + 1) == ROCK) rockCount++;
    int holeCount = 0;
    if (isEmptyTile(w, x - 1, y, z)) holeCount++;
    if (isEmptyTile(w, x + 1, y, z)) holeCount++;
    if (isEmptyTile(w, x, y, z - 1)) holeCount++;
    if (isEmptyTile(w, x, y, z + 1)) holeCount++;
    if (rockCount == 3 && holeCount == 1) {
        genSet(w, x, y, z, tile);

        if (worldReady(w, x, z)) worldScheduleTick(w, x, y, z, (unsigned char)tile, tile == WATER ? 5 : 30);
    }
    return true;
}

bool flowerFeature(World* w, Random& random, int x, int y, int z, int tile) {
    if (tutorial::intersects(x - 8, y - 4, z - 8, x + 8, y + 4, z + 8)) return false;
    for (int i = 0; i < 64; i++) {
        int x2 = x + random.nextInt(8) - random.nextInt(8);
        int y2 = y + random.nextInt(4) - random.nextInt(4);
        int z2 = z + random.nextInt(8) - random.nextInt(8);
        if (isEmptyTile(w, x2, y2, z2)) pend(x2, y2, z2, tile, 0);
    }
    return true;
}

bool tallGrassFeature(World* w, Random& random, int x, int y, int z, int type) {
    int t = 0;
    while (((t = genTile(w, x, y, z)) == 0 || t == LEAVES) && y > 0) y--;
    for (int i = 0; i < 128; i++) {
        int x2 = x + random.nextInt(8) - random.nextInt(8);
        int y2 = y + random.nextInt(4) - random.nextInt(4);
        int z2 = z + random.nextInt(8) - random.nextInt(8);
        if (isEmptyTile(w, x2, y2, z2)) pend(x2, y2, z2, TALLGRASS, type);
    }
    return true;
}

bool deadBushFeature(World* w, Random& random, int x, int y, int z) {
    int t = 0;
    while (((t = genTile(w, x, y, z)) == 0 || t == LEAVES) && y > 0) y--;
    for (int i = 0; i < 4; i++) {
        int x2 = x + random.nextInt(8) - random.nextInt(8);
        int y2 = y + random.nextInt(4) - random.nextInt(4);
        int z2 = z + random.nextInt(8) - random.nextInt(8);
        if (isEmptyTile(w, x2, y2, z2)) pend(x2, y2, z2, TALLGRASS, TG_DEAD_SHRUB);
    }
    return true;
}

static bool reedsCanSurvive(World* w, int x, int y, int z) {
    int below = genTile(w, x, y - 1, z);
    if (below == REEDS) return true;
    if (below != GRASS && below != DIRT && below != SAND) return false;
    return &materialAt(w, x - 1, y - 1, z) == &Material::water || &materialAt(w, x + 1, y - 1, z) == &Material::water ||
           &materialAt(w, x, y - 1, z - 1) == &Material::water || &materialAt(w, x, y - 1, z + 1) == &Material::water;
}

bool reedsFeature(World* w, Random& random, int x, int y, int z) {
    for (int i = 0; i < 20; i++) {
        int x2 = x + random.nextInt(4) - random.nextInt(4);
        int y2 = y;
        int z2 = z + random.nextInt(4) - random.nextInt(4);
        if (tutorial::intersects(x2, y2, z2, x2, y2, z2)) continue;
        if (!isEmptyTile(w, x2, y2, z2)) continue;
        if (&materialAt(w, x2 - 1, y2 - 1, z2) == &Material::water || &materialAt(w, x2 + 1, y2 - 1, z2) == &Material::water ||
            &materialAt(w, x2, y2 - 1, z2 - 1) == &Material::water || &materialAt(w, x2, y2 - 1, z2 + 1) == &Material::water) {
            int h = 2 + random.nextInt(random.nextInt(3) + 1);
            for (int yy = 0; yy < h; yy++)
                if (reedsCanSurvive(w, x2, y2 + yy, z2)) genSet(w, x2, y2 + yy, z2, REEDS);
        }
    }
    return true;
}

static bool cactusCanSurvive(World* w, int x, int y, int z) {
    if (materialAt(w, x - 1, y, z).isSolid()) return false;
    if (materialAt(w, x + 1, y, z).isSolid()) return false;
    if (materialAt(w, x, y, z - 1).isSolid()) return false;
    if (materialAt(w, x, y, z + 1).isSolid()) return false;
    int below = genTile(w, x, y - 1, z);
    return below == CACTUS || below == SAND;
}

bool cactusFeature(World* w, Random& random, int x, int y, int z) {
    for (int i = 0; i < 10; i++) {
        int x2 = x + random.nextInt(8) - random.nextInt(8);
        int y2 = y + random.nextInt(4) - random.nextInt(4);
        int z2 = z + random.nextInt(8) - random.nextInt(8);
        if (!isEmptyTile(w, x2, y2, z2)) continue;
        int h = 1 + random.nextInt(random.nextInt(3) + 1);
        for (int yy = 0; yy < h; yy++)
            if (cactusCanSurvive(w, x2, y2 + yy, z2)) genSet(w, x2, y2 + yy, z2, CACTUS);
    }
    return true;
}

bool pumpkinFeature(World* w, Random& random, int x, int y, int z) {
    for (int i = 0; i < 64; i++) {
        int x2 = x + random.nextInt(8) - random.nextInt(8);
        int y2 = y + random.nextInt(4) - random.nextInt(4);
        int z2 = z + random.nextInt(8) - random.nextInt(8);

        if (isEmptyTile(w, x2, y2, z2) && genTile(w, x2, y2 - 1, z2) == GRASS)
            genSet(w, x2, y2, z2, PUMPKIN, random.nextInt(4));
    }
    return true;
}

bool vinesFeature(World* w, Random& random, int x, int y, int z) {

    static const int dx[4] = { 0, 0, 1, -1 }, dz[4] = { 1, -1, 0, 0 };
    static const int bit[4] = { VINE_SOUTH, VINE_NORTH, VINE_EAST, VINE_WEST };
    int ox = x, oz = z;
    while (y < 128) {
        if (isEmptyTile(w, x, y, z)) {
            for (int f = 0; f < 4; f++)
                if (vineAcceptableNeighbor(genTile(w, x + dx[f], y, z + dz[f]))) {
                    genSet(w, x, y, z, VINE, bit[f]);
                    break;
                }
        } else {
            x = ox + random.nextInt(4) - random.nextInt(4);
            z = oz + random.nextInt(4) - random.nextInt(4);
        }
        y++;
    }
    return true;
}

bool waterlilyFeature(World* w, Random& random, int x, int y, int z) {
    for (int i = 0; i < 10; i++) {
        int x2 = x + random.nextInt(8) - random.nextInt(8);
        int y2 = y + random.nextInt(4) - random.nextInt(4);
        int z2 = z + random.nextInt(8) - random.nextInt(8);

        if (isEmptyTile(w, x2, y2, z2) && genTile(w, x2, y2 - 1, z2) == CALM_WATER)
            genSet(w, x2, y2, z2, WATERLILY);
    }
    return true;
}

bool shouldFreeze(World* w, int x, int y, int z, float temperature) {
    if (temperature > 0.15f) return false;
    if (y < 0 || y >= WORLD_H || lightBlockGet(w, x, y, z) >= 10) return false;
    int current = genTile(w, x, y, z);
    return (current == CALM_WATER || current == WATER) && genData(w, x, y, z) == 0;
}

bool shouldSnow(World* w, int x, int y, int z, float temperature) {
    if (temperature > 0.15f) return false;
    if (y < 0 || y >= WORLD_H || lightBlockGet(w, x, y, z) >= 10) return false;
    int below = genTile(w, x, y - 1, z);
    if (genTile(w, x, y, z) != AIR) return false;

    if (below == 0 || (below != LEAVES && !solid(below))) return false;
    if (!materialOf((unsigned char)below).blocksMotion()) return false;
    return below != ICE;
}

}
