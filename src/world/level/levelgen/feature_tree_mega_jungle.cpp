#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/world.h"
#include <math.h>

static const double LCE_PI = 3.14159265358979323846;
static float lceSin(float i) {
    const float sinScale = 65536.0f / (float)(LCE_PI * 2);
    int k = (int)(i * sinScale) & 65535;
    return (float)sin(k * LCE_PI * 2 / 65536.0f);
}
static float lceCos(float i) {
    const float sinScale = 65536.0f / (float)(LCE_PI * 2);
    int k = (int)(i * sinScale + 65536 / 4) & 65535;
    return (float)sin(k * LCE_PI * 2 / 65536.0f);
}

static void placeLeaves(World* w, int x, int z, int topPosition, int baseRadius, gen::Random& random) {
    int grassHeight = 2;
    for (int yy = topPosition; yy >= topPosition - grassHeight; yy--) {
        int yo = yy - topPosition;
        int radius = baseRadius + 1 - yo;
        for (int xx = x - radius; xx <= x + radius + 1; xx++) {
            int xo = xx - x;
            for (int zz = z - radius; zz <= z + radius + 1; zz++) {
                int zo = zz - z;
                if ((xo < 0 && zo < 0) && (xo * xo + zo * zo) > (radius * radius)) continue;
                if ((xo > 0 || zo > 0) && (xo * xo + zo * zo) > ((radius + 1) * (radius + 1))) continue;
                if (random.nextInt(4) == 0 && (xo * xo + zo * zo) > ((radius - 1) * (radius - 1))) continue;
                if (!isOpaque(worldBlock(w, xx, yy, zz)))
                    gen::genSet(w, xx, yy, zz, BLOCK_LEAVES, LEAF_JUNGLE);
            }
        }
    }
}

bool treeMegaJungle(World* w, gen::Random& random, int x, int y, int z, int baseHeight) {
    int treeHeight = random.nextInt(3) + baseHeight;

    bool free = true;
    if (y < 1 || y + treeHeight + 1 > WORLD_H) return false;
    if (tutorial::intersects(x - 2, y - 1, z - 2, x + 2, y + treeHeight, z + 2)) return false;

    for (int yy = y; yy <= y + 1 + treeHeight; yy++) {
        int r = 2;
        if (yy == y) r = 1;
        if (yy >= y + 1 + treeHeight - 2) r = 2;
        for (int xx = x - r; xx <= x + r && free; xx++) {
            for (int zz = z - r; zz <= z + r && free; zz++) {
                if (yy >= 0 && yy < WORLD_H) {
                    unsigned char tt = worldBlock(w, xx, yy, zz);
                    if (tt != BLOCK_AIR && tt != BLOCK_LEAVES && tt != BLOCK_GRASS && tt != BLOCK_DIRT &&
                        tt != BLOCK_LOG && tt != BLOCK_SAPLING) free = false;
                } else {
                    free = false;
                }
            }
        }
    }
    if (!free) return false;

    unsigned char belowTile = worldBlock(w, x, y - 1, z);
    if ((belowTile != BLOCK_GRASS && belowTile != BLOCK_DIRT) || y >= WORLD_H - treeHeight - 1) return false;

    gen::genSet(w, x, y - 1, z, BLOCK_DIRT);
    gen::genSet(w, x + 1, y - 1, z, BLOCK_DIRT);
    gen::genSet(w, x, y - 1, z + 1, BLOCK_DIRT);
    gen::genSet(w, x + 1, y - 1, z + 1, BLOCK_DIRT);

    placeLeaves(w, x, z, y + treeHeight, 2, random);

    int branchHeight = y + treeHeight - 2 - random.nextInt(4);
    while (branchHeight > y + treeHeight / 2) {
        float angle = random.nextFloat() * (float)LCE_PI * 2.0f;
        int bx = x + (int)(0.5f + lceCos(angle) * 4.0f);
        int bz = z + (int)(0.5f + lceSin(angle) * 4.0f);
        placeLeaves(w, bx, bz, branchHeight, 0, random);

        for (int b = 0; b < 5; b++) {
            bx = x + (int)(1.5f + lceCos(angle) * b);
            bz = z + (int)(1.5f + lceSin(angle) * b);
            gen::genSet(w, bx, branchHeight - 3 + b / 2, bz, BLOCK_LOG, LOG_JUNGLE);
        }
        branchHeight -= 2 + random.nextInt(4);
    }

    for (int hh = 0; hh < treeHeight; hh++) {
        unsigned char t = worldBlock(w, x, y + hh, z);
        if (t == BLOCK_AIR || t == BLOCK_LEAVES) {
            gen::genSet(w, x, y + hh, z, BLOCK_LOG, LOG_JUNGLE);
            if (hh > 0) {
                if (random.nextInt(3) > 0 && worldBlock(w, x - 1, y + hh, z) == BLOCK_AIR)
                    gen::genSet(w, x - 1, y + hh, z, BLOCK_VINE, VINE_EAST);
                if (random.nextInt(3) > 0 && worldBlock(w, x, y + hh, z - 1) == BLOCK_AIR)
                    gen::genSet(w, x, y + hh, z - 1, BLOCK_VINE, VINE_SOUTH);
            }
        }
        if (hh < (treeHeight - 1)) {
            t = worldBlock(w, x + 1, y + hh, z);
            if (t == BLOCK_AIR || t == BLOCK_LEAVES) {
                gen::genSet(w, x + 1, y + hh, z, BLOCK_LOG, LOG_JUNGLE);
                if (hh > 0) {
                    if (random.nextInt(3) > 0 && worldBlock(w, x + 2, y + hh, z) == BLOCK_AIR)
                        gen::genSet(w, x + 2, y + hh, z, BLOCK_VINE, VINE_WEST);
                    if (random.nextInt(3) > 0 && worldBlock(w, x + 1, y + hh, z - 1) == BLOCK_AIR)
                        gen::genSet(w, x + 1, y + hh, z - 1, BLOCK_VINE, VINE_SOUTH);
                }
            }
            t = worldBlock(w, x + 1, y + hh, z + 1);
            if (t == BLOCK_AIR || t == BLOCK_LEAVES) {
                gen::genSet(w, x + 1, y + hh, z + 1, BLOCK_LOG, LOG_JUNGLE);
                if (hh > 0) {
                    if (random.nextInt(3) > 0 && worldBlock(w, x + 2, y + hh, z + 1) == BLOCK_AIR)
                        gen::genSet(w, x + 2, y + hh, z + 1, BLOCK_VINE, VINE_WEST);
                    if (random.nextInt(3) > 0 && worldBlock(w, x + 1, y + hh, z + 2) == BLOCK_AIR)
                        gen::genSet(w, x + 1, y + hh, z + 2, BLOCK_VINE, VINE_NORTH);
                }
            }
            t = worldBlock(w, x, y + hh, z + 1);
            if (t == BLOCK_AIR || t == BLOCK_LEAVES) {
                gen::genSet(w, x, y + hh, z + 1, BLOCK_LOG, LOG_JUNGLE);
                if (hh > 0) {
                    if (random.nextInt(3) > 0 && worldBlock(w, x - 1, y + hh, z + 1) == BLOCK_AIR)
                        gen::genSet(w, x - 1, y + hh, z + 1, BLOCK_VINE, VINE_EAST);
                    if (random.nextInt(3) > 0 && worldBlock(w, x, y + hh, z + 2) == BLOCK_AIR)
                        gen::genSet(w, x, y + hh, z + 2, BLOCK_VINE, VINE_NORTH);
                }
            }
        }
    }
    return true;
}
