
#include "platform/sys.h"
#include "world/level/levelgen/hell_gen.h"
#include "world/level/levelgen/gen_hell.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/levelgen/biome_colours.h"

#include "world/level/levelgen/structure/nether_bridge_feature.h"
#include "world/level/dimension.h"
#include <new>

namespace gen { void placePendingPlants(World* w); }

static gen::HellLevelSource* g_hell = 0;
static long long g_hellSeed = 0;

static structure::NetherBridgeFeature* g_bridge = 0;
static SysSema s_bridgeLock = -1;
namespace {
struct BridgeGuard {
    BridgeGuard()  { if (s_bridgeLock >= 0) sysSemaWait(s_bridgeLock); }
    ~BridgeGuard() { if (s_bridgeLock >= 0) sysSemaSignal(s_bridgeLock); }
};
}
static structure::Level bridgeLevel(World* w) {
    return structure::Level(w, g_hellSeed, WORLD_SIZE_CHUNKS, HELL_SCALE);
}

void hellGenInit(long long seed) {
    if (g_hell && g_hellSeed == seed && g_hell->xzSize() == g_worldChunks) return;
    hellGenFree();
    if (s_bridgeLock < 0) s_bridgeLock = sysSemaCreate("mcNetherBridge", 1, 1);
    g_hell = new (std::nothrow) gen::HellLevelSource(seed, g_worldChunks);
    g_bridge = new (std::nothrow) structure::NetherBridgeFeature();
    g_hellSeed = seed;
}

void hellGenFree() {
    delete g_hell;
    g_hell = 0;
    BridgeGuard lock;
    delete g_bridge;
    g_bridge = 0;
}

bool hellFortressMobs(int x, int y, int z, const structure::MobSpawnerData** list, int* n) {
    BridgeGuard lock;
    if (!g_bridge || !g_bridge->isInsideFeature(x, y, z)) return false;
    *list = &g_bridge->getBridgeEnemies()[0];
    *n = (int)g_bridge->getBridgeEnemies().size();
    return true;
}

void chunkGenerateHell(World* w, int cx, int cz) {
    if (!g_hell) return;

    static unsigned char* s_blocks = 0;
    if (!s_blocks) s_blocks = new (std::nothrow) unsigned char[16 * 16 * 128];
    if (!s_blocks) return;
    g_hell->getChunk(cx, cz, s_blocks);

    if (g_bridge) {
        BridgeGuard lock;
        structure::Level level = bridgeLevel(w);
        g_bridge->apply(&level, cx, cz);
    }
    for (int x = 0; x < 16; x++)
        for (int z = 0; z < 16; z++) {
            blockColumnPut(w, cx * 16 + x, cz * 16 + z, s_blocks + (x << 11 | z << 7));
            worldBiomeSet(w, cx * 16 + x, cz * 16 + z, LCE_BIOME_HELL);
        }
}

static inline bool emptyAt(World* w, int x, int y, int z) { return gen::genTile(w, x, y, z) == BLOCK_AIR; }

static void hellSpring(World* w, int x, int y, int z, int tile, bool hidden = false) {
    using gen::genTile;
    if (genTile(w, x, y + 1, z) != BLOCK_NETHERRACK) return;
    if (genTile(w, x, y - 1, z) != BLOCK_NETHERRACK) return;
    if (genTile(w, x, y, z) != 0 && genTile(w, x, y, z) != BLOCK_NETHERRACK) return;
    int rockCount = 0;
    if (genTile(w, x - 1, y, z) == BLOCK_NETHERRACK) rockCount++;
    if (genTile(w, x + 1, y, z) == BLOCK_NETHERRACK) rockCount++;
    if (genTile(w, x, y, z - 1) == BLOCK_NETHERRACK) rockCount++;
    if (genTile(w, x, y, z + 1) == BLOCK_NETHERRACK) rockCount++;
    if (genTile(w, x, y - 1, z) == BLOCK_NETHERRACK) rockCount++;
    int holeCount = 0;
    if (emptyAt(w, x - 1, y, z)) holeCount++;
    if (emptyAt(w, x + 1, y, z)) holeCount++;
    if (emptyAt(w, x, y, z - 1)) holeCount++;
    if (emptyAt(w, x, y, z + 1)) holeCount++;
    if (emptyAt(w, x, y - 1, z)) holeCount++;
    if (hidden) {
        if (rockCount == 5) gen::genSet(w, x, y, z, BLOCK_CALM_LAVA);
    } else if (rockCount == 4 && holeCount == 1) {
        gen::genSet(w, x, y, z, tile);

        if (worldReady(w, x, z)) worldScheduleTick(w, x, y, z, (unsigned char)tile, 30);
    }
}

static void hellFire(World* w, gen::Random& r, int x, int y, int z) {
    for (int i = 0; i < 64; i++) {
        int x2 = x + r.nextInt(8) - r.nextInt(8);
        int y2 = y + r.nextInt(4) - r.nextInt(4);
        int z2 = z + r.nextInt(8) - r.nextInt(8);
        if (!emptyAt(w, x2, y2, z2)) continue;
        if (gen::genTile(w, x2, y2 - 1, z2) != BLOCK_NETHERRACK) continue;
        gen::genSet(w, x2, y2, z2, BLOCK_FIRE);
    }
}

static void lightGem(World* w, gen::Random& r, int x, int y, int z) {
    using gen::genTile;
    if (!emptyAt(w, x, y, z)) return;
    if (genTile(w, x, y + 1, z) != BLOCK_NETHERRACK) return;
    gen::genSet(w, x, y, z, BLOCK_GLOWSTONE);
    for (int i = 0; i < 1500; i++) {
        int x2 = x + r.nextInt(8) - r.nextInt(8);
        int y2 = y - r.nextInt(12);
        int z2 = z + r.nextInt(8) - r.nextInt(8);
        if (genTile(w, x2, y2, z2) != 0) continue;
        int count = 0;
        if (genTile(w, x2 - 1, y2, z2) == BLOCK_GLOWSTONE) count++;
        if (genTile(w, x2 + 1, y2, z2) == BLOCK_GLOWSTONE) count++;
        if (genTile(w, x2, y2 - 1, z2) == BLOCK_GLOWSTONE) count++;
        if (genTile(w, x2, y2 + 1, z2) == BLOCK_GLOWSTONE) count++;
        if (genTile(w, x2, y2, z2 - 1) == BLOCK_GLOWSTONE) count++;
        if (genTile(w, x2, y2, z2 + 1) == BLOCK_GLOWSTONE) count++;
        if (count == 1) gen::genSet(w, x2, y2, z2, BLOCK_GLOWSTONE);
    }
}

namespace {
struct HellDecor {
    int xo, zo;
    int step;
    int i, count;
    gen::Random pprandom;
};
HellDecor s_h;
enum { H_SPRINGS, H_FIRE, H_GEMS, H_PORTALGEMS, H_MUSHROOMS, H_QUARTZ, H_DONE };
}

bool hellPostProcessPhase(World* w, int xt, int zt, int phase) {
    if (!g_hell) return true;
    gen::Random& r = s_h.pprandom;
    const int GEN_DEPTH = 128;
    if (phase == 0) {
        s_h.xo = xt * 16; s_h.zo = zt * 16;

        const long long seed = g_hell->seed();
        r.setSeed(seed);
        long long xScale = r.nextLong() / 2 * 2 + 1;
        long long zScale = r.nextLong() / 2 * 2 + 1;
        r.setSeed((long long)((unsigned long long)xt * (unsigned long long)xScale +
                              (unsigned long long)zt * (unsigned long long)zScale) ^ seed);

        if (g_bridge) {
            BridgeGuard lock;
            structure::Level level = bridgeLevel(w);
            g_bridge->postProcess(&level, &r, xt, zt);
        }
        s_h.step = H_SPRINGS; s_h.i = 0;
    }
    const int xo = s_h.xo, zo = s_h.zo;
    switch (s_h.step) {
    case H_SPRINGS:
        for (int i = 0; i < 8; i++) {
            int x = xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH - 8) + 4;
            int z = zo + r.nextInt(16) + 8;
            hellSpring(w, x, y, z, BLOCK_LAVA);
        }
        s_h.count = r.nextInt(r.nextInt(10) + 1) + 1;
        s_h.step = H_FIRE;
        return false;
    case H_FIRE:
        for (int i = 0; i < s_h.count; i++) {
            int x = xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH - 8) + 4;
            int z = zo + r.nextInt(16) + 8;
            hellFire(w, r, x, y, z);
        }
        s_h.count = r.nextInt(r.nextInt(10) + 1);
        s_h.i = 0;
        s_h.step = H_GEMS;
        return false;
    case H_GEMS:
        if (s_h.i < s_h.count) {
            int x = xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH - 8) + 4;
            int z = zo + r.nextInt(16) + 8;
            lightGem(w, r, x, y, z);
            s_h.i++;
            return false;
        }
        s_h.i = 0;
        s_h.step = H_PORTALGEMS;
        return false;
    case H_PORTALGEMS:
        if (s_h.i < 10) {
            int x = xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = zo + r.nextInt(16) + 8;
            lightGem(w, r, x, y, z);
            s_h.i++;
            return false;
        }
        s_h.step = H_MUSHROOMS;
        return false;
    case H_MUSHROOMS:
        if (r.nextInt(1) == 0) {
            int x = xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = zo + r.nextInt(16) + 8;
            gen::flowerFeature(w, r, x, y, z, BLOCK_MUSHROOM_BROWN);
        }
        if (r.nextInt(1) == 0) {
            int x = xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = zo + r.nextInt(16) + 8;
            gen::flowerFeature(w, r, x, y, z, BLOCK_MUSHROOM_RED);
        }
        s_h.step = H_QUARTZ;
        return false;
    case H_QUARTZ:
    default:

        for (int i = 0; i < 16; i++) {
            int x = xo + r.nextInt(16);
            int y = r.nextInt(GEN_DEPTH - 20) + 10;
            int z = zo + r.nextInt(16);
            gen::oreFeature(w, r, x, y, z, BLOCK_ORE_QUARTZ, 13, BLOCK_NETHERRACK);
        }
        for (int i = 0; i < 16; i++) {
            int x = xo + r.nextInt(16);
            int y = r.nextInt(GEN_DEPTH - 20) + 10;
            int z = zo + r.nextInt(16);
            hellSpring(w, x, y, z, BLOCK_LAVA, true);
        }
        s_h.step = H_DONE;
        return true;
    }
}

void hellAfterLight(World* w) {
    gen::placePendingPlants(w);
}

static long long  g_flatSeed = 0;
static gen::Random s_flatRandom;
static gen::Random s_flatPp;

void hellFlatGenInit(long long seed) {
    hellGenFree();
    g_flatSeed = seed;
}

void chunkGenerateHellFlat(World* w, int xOffs, int zOffs) {
    static unsigned char* s_blocks = 0;
    if (!s_blocks) s_blocks = new (std::nothrow) unsigned char[16 * 16 * 128];
    if (!s_blocks) return;
    unsigned char* blocks = s_blocks;
    const int genDepth = 128, genDepthMinusOne = 127;

    const int m_XZSize = g_worldChunks;
    gen::Random* random = &s_flatRandom;

    random->setSeed((long long)((unsigned long long)xOffs * 341873128712ULL +
                                (unsigned long long)zOffs * 132897987541ULL));

    for (int xc = 0; xc < 16; xc++)
        for (int zc = 0; zc < 16; zc++)
            for (int yc = 0; yc < genDepth; yc++) {
                int block = 0;
                if ((yc <= 6) || (yc >= 121)) block = BLOCK_NETHERRACK;
                blocks[xc << 11 | zc << 7 | yc] = (unsigned char)block;
            }

    for (int x = 0; x < 16; x++)
        for (int z = 0; z < 16; z++)
            for (int y = genDepthMinusOne; y >= 0; y--) {
                int offs = (z * 16 + x) * genDepth + y;

                bool blockSet = false;
                if (xOffs <= -(m_XZSize / 2)) {
                    if (z - random->nextInt(4) <= 0 || xOffs < -(m_XZSize / 2)) {
                        blocks[offs] = BLOCK_BEDROCK;
                        blockSet = true;
                    }
                }
                if (zOffs <= -(m_XZSize / 2)) {
                    if (x - random->nextInt(4) <= 0 || zOffs < -(m_XZSize / 2)) {
                        blocks[offs] = BLOCK_BEDROCK;
                        blockSet = true;
                    }
                }
                if (xOffs >= (m_XZSize / 2) - 1) {
                    if (z + random->nextInt(4) >= 15 || xOffs > (m_XZSize / 2)) {
                        blocks[offs] = BLOCK_BEDROCK;
                        blockSet = true;
                    }
                }
                if (zOffs >= (m_XZSize / 2) - 1) {
                    if (x + random->nextInt(4) >= 15 || zOffs > (m_XZSize / 2)) {
                        blocks[offs] = BLOCK_BEDROCK;
                        blockSet = true;
                    }
                }
                if (blockSet) continue;

                if (y >= genDepthMinusOne - random->nextInt(5)) {
                    blocks[offs] = BLOCK_BEDROCK;
                } else if (y <= 0 + random->nextInt(5)) {
                    blocks[offs] = BLOCK_BEDROCK;
                }
            }

    for (int x = 0; x < 16; x++)
        for (int z = 0; z < 16; z++) {
            blockColumnPut(w, xOffs * 16 + x, zOffs * 16 + z, blocks + (x << 11 | z << 7));
            worldBiomeSet(w, xOffs * 16 + x, zOffs * 16 + z, LCE_BIOME_HELL);
        }
}

bool hellFlatPostProcessPhase(World* w, int xt, int zt, int ) {
    gen::Random* pprandom = &s_flatPp;
    const int genDepth = 128;
    const int xo = xt * 16, zo = zt * 16;

    pprandom->setSeed(g_flatSeed);
    long long xScale = pprandom->nextLong() / 2 * 2 + 1;
    long long zScale = pprandom->nextLong() / 2 * 2 + 1;
    pprandom->setSeed((long long)((unsigned long long)xt * (unsigned long long)xScale +
                                  (unsigned long long)zt * (unsigned long long)zScale) ^ g_flatSeed);

    int count = pprandom->nextInt(pprandom->nextInt(10) + 1) + 1;
    for (int i = 0; i < count; i++) {
        int x = xo + pprandom->nextInt(16) + 8;
        int y = pprandom->nextInt(genDepth - 8) + 4;
        int z = zo + pprandom->nextInt(16) + 8;
        hellFire(w, *pprandom, x, y, z);
    }

    count = pprandom->nextInt(pprandom->nextInt(10) + 1);
    for (int i = 0; i < count; i++) {
        int x = xo + pprandom->nextInt(16) + 8;
        int y = pprandom->nextInt(genDepth - 8) + 4;
        int z = zo + pprandom->nextInt(16) + 8;
        lightGem(w, *pprandom, x, y, z);
    }
    return true;
}
