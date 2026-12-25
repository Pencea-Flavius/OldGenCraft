
#include "world/level/levelgen/end_gen.h"
#include "world/level/levelgen/gen_end.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/biome_colours.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/entity.h"
#include "world/entity/entity_factory.h"
#include "world/entity/entity_types.h"

#include <math.h>
#include <new>

static gen::EndLevelSource* g_end = 0;

static int s_highestY = -1000;

void endGenInit(long long seed) {
    if (g_end && g_end->seed() == seed) return;
    endGenFree();
    g_end = new (std::nothrow) gen::EndLevelSource(seed);
    s_highestY = -1000;
}

void endGenFree() {
    delete g_end;
    g_end = 0;
}

void chunkGenerateEnd(World* w, int cx, int cz) {
    if (!g_end) return;

    static unsigned char* s_blocks = 0;
    if (!s_blocks) s_blocks = new (std::nothrow) unsigned char[16 * 16 * 128];
    if (!s_blocks) return;
    g_end->getChunk(cx, cz, s_blocks);
    for (int x = 0; x < 16; x++)
        for (int z = 0; z < 16; z++) {
            blockColumnPut(w, cx * 16 + x, cz * 16 + z, s_blocks + (x << 11 | z << 7));
            worldBiomeSet(w, cx * 16 + x, cz * 16 + z, LCE_BIOME_SKY);
        }
}

static inline bool isEmptyTile(World* w, int x, int y, int z) { return gen::genTile(w, x, y, z) == BLOCK_AIR; }

static void addGenEntity(int typeId, float x, float y, float z, float yRot) {
    Entity* e = EntityFactory::createEntity(typeId, &g_level);
    if (!e) return;
    e->moveTo(x, y, z, yRot, 0);
    g_level.addEntity(e);
}

static void spikePlaceWithIndex(World* w, gen::Random& random, int x, int y, int z, int iIndex, int iRadius) {
    const int tile = BLOCK_END_STONE;
    const int genDepth = 128;
    const int hh = 12 + (iIndex * 3);

    for (int xx = x - iRadius; xx <= x + iRadius; xx++)
        for (int zz = z - iRadius; zz <= z + iRadius; zz++) {
            const int xd = xx - x, zd = zz - z;
            if (xd * xd + zd * zd <= iRadius * iRadius + 1) {
                int iTileBelow = 1;
                while ((y - iTileBelow > -10) && gen::genTile(w, xx, y - iTileBelow, zz) != tile) {
                    gen::genSet(w, xx, y - iTileBelow, zz, BLOCK_OBSIDIAN);
                    iTileBelow++;
                }
            }
        }

    for (int yy = y; yy < y + hh; yy++) {
        if (yy >= genDepth) break;
        for (int xx = x - iRadius; xx <= x + iRadius; xx++)
            for (int zz = z - iRadius; zz <= z + iRadius; zz++) {
                const int xd = xx - x, zd = zz - z;
                if (xd * xd + zd * zd <= iRadius * iRadius + 1) gen::genSet(w, xx, yy, zz, BLOCK_OBSIDIAN);
            }
    }

    if (iIndex > 5) {
        for (int yy = y; yy < y + hh; yy++) {
            if (yy >= genDepth) break;
            for (int xx = x - 2; xx <= x + 2; xx++)
                for (int zz = z - 2; zz <= z + 2; zz++) {
                    const int xd = xx - x, zd = zz - z;
                    if (xd * xd + zd * zd >= 2 * 2 && yy == (y + hh - 1)) {
                        gen::genSet(w, xx, y + hh, zz, BLOCK_IRON_BARS);
                        gen::genSet(w, xx, y + hh + 1, zz, BLOCK_IRON_BARS);
                        gen::genSet(w, xx, y + hh + 2, zz, BLOCK_IRON_BARS);
                    }
                }
        }

        const int yy = y + hh + 3;
        if (yy < genDepth)
            for (int xx = x - 2; xx <= x + 2; xx++)
                for (int zz = z - 2; zz <= z + 2; zz++) gen::genSet(w, xx, yy, zz, BLOCK_IRON_BARS);
    }

    addGenEntity(EntityTypes::IdEnderCrystal, x + 0.5f, (float)(y + hh), z + 0.5f, random.nextFloat() * 360);
    gen::genSet(w, x, y + hh, z, BLOCK_BEDROCK);
}

static void endPodiumPlace(World* w, int x, int y, int z) {
    const int r = 4;
    for (int yy = y - 1; yy <= y + 32; yy++)
        for (int xx = x - r; xx <= x + r; xx++)
            for (int zz = z - r; zz <= z + r; zz++) {
                const float xd = (float)(xx - x), zd = (float)(zz - z);
                const float d = sqrtf(xd * xd + zd * zd);
                if (d <= r - 0.5f) {
                    if (yy < y) {
                        if (!(d > r - 1 - 0.5f)) gen::genSet(w, xx, yy, zz, BLOCK_BEDROCK);
                    } else if (yy > y) {
                        gen::genSet(w, xx, yy, zz, BLOCK_AIR);
                    } else {
                        if (d > r - 1 - 0.5f) gen::genSet(w, xx, yy, zz, BLOCK_BEDROCK);
                    }
                }
            }

    gen::genSet(w, x, y + 0, z, BLOCK_BEDROCK);
    gen::genSet(w, x, y + 1, z, BLOCK_BEDROCK);
    gen::genSet(w, x, y + 2, z, BLOCK_BEDROCK);
    gen::genSet(w, x - 1, y + 2, z, BLOCK_TORCH, 0);
    gen::genSet(w, x + 1, y + 2, z, BLOCK_TORCH, 0);
    gen::genSet(w, x, y + 2, z - 1, BLOCK_TORCH, 0);
    gen::genSet(w, x, y + 2, z + 1, BLOCK_TORCH, 0);
    gen::genSet(w, x, y + 3, z, BLOCK_BEDROCK);

    for (int yy = y - 5; yy < y - 1; yy++)
        for (int xx = x - (r - 1); xx <= x + (r - 1); xx++)
            for (int zz = z - (r - 1); zz <= z + (r - 1); zz++)
                if (isEmptyTile(w, xx, yy, zz)) gen::genSet(w, xx, yy, zz, BLOCK_END_STONE);
}

namespace {
struct Spike { int iChunkX, iChunkZ, x, z, radius; };
const Spike SpikeValA[8] = {
    {  32, -16,  40,   0, 2 },
    {  16,  16,  28,  28, 2 },
    { -16,  32,   0,  40, 2 },
    { -32,  16, -28,  28, 3 },
    { -48, -16, -40,   0, 3 },
    { -32, -32, -28, -28, 3 },
    { -16, -48,   0, -40, 4 },
    {  16, -32,  28, -28, 4 },
};

struct EndDecor { int xo, zo; gen::Random pprandom; };
EndDecor s_e;
enum { E_ORES, E_ORES2, E_ORES3, E_FEATURES };
}

bool endPostProcessPhase(World* w, int xt, int zt, int phase) {
    if (!g_end) return true;
    gen::Random& random = s_e.pprandom;
    if (phase == 0) {
        s_e.xo = xt * 16; s_e.zo = zt * 16;
        const long long seed = g_end->seed();
        random.setSeed(seed);
        long long xScale = random.nextLong() / 2 * 2 + 1;
        long long zScale = random.nextLong() / 2 * 2 + 1;
        random.setSeed((long long)((unsigned long long)xt * (unsigned long long)xScale +
                                   (unsigned long long)zt * (unsigned long long)zScale) ^ seed);
    }
    const int xo = s_e.xo, zo = s_e.zo;
    switch (phase) {

    case E_ORES:  for (int p = 0; p < 3; p++) gen::decorateOres(w, random, xo, zo, p); return false;
    case E_ORES2: for (int p = 3; p < 6; p++) gen::decorateOres(w, random, xo, zo, p); return false;
    case E_ORES3: for (int p = 6; p < gen::ORE_PARTS; p++) gen::decorateOres(w, random, xo, zo, p); return false;
    default: break;
    }

    const int y = gen::genTopSolidBlock(w, xo + 8, zo + 8);
    if (y > s_highestY) s_highestY = y;

    for (int i = 0; i < 8; i++)
        if (xo == SpikeValA[i].iChunkX && zo == SpikeValA[i].iChunkZ)
            spikePlaceWithIndex(w, random, SpikeValA[i].x, s_highestY, SpikeValA[i].z, i, SpikeValA[i].radius);

    if (xo == 0 && zo == 0)
        addGenEntity(EntityTypes::IdEnderDragon, 0, 128, 0, random.nextFloat() * 360);

    if (xo == -16 && zo == -16) endPodiumPlace(w, 0, 128 / 2, 0);
    return true;
}
