
#include "platform/sys.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/levelgen/world_gen.h"
#include "world/level/levelgen/gen_level_source.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/gen_biome.h"
#include "world/level/levelgen/monster_room_feature.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/chunk/chunk_cache.h"
#include "world/level/tile/material.h"
#include "util/prof.h"

#include "world/level/levelgen/hell_gen.h"
#include "world/level/levelgen/end_gen.h"
#include "world/level/levelgen/structure/mine_shaft_feature.h"
#include "world/level/levelgen/structure/village_feature.h"
#include "world/level/levelgen/structure/stronghold_feature.h"
#include "world/level/levelgen/structure/stronghold_pieces.h"
#include "world/level/levelgen/structure/random_scattered_feature.h"
#include "world/level/storage/level_storage.h"
#include "world/level/levelgen/biome_colours.h"
#include <new>

namespace gen { void placePendingPlants(World* w); void dropPendingPlants(); }

static const int XZ_SIZE = WORLD_SIZE_CHUNKS ? WORLD_SIZE_CHUNKS : 54;

static gen::LevelSource* g_src = 0;
static long long g_srcSeed = 0;

namespace {
struct Structures {
    structure::MineShaftFeature* mineShaft;
    structure::VillageFeature* village;
    structure::StrongholdFeature* stronghold;
    structure::RandomScatteredLargeFeature* scattered;
    structure::BiomeSource* biomes;
    structure::Level* level;
    long long seed;
    bool flat;
};
Structures s_st = { 0, 0, 0, 0, 0, 0, 0, false };
SysSema s_stLock = -1;
struct StructGuard {
    StructGuard()  { if (s_stLock >= 0) sysSemaWait(s_stLock); }
    ~StructGuard() { if (s_stLock >= 0) sysSemaSignal(s_stLock); }
};

void structuresFree() {
    StructGuard lock;
    delete s_st.mineShaft; delete s_st.village; delete s_st.stronghold; delete s_st.scattered;
    delete s_st.level; delete s_st.biomes;
    s_st = Structures();
}

void structuresInit(long long seed, bool flat) {
    if (s_st.level && s_st.seed == seed && s_st.flat == flat) return;
    structuresFree();
    if (!flat && !g_src) return;
    if (s_stLock < 0) s_stLock = sysSemaCreate("mcStructures", 1, 1);
    StructGuard lock;
    s_st.seed = seed;
    s_st.flat = flat;
    s_st.biomes = new (std::nothrow) structure::BiomeSource(flat ? 0 : &g_src->biomes(), flat ? LCE_BIOME_PLAINS : -1);
    s_st.level = new (std::nothrow) structure::Level(0, seed, XZ_SIZE, 1);
    if (!s_st.biomes || !s_st.level) return;
    s_st.level->biomes = s_st.biomes;
    s_st.level->flat = flat;
    s_st.village = new (std::nothrow) structure::VillageFeature(0, XZ_SIZE);
    if (!flat) {
        s_st.mineShaft = new (std::nothrow) structure::MineShaftFeature();
        s_st.stronghold = new (std::nothrow) structure::StrongholdFeature();
        s_st.scattered = new (std::nothrow) structure::RandomScatteredLargeFeature();
    }
}

void structuresApply(World* w, int cx, int cz) {
    if (!s_st.level || !LevelStorage::getActiveMapFeatures()) return;
    StructGuard lock;
    s_st.level->w = w;
    if (s_st.mineShaft) s_st.mineShaft->apply(s_st.level, cx, cz);
    if (s_st.village) s_st.village->apply(s_st.level, cx, cz);
    if (s_st.stronghold) s_st.stronghold->apply(s_st.level, cx, cz);
    if (s_st.scattered) s_st.scattered->apply(s_st.level, cx, cz);
}

bool structuresPostProcess(World* w, gen::Random& pprandom, gen::Random* terrainRandom, int xt, int zt) {
    if (!s_st.level || !LevelStorage::getActiveMapFeatures()) return false;
    StructGuard lock;
    s_st.level->w = w;
    bool hasVillage = false;
    if (s_st.mineShaft) s_st.mineShaft->postProcess(s_st.level, &pprandom, xt, zt);
    if (s_st.village) hasVillage = s_st.village->postProcess(s_st.level, &pprandom, xt, zt);
    if (s_st.stronghold) s_st.stronghold->postProcess(s_st.level, &pprandom, xt, zt);
    if (s_st.scattered && terrainRandom) s_st.scattered->postProcess(s_st.level, terrainRandom, xt, zt);
    return hasVillage;
}
}

void worldGenInit(long long seed) {
    if (g_src && g_srcSeed == seed) return;
    worldGenFree();
    g_src = new (std::nothrow) gen::LevelSource(seed, XZ_SIZE);
    g_srcSeed = seed;
    structuresInit(seed, false);
}

void worldGenFree() {
    gen::dropPendingPlants();
    structuresFree();
    delete g_src;
    g_src = 0;
    hellGenFree();
    endGenFree();
}

bool structuresStronghold(int* chunkX, int* chunkZ) {
    if (!s_st.stronghold || !s_st.level || !LevelStorage::getActiveMapFeatures()) return false;
    StructGuard lock;
    return s_st.stronghold->terrainFeaturePosition(s_st.level, chunkX, chunkZ);
}

bool structuresStrongholdEndPortal(int* x, int* z) {
    StructGuard lock;
    if (!structure::StrongholdPieces::hasEndPortalFeature) return false;
    *x = structure::StrongholdPieces::endPortalFeatureX;
    *z = structure::StrongholdPieces::endPortalFeatureZ;
    return true;
}

void flatGenInit(long long seed) {
    if (g_src) worldGenFree();
    structuresInit(seed, true);
}

void chunkGenerateFlatStructures(World* w, int cx, int cz) { structuresApply(w, cx, cz); }

bool flatPostProcessPhase(World* w, int xt, int zt, int ) {
    gen::Random pprandom;
    const long long seed = s_st.seed;
    pprandom.setSeed(seed);
    long long xScale = pprandom.nextLong() / 2 * 2 + 1;
    long long zScale = pprandom.nextLong() / 2 * 2 + 1;
    pprandom.setSeed((long long)((unsigned long long)xt * (unsigned long long)xScale +
                                 (unsigned long long)zt * (unsigned long long)zScale) ^ seed);
    structuresPostProcess(w, pprandom, 0, xt, zt);

    tutorial::applyChunk(w, xt, zt);
    return true;
}

long long worldGenFindSeed(void (*progress)(int)) {
    gen::Random pick((long long)sysTimeUs64());
    return gen::BiomeSource::findSeed(pick, progress);
}

namespace gen {
int genBiomeTopAt(int x, int z) {
    return g_src ? biome(g_src->biomes().getBiome(x, z)).topMaterial : 2;
}
float genBiomeTempAt(int x, int z) {
    return g_src ? biome(g_src->biomes().getBiome(x, z)).temperature : 0.5f;
}
}

void chunkGenerateTerrain(World* w, int cx, int cz) {
    if (!g_src) return;

    static unsigned char* s_blocks = 0;
    if (!s_blocks) s_blocks = new (std::nothrow) unsigned char[16 * 16 * 128];
    if (!s_blocks) return;
    unsigned char biomes[256];
    g_src->getChunk(cx, cz, s_blocks, biomes);

    for (int x = 0; x < 16; x++)
        for (int z = 0; z < 16; z++) {
            blockColumnPut(w, cx * 16 + x, cz * 16 + z, s_blocks + (x << 11 | z << 7));
            worldBiomeSet(w, cx * 16 + x, cz * 16 + z, biomes[x + z * 16]);
        }
    structuresApply(w, cx, cz);
}

namespace {
struct Decor {
    int xt, zt, xo, zo;
    int biome;
    bool hasVillage;
    gen::Random pprandom;
};
Decor s_d;

int s_frozenN = 0;
int s_frozen[4][2];
}

enum {
    P_START, P_LAKES, P_ORES, P_ORES_LAST = P_ORES + gen::ORE_PARTS - 1, P_SOIL, P_TREES, P_PLANTS1, P_PLANTS2, P_LIQUIDS, P_EXTRA, P_DONE
};

static void oreSpan(World* w, gen::Random& r, int xo, int zo, int count, int tile, int size, int y0, int y1) {
    for (int i = 0; i < count; i++) {
        int x = xo + r.nextInt(16);
        int y = r.nextInt(y1 - y0) + y0;
        int z = zo + r.nextInt(16);
        gen::oreFeature(w, r, x, y, z, tile, size);
    }
}

void gen::decorateOres(World* w, gen::Random& r, int xo, int zo, int part) {
    const int GEN_DEPTH = 128;
    switch (part) {
    case 0: oreSpan(w, r, xo, zo, 7, BLOCK_DIRT, 32, 0, GEN_DEPTH); return;
    case 1: oreSpan(w, r, xo, zo, 7, BLOCK_DIRT, 32, 0, GEN_DEPTH); return;
    case 2: oreSpan(w, r, xo, zo, 6, BLOCK_DIRT, 32, 0, GEN_DEPTH); return;
    case 3: oreSpan(w, r, xo, zo, 5, BLOCK_GRAVEL, 32, 0, GEN_DEPTH); return;
    case 4: oreSpan(w, r, xo, zo, 5, BLOCK_GRAVEL, 32, 0, GEN_DEPTH); return;
    case 5: oreSpan(w, r, xo, zo, 20, BLOCK_ORE_COAL, 16, 0, GEN_DEPTH); return;
    default:
        oreSpan(w, r, xo, zo, 20, BLOCK_ORE_IRON, 8, 0, GEN_DEPTH / 2);
        oreSpan(w, r, xo, zo, 2, BLOCK_ORE_GOLD, 8, 0, GEN_DEPTH / 4);
        oreSpan(w, r, xo, zo, 8, BLOCK_ORE_REDSTONE, 7, 0, GEN_DEPTH / 8);
        oreSpan(w, r, xo, zo, 1, BLOCK_ORE_DIAMOND, 7, 0, GEN_DEPTH / 8);
        {
            int x = xo + r.nextInt(16);
            int y = r.nextInt(GEN_DEPTH / 8) + r.nextInt(GEN_DEPTH / 8) + (GEN_DEPTH / 8 - GEN_DEPTH / 8);
            int z = zo + r.nextInt(16);
            gen::oreFeature(w, r, x, y, z, BLOCK_ORE_LAPIS, 6);
        }
        return;
    }
}

static void placeTree(World* w, gen::Random& r, int x, int z) {
    const gen::Biome& b = gen::biome(s_d.biome);
    enum { BASIC, OAK, BIRCH, PINE, SPRUCE, SWAMP, BUSH, MEGA, JUNGLE_OAK } kind = OAK;
    int megaHeight = 0, jungleHeight = 0;
    switch (b.trees) {
    case gen::TREES_FOREST:
        if (r.nextInt(5) == 0) kind = BIRCH;
        else if (r.nextInt(10) == 0) kind = BASIC;
        else kind = OAK;
        break;
    case gen::TREES_TAIGA:
        kind = (r.nextInt(3) == 0) ? PINE : SPRUCE;
        break;
    case gen::TREES_SWAMP:
        kind = SWAMP;
        break;
    case gen::TREES_JUNGLE:
        if (r.nextInt(10) == 0) kind = BASIC;
        else if (r.nextInt(2) == 0) kind = BUSH;
        else if (r.nextInt(3) == 0) { kind = MEGA; megaHeight = 10 + r.nextInt(20); }
        else { kind = JUNGLE_OAK; jungleHeight = 4 + r.nextInt(7); }
        break;
    default:
        kind = (r.nextInt(10) == 0) ? BASIC : OAK;
        break;
    }
    const int y = gen::genHeightmap(w, x, z);
    switch (kind) {
    case BASIC:      treeFancyOak(w, r, x, y, z, true); break;
    case OAK:        gen::treeFeature(w, r, x, y, z, 4, 0, 0, false); break;
    case BIRCH:      gen::birchFeature(w, r, x, y, z); break;
    case PINE:       gen::pineFeature(w, r, x, y, z); break;
    case SPRUCE:     gen::spruceFeature(w, r, x, y, z); break;
    case SWAMP:      gen::swampTreeFeature(w, r, x, y, z); break;
    case BUSH:       gen::groundBushFeature(w, r, x, y, z, 3, 0); break;
    case MEGA:       treeMegaJungle(w, r, x, y, z, megaHeight); break;
    case JUNGLE_OAK: gen::treeFeature(w, r, x, y, z, jungleHeight, 3, 3, true); break;
    }
}

static bool postProcessPhaseImpl(World* w, int xt, int zt, int phase);
bool chunkPostProcessPhase(World* w, int xt, int zt, int phase) {

    int slot = phase;
    if (phase >= P_ORES && phase <= P_ORES_LAST) slot = P_ORES + (phase - P_ORES < 3 ? 0 : phase - P_ORES < 6 ? 1 : 2);
    else if (phase > P_ORES_LAST) slot = phase - (gen::ORE_PARTS - 3);
    ProfScope p(PROF_DP0 + (slot < 10 ? slot : 9));
    return postProcessPhaseImpl(w, xt, zt, phase);
}
static bool postProcessPhaseImpl(World* w, int xt, int zt, int phase) {
    if (!g_src) return true;
    gen::Random& r = s_d.pprandom;
    const gen::Biome& b = gen::biome(phase == P_START ? 0 : s_d.biome);
    const int GEN_DEPTH = 128;
    if (phase >= P_ORES && phase <= P_ORES_LAST) { gen::decorateOres(w, r, s_d.xo, s_d.zo, phase - P_ORES); return false; }
    switch (phase) {
    case P_START: {
        s_d.xt = xt; s_d.zt = zt;
        s_d.xo = xt * 16; s_d.zo = zt * 16;
        s_d.biome = g_src->biomes().getBiome(s_d.xo + 16, s_d.zo + 16);
        const long long seed = g_src->seed();
        r.setSeed(seed);
        long long xScale = r.nextLong() / 2 * 2 + 1;
        long long zScale = r.nextLong() / 2 * 2 + 1;
        r.setSeed((long long)((unsigned long long)xt * (unsigned long long)xScale +
                              (unsigned long long)zt * (unsigned long long)zScale) ^ seed);
        if (s_frozenN < 4) { s_frozen[s_frozenN][0] = xt; s_frozen[s_frozenN][1] = zt; s_frozenN++; }

        s_d.hasVillage = structuresPostProcess(w, r, &g_src->terrainRandom(), xt, zt);
        return false;
    }
    case P_LAKES: {
        if (!s_d.hasVillage && r.nextInt(4) == 0) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::lakeFeature(w, r, x, y, z, BLOCK_CALM_WATER);
        }
        if (!s_d.hasVillage && r.nextInt(8) == 0) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(r.nextInt(GEN_DEPTH - 8) + 8);
            int z = s_d.zo + r.nextInt(16) + 8;
            if (y < gen::LevelSource::SEA_LEVEL || r.nextInt(10) == 0)
                gen::lakeFeature(w, r, x, y, z, BLOCK_CALM_LAVA);
        }
        for (int i = 0; i < 8; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            monsterRoomFeature(w, r, x, y, z);
        }
        return false;
    }
    case P_SOIL:
        for (int i = 0; i < b.sandCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
            gen::sandFeature(w, r, x, gen::genTopSolidBlock(w, x, z), z, 7, BLOCK_SAND);
        }
        for (int i = 0; i < b.clayCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
            gen::clayFeature(w, r, x, gen::genTopSolidBlock(w, x, z), z, 4);
        }

        for (int i = 0; i < b.gravelCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
            gen::sandFeature(w, r, x, gen::genTopSolidBlock(w, x, z), z, 7, BLOCK_SAND);
        }
        return false;
    case P_TREES: {
        int forests = b.treeCount;
        if (r.nextInt(10) == 0) forests += 1;
        for (int i = 0; i < forests; i++) {
            int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
            placeTree(w, r, x, z);
        }
        return false;
    }
    case P_PLANTS1:
        for (int i = 0; i < b.hugeMushrooms; i++) {
            int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
            gen::hugeMushroomFeature(w, r, x, gen::genHeightmap(w, x, z), z);
        }
        for (int i = 0; i < b.flowerCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::flowerFeature(w, r, x, y, z, BLOCK_FLOWER);
            if (r.nextInt(4) == 0) {
                x = s_d.xo + r.nextInt(16) + 8;
                y = r.nextInt(GEN_DEPTH);
                z = s_d.zo + r.nextInt(16) + 8;
                gen::flowerFeature(w, r, x, y, z, BLOCK_ROSE);
            }
        }
        for (int i = 0; i < b.grassCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;

            int type = TG_TALL_GRASS;
            if (b.trees == gen::TREES_JUNGLE && r.nextInt(4) == 0) type = TG_FERN;
            gen::tallGrassFeature(w, r, x, y, z, type);
        }
        return false;
    case P_PLANTS2:
        for (int i = 0; i < b.deadBushCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::deadBushFeature(w, r, x, y, z);
        }
        for (int i = 0; i < b.waterlilyCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            while (y > 0 && gen::genTile(w, x, y - 1, z) == 0) y--;
            gen::waterlilyFeature(w, r, x, y, z);
        }
        for (int i = 0; i < b.mushroomCount; i++) {
            if (r.nextInt(4) == 0) {
                int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
                gen::flowerFeature(w, r, x, gen::genHeightmap(w, x, z), z, BLOCK_MUSHROOM_BROWN);
            }
            if (r.nextInt(8) == 0) {
                int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
                int y = r.nextInt(GEN_DEPTH);
                gen::flowerFeature(w, r, x, y, z, BLOCK_MUSHROOM_RED);
            }
        }
        if (r.nextInt(4) == 0) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::flowerFeature(w, r, x, y, z, BLOCK_MUSHROOM_BROWN);
        }
        if (r.nextInt(8) == 0) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::flowerFeature(w, r, x, y, z, BLOCK_MUSHROOM_RED);
        }
        for (int i = 0; i < b.reedsCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            gen::reedsFeature(w, r, x, y, z);
        }
        for (int i = 0; i < 10; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::reedsFeature(w, r, x, y, z);
        }
        if (r.nextInt(32) == 0) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::pumpkinFeature(w, r, x, y, z);
        }
        for (int i = 0; i < b.cactusCount; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(GEN_DEPTH);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::cactusFeature(w, r, x, y, z);
        }
        return false;
    case P_LIQUIDS: {
        ProfScope prof(PROF_XSPRING);
        for (int i = 0; i < 50; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(r.nextInt(GEN_DEPTH - 8) + 8);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::springFeature(w, r, x, y, z, BLOCK_WATER);
        }
        for (int i = 0; i < 20; i++) {
            int x = s_d.xo + r.nextInt(16) + 8;
            int y = r.nextInt(r.nextInt(r.nextInt(GEN_DEPTH - 16) + 8) + 8);
            int z = s_d.zo + r.nextInt(16) + 8;
            gen::springFeature(w, r, x, y, z, BLOCK_LAVA);
        }
        return false;
    }
    case P_EXTRA:
    default:

        profBegin(PROF_XEXTRA);
        switch (b.extra) {
        case gen::EXTRA_DESERT_WELL:
            if (r.nextInt(1000) == 0) {
                int x = s_d.xo + r.nextInt(16) + 8, z = s_d.zo + r.nextInt(16) + 8;
                desertWellFeature(w, r, x, gen::genHeightmap(w, x, z) + 1, z);
            }
            break;
        case gen::EXTRA_JUNGLE_VINES:
            for (int i = 0; i < 50; i++) {
                int x = s_d.xo + r.nextInt(16) + 8;
                int z = s_d.zo + r.nextInt(16) + 8;
                gen::vinesFeature(w, r, x, GEN_DEPTH / 2, z);
            }
            break;
        case gen::EXTRA_EMERALD: {
            int emeraldCount = 3 + r.nextInt(6);
            for (int d = 0; d < emeraldCount; d++) {
                int x = s_d.xo + r.nextInt(16);
                int y = r.nextInt((GEN_DEPTH / 4) - 4) + 4;
                int z = s_d.zo + r.nextInt(16);
                if (gen::genTile(w, x, y, z) == BLOCK_STONE) gen::genSet(w, x, y, z, BLOCK_ORE_EMERALD);
            }

            for (int d = 0; d < 7; d++) {
                int x = s_d.xo + r.nextInt(16);
                int y = r.nextInt(GEN_DEPTH / 2);
                int z = s_d.zo + r.nextInt(16);
                gen::oreFeature(w, r, x, y, z, BLOCK_MONSTER_EGG, 8);
            }
            break;
        }
        default:
            break;
        }
        profEnd(PROF_XEXTRA);

        tutorial::applyChunk(w, xt, zt);

        return true;
    }
}

void worldGenAfterLight(World* w) {
    gen::placePendingPlants(w);
    for (int i = 0; i < s_frozenN; i++) {
        const int xo = s_frozen[i][0] * 16 + 8, zo = s_frozen[i][1] * 16 + 8;
        for (int x = 0; x < 16; x++)
            for (int z = 0; z < 16; z++) {
                const int wx = xo + x, wz = zo + z;
                if (!worldReady(w, wx, wz)) continue;
                const float temp = gen::biome(worldBiomeAt(w, wx, wz)).temperature;
                const int y = gen::genTopRainBlock(w, wx, wz);
                if (gen::shouldFreeze(w, wx, y - 1, wz, temp)) gen::genSet(w, wx, y - 1, wz, BLOCK_ICE);
                if (gen::shouldSnow(w, wx, y, wz, temp)) gen::genSet(w, wx, y, wz, BLOCK_TOPSNOW);
            }
    }
    s_frozenN = 0;
}

void worldGenerateWindow(World* w) {

    const bool whole = worldFitsInWindow(w);

    int scx = 0, scz = 0;
    if (tutorial::active()) { int x, y, z; tutorial::spawn(&x, &y, &z); scx = x >> 4; scz = z >> 4; }

    const int r = worldLoadRadius(w);
    const int lox = whole ? WORLD_MIN_CHUNK : scx - r;
    const int loz = whole ? WORLD_MIN_CHUNK : scz - r;
    const int side = whole ? g_worldChunks : 2 * r + 1;
    int totalChunks = side * side;
    int doneChunks = 0;
    for (int cz = loz; cz < loz + side; cz++)
        for (int cx = lox; cx < lox + side; cx++) {
            worldGetChunk(w, cx, cz);
            doneChunks++;
            g_terrainProgress = (doneChunks * 50) / totalChunks;
            sysSleepUs(100);
        }
}
