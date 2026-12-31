#include "platform/sys.h"
#include "world/level/mob_spawner.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/local_player.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/entity/mob_category.h"
#include "world/inventory/inventory.h"
#include "world/entity/entity_types.h"
#include "world/entity/animal/animal.h"
#include "world/entity/monster/monster.h"
#include "world/difficulty.h"
#include "world/level/dimension.h"
#include "world/level/levelgen/hell_gen.h"
#include "world/level/levelgen/structure/nether_bridge_feature.h"
#include "world/level/levelgen/structure/random_scattered_feature.h"
#include "world/level/levelgen/Random.h"
#include "world/level/levelgen/biome_colours.h"
#include "world/level/storage/chunk_entities.h"
#include <cmath>

namespace MobSpawner {

struct SpawnEntry { int mobId, weight, minCount, maxCount; };
static const SpawnEntry CREATURE_TABLE[] = {
    { EntityTypes::IdSheep,   12, 4, 4 },
    { EntityTypes::IdPig,     10, 4, 4 },
    { EntityTypes::IdCow,      8, 4, 4 },
    { EntityTypes::IdChicken, 10, 4, 4 },
};
static const int CREATURE_TOTAL_WEIGHT = 30;

static int creatureCountAt(const World* w, int x, int z) {
    switch (worldBiomeAt(w, x, z)) {
    case LCE_BIOME_DESERT: case LCE_BIOME_DESERT_HILLS: case LCE_BIOME_BEACH:
    case LCE_BIOME_EXTREME_HILLS: case LCE_BIOME_EXTREME_HILLS_EDGE:
    case LCE_BIOME_MUSHROOM_ISLAND: case LCE_BIOME_MUSHROOM_ISLAND_SHORE:
        return 0;
    case LCE_BIOME_JUNGLE: case LCE_BIOME_JUNGLE_HILLS:
        return 4;
    default:
        return 3;
    }
}

static const SpawnEntry CHICKEN_ENTRY     = { EntityTypes::IdChicken, 10, 4, 4 };
static const SpawnEntry FOREST_WOLF_ENTRY = { EntityTypes::IdWolf, 5, 4, 4 };
static const SpawnEntry TAIGA_WOLF_ENTRY  = { EntityTypes::IdWolf, 8, 4, 4 };
static const SpawnEntry MOOSHROOM_ENTRY   = { EntityTypes::IdMushroomCow, 8, 4, 8 };
static const SpawnEntry* chickenEntryAt(const World* w, int x, int z) {
    switch (worldBiomeAt(w, x, z)) {
    case LCE_BIOME_DESERT: case LCE_BIOME_DESERT_HILLS: case LCE_BIOME_BEACH:
    case LCE_BIOME_MUSHROOM_ISLAND: case LCE_BIOME_MUSHROOM_ISLAND_SHORE:
        return 0;
    default:
        return &CHICKEN_ENTRY;
    }
}
static const SpawnEntry* wolfEntryAt(const World* w, int x, int z) {
    const int b = worldBiomeAt(w, x, z);
    if (b == LCE_BIOME_FOREST || b == LCE_BIOME_FOREST_HILLS) return &FOREST_WOLF_ENTRY;
    if (b == LCE_BIOME_TAIGA  || b == LCE_BIOME_TAIGA_HILLS)  return &TAIGA_WOLF_ENTRY;
    return 0;
}
static const SpawnEntry* mooshroomEntryAt(const World* w, int x, int z) {
    const int b = worldBiomeAt(w, x, z);
    return (b == LCE_BIOME_MUSHROOM_ISLAND || b == LCE_BIOME_MUSHROOM_ISLAND_SHORE)
        ? &MOOSHROOM_ENTRY : 0;
}

static const SpawnEntry MONSTER_TABLE[] = {
    { EntityTypes::IdSpider,   10, 4, 4 },
    { EntityTypes::IdZombie,   10, 4, 4 },
    { EntityTypes::IdSkeleton, 10, 4, 4 },
    { EntityTypes::IdCreeper,  10, 4, 4 },
    { EntityTypes::IdSlime,    10, 4, 4 },
    { EntityTypes::IdEnderman,  1, 1, 4 },

};
static const int MONSTER_COUNT = (int)(sizeof(MONSTER_TABLE) / sizeof(MONSTER_TABLE[0]));

static const int MONSTER_TOTAL_WEIGHT = 51;

static const SpawnEntry JUNGLE_MONSTER_TABLE[] = {
    { EntityTypes::IdSpider,   10, 4, 4 },
    { EntityTypes::IdZombie,   10, 4, 4 },
    { EntityTypes::IdSkeleton, 10, 4, 4 },
    { EntityTypes::IdCreeper,  10, 4, 4 },
    { EntityTypes::IdSlime,    10, 4, 4 },
    { EntityTypes::IdEnderman,  1, 1, 4 },
    { EntityTypes::IdOcelot,    2, 1, 1 },
};
static const int JUNGLE_MONSTER_COUNT = (int)(sizeof(JUNGLE_MONSTER_TABLE) / sizeof(JUNGLE_MONSTER_TABLE[0]));
static const int JUNGLE_MONSTER_TOTAL_WEIGHT = 53;

static bool isMushroomIsland(const World* w, int x, int z) {
    const int b = worldBiomeAt(w, x, z);
    return b == LCE_BIOME_MUSHROOM_ISLAND || b == LCE_BIOME_MUSHROOM_ISLAND_SHORE;
}
static bool isJungle(const World* w, int x, int z) {
    const int b = worldBiomeAt(w, x, z);
    return b == LCE_BIOME_JUNGLE || b == LCE_BIOME_JUNGLE_HILLS;
}

static const SpawnEntry HELL_MONSTER_TABLE[] = {
    { EntityTypes::IdGhast,          50, 4, 4 },
    { EntityTypes::IdPigZombie,     100, 4, 4 },
    { EntityTypes::IdLavaSlime,       1, 4, 4 },
};
static const int HELL_MONSTER_COUNT = (int)(sizeof(HELL_MONSTER_TABLE) / sizeof(HELL_MONSTER_TABLE[0]));
static const int HELL_MONSTER_TOTAL_WEIGHT = 151;

static const SpawnEntry END_MONSTER_TABLE[] = {
    { EntityTypes::IdEnderman, 10, 4, 4 },
};

static const int MIN_SPAWN_DISTANCE = 24;

static const int MAX_SPAWN_CLUSTER = 4;

static const int SPAWN_ATTEMPTS = 8;

static const SpawnEntry& pickWeighted(const SpawnEntry* table, int n, int totalWeight,
                                      Random& rng) {
    int r = rng.nextInt(totalWeight);
    for (int i = 0; i < n; i++) {
        r -= table[i].weight;
        if (r < 0) return table[i];
    }
    return table[n - 1];
}

static Random s_rng((long)sysTimeUs());

bool isSpawnPositionOk(Level* L, int x, int y, int z) {
    if (y <= 0 || y + 1 >= WORLD_H) return false;
    if (!L->isLoadedAt((float)x, (float)z)) return false;

    if (worldSlotBusy(worldSlot(L->w, x >> 4, z >> 4))) return false;
    if (!L->isTopSolidBlocking(x, y - 1, z)) return false;
    if (L->getTile(x, y - 1, z) == BLOCK_BEDROCK) return false;
    if (L->isSolidBlockingTile(x, y, z)) return false;
    unsigned char here = (unsigned char)L->getTile(x, y, z);
    if (isWaterId(here) || isLavaId(here)) return false;
    return !L->isSolidBlockingTile(x, y + 1, z);
}

static void finalizeMobSettings(Mob* mob, Level* level, float xx, float yy, float zz) {
    const int mt = mob->getEntityTypeId();
    if ((mt == EntityTypes::IdSpider || mt == EntityTypes::IdCaveSpider) && s_rng.nextInt(100) == 0) {
        Mob* skeleton = MobFactory::createMob(EntityTypes::IdSkeleton, level);
        if (!skeleton) return;
        skeleton->moveTo(xx, yy, zz, mob->yRot, 0.0f);
        level->addEntity(skeleton);
        skeleton->ride(mob);
    } else if (mob->getEntityTypeId() == EntityTypes::IdOcelot) {

        if (s_rng.nextInt(7) == 0) {
            for (int kitten = 0; kitten < 2; kitten++) {
                Mob* ozelot = MobFactory::createMob(EntityTypes::IdOcelot, level);
                if (!ozelot) return;
                ozelot->moveTo(xx, yy, zz, mob->yRot, 0.0f);
                ((Animal*)ozelot)->setAge(-20 * 60 * 20);
                level->addEntity(ozelot);
            }
        }
    }
}

typedef const SpawnEntry* (*ListAt)(const World*, int x, int z, int* n, int* total);

static int worldCount(const Level* level, int typeId) {
    int n = 0;
    for (size_t i = 0; i < level->entities.size(); i++) {
        const Entity* e = level->entities[i];
        if (e && !e->removed && e->getEntityTypeId() == typeId) n++;
    }
    const int k = censusKindOf(typeId);
    return n + (k >= 0 ? censusStored(k) : 0);
}

static LocalPlayer* s_turn = 0;
static LocalPlayer* spawnCentre(Level* level) {
    if (s_turn) return s_turn;
    return level->playerCount > 1 ? level->players[s_rng.nextInt(level->playerCount)] : level->players[0];
}

static void spawnPass(Level* level, ListAt listAt, int census, int cap, bool halfRule,
                      int wcensus, int wcap) {
    LocalPlayer* p = spawnCentre(level);
    if (!p) return;
    if (census >= cap || wcensus >= wcap) return;
    float pfy = p->y - p->heightOffset;
    const int pcx = (int)floorf(p->x / 16.0f), pcz = (int)floorf(p->z / 16.0f);
    const int R = 96 / 16;
    for (int attempt = 0; attempt < SPAWN_ATTEMPTS; attempt++) {
        int cx = pcx + s_rng.nextInt(2 * R + 1) - R;
        int cz = pcz + s_rng.nextInt(2 * R + 1) - R;
        if (!level->hasChunksAt(cx * 16, 0, cz * 16, cx * 16 + 15, 0, cz * 16 + 15)) continue;
        int bx = cx * 16 + s_rng.nextInt(16);
        int bz = cz * 16 + s_rng.nextInt(16);
        int n = 0, total = 0;
        const SpawnEntry* list = listAt(level->w, bx, bz, &n, &total);
        if (!list || n <= 0) continue;
        int by = level->getTopSolidBlock(bx, bz);
        if (!MobSpawner::isSpawnPositionOk(level, bx, by, bz)) continue;

        float dx = bx + 0.5f - p->x, dy = by - pfy, dz = bz + 0.5f - p->z;
        if (dx * dx + dy * dy + dz * dz < (float)(MIN_SPAWN_DISTANCE * MIN_SPAWN_DISTANCE)) continue;
        if (level->playerCount > 1 && level->getNearestPlayer(bx + 0.5f, (float)by, bz + 0.5f, (float)MIN_SPAWN_DISTANCE)) continue;

        const SpawnEntry& e = pickWeighted(list, n, total, s_rng);
        if (halfRule && e.mobId != EntityTypes::IdChicken &&
            (level->countInstanceOfType(e.mobId, true) >= cap / 2 ||
             worldCount(level, e.mobId) >= wcap / 2)) continue;
        int cluster = e.minCount + s_rng.nextInt(1 + e.maxCount - e.minCount);
        for (int i = 0; i < cluster; i++) {
            int sx = bx + s_rng.nextInt(6) - s_rng.nextInt(6);
            int sz = bz + s_rng.nextInt(6) - s_rng.nextInt(6);
            int sy = level->getTopSolidBlock(sx, sz);
            if (!MobSpawner::isSpawnPositionOk(level, sx, sy, sz)) continue;
            Mob* m = MobFactory::createMob(e.mobId, level);
            if (!m) continue;
            m->moveTo(sx + 0.5f, (float)sy, sz + 0.5f, s_rng.nextFloat() * 360.0f, 0.0f);

            if (!level->inCensusArea(m) || !m->canSpawn()) { delete m; continue; }
            m->setDespawnProtected();
            level->addEntity(m);
            finalizeMobSettings(m, level, sx + 0.5f, (float)sy, sz + 0.5f);
            m->finalizeMobSpawn();

            ++wcensus;
            if (++census >= cap || wcensus >= wcap) return;
        }
    }
}

static const SpawnEntry* creatureList(const World* w, int x, int z, int* n, int* total) {
    *n = creatureCountAt(w, x, z);
    *total = CREATURE_TOTAL_WEIGHT + (*n == 4 ? CHICKEN_ENTRY.weight : 0);
    return CREATURE_TABLE;
}
static const SpawnEntry* chickenList(const World* w, int x, int z, int* n, int* total) {
    *n = 1; *total = 1; return chickenEntryAt(w, x, z);
}
static const SpawnEntry* wolfList(const World* w, int x, int z, int* n, int* total) {
    *n = 1; *total = 1; return wolfEntryAt(w, x, z);
}
static const SpawnEntry* mooshroomList(const World* w, int x, int z, int* n, int* total) {
    *n = 1; *total = 1; return mooshroomEntryAt(w, x, z);
}

static void spawnCreatures(Level* level) {

    int animals = level->countInstanceOfType(EntityTypes::IdCow, true) +
                  level->countInstanceOfType(EntityTypes::IdSheep, true) +
                  level->countInstanceOfType(EntityTypes::IdPig, true);
    const int worldAnimals = worldCount(level, EntityTypes::IdCow) + worldCount(level, EntityTypes::IdSheep) +
                             worldCount(level, EntityTypes::IdPig);
    spawnPass(level, creatureList, animals, MobCategory::creature.maxPerLevel, true,
              worldAnimals, MobCategory::WORLD_ANIMALS);
    spawnPass(level, chickenList,
              level->countInstanceOfType(EntityTypes::IdChicken, true), MobCategory::MAX_CHICKENS, false,
              worldCount(level, EntityTypes::IdChicken), MobCategory::WORLD_CHICKENS);
    spawnPass(level, wolfList,
              level->countInstanceOfType(EntityTypes::IdWolf, true), MobCategory::MAX_WOLVES, false,
              worldCount(level, EntityTypes::IdWolf), MobCategory::WORLD_WOLVES);
    spawnPass(level, mooshroomList,
              level->countInstanceOfType(EntityTypes::IdMushroomCow, true), MobCategory::MAX_MUSHROOMCOWS, false,
              worldCount(level, EntityTypes::IdMushroomCow), MobCategory::WORLD_MUSHROOMCOWS);
}

static const int SURFACE_PROBE_ODDS = 4;
static const int PROBE_SNAP = 8;

static int probeStandableY(Level* L, int x, int z) {

    if (SURFACE_PROBE_ODDS > 0 && s_rng.nextInt(SURFACE_PROBE_ODDS) == 0) {
        int y = L->getTopSolidBlock(x, z);
        return MobSpawner::isSpawnPositionOk(L, x, y, z) ? y : -1;
    }
    int y0 = s_rng.nextInt(WORLD_H);
    for (int d = 0; d <= PROBE_SNAP; d++) {
        if (MobSpawner::isSpawnPositionOk(L, x, y0 - d, z)) return y0 - d;
        if (d && MobSpawner::isSpawnPositionOk(L, x, y0 + d, z)) return y0 + d;
    }
    return -1;
}

static void spawnMonsters(Level* level) {
    LocalPlayer* p = spawnCentre(level);
    if (!p) return;
    if (level->getDifficulty() == Difficulty::PEACEFUL) return;

    int pcx = (int)floorf(p->x / 16.0f);
    int pcz = (int)floorf(p->z / 16.0f);

    const int R = 96 / 16;

    int mobCount = level->countInstanceOfBaseType(MobCategory::monster.baseType, true);
    if (mobCount >= MobCategory::monster.maxPerLevel) return;

    for (int attempt = 0; attempt < SPAWN_ATTEMPTS; attempt++) {

        int cx = pcx + s_rng.nextInt(2 * R + 1) - R;
        int cz = pcz + s_rng.nextInt(2 * R + 1) - R;

        if (!level->hasChunksAt(cx * 16, 0, cz * 16, cx * 16 + 15, 0, cz * 16 + 15)) continue;

        int xStart = cx * 16 + s_rng.nextInt(16);
        int zStart = cz * 16 + s_rng.nextInt(16);
        int yStart = probeStandableY(level, xStart, zStart);
        if (yStart < 0) continue;

        if (level->isSolidBlockingTile(xStart, yStart, zStart)) continue;
        if (level->getTile(xStart, yStart, zStart) != BLOCK_AIR) continue;

        int clusterSize = 0;
        for (int pack = 0; pack < 3 && clusterSize < MAX_SPAWN_CLUSTER; pack++) {
            int x = xStart, y = yStart, z = zStart;
            const SpawnEntry* type = 0;
            int packMax = 0, packCount = 0;

            for (int tries = 0; tries < 4; tries++) {
                if (type && packCount > packMax) break;

                x += s_rng.nextInt(6) - s_rng.nextInt(6);
                z += s_rng.nextInt(6) - s_rng.nextInt(6);
                if (!MobSpawner::isSpawnPositionOk(level, x, y, z)) continue;

                float xx = x + 0.5f, yy = (float)y, zz = z + 0.5f;
                if (level->getNearestPlayer(xx, yy, zz, (float)MIN_SPAWN_DISTANCE)) continue;

                if (!type) {

                    if (dimIsNatural() && isMushroomIsland(level->w, x, z)) break;

                    static SpawnEntry s_bridge[8];
                    const structure::MobSpawnerData* bl; int bn;
                    static const SpawnEntry WITCH_ENTRY = { EntityTypes::IdWitch, 1, 1, 1 };
                    if (dimIsNether() && hellFortressMobs(x - dimShiftX(DIM_NETHER), y, z, &bl, &bn) && bn > 0 && bn <= 8) {
                        int total = 0;
                        for (int k = 0; k < bn; k++) {
                            s_bridge[k].mobId = bl[k].mobId;       s_bridge[k].weight = bl[k].weight;
                            s_bridge[k].minCount = bl[k].minCount; s_bridge[k].maxCount = bl[k].maxCount;
                            total += bl[k].weight;
                        }
                        type = &pickWeighted(s_bridge, bn, total, s_rng);
                    } else if (dimIsNatural() && structure::insideWitchHut(level->w, x, y, z)) {
                        type = &WITCH_ENTRY;
                    } else {
                        type = dimIsNether()
                            ? &pickWeighted(HELL_MONSTER_TABLE, HELL_MONSTER_COUNT, HELL_MONSTER_TOTAL_WEIGHT, s_rng)
                            : dimIsEnd()
                            ? &pickWeighted(END_MONSTER_TABLE, 1, 10, s_rng)
                            : isJungle(level->w, x, z)
                            ? &pickWeighted(JUNGLE_MONSTER_TABLE, JUNGLE_MONSTER_COUNT, JUNGLE_MONSTER_TOTAL_WEIGHT, s_rng)
                            : &pickWeighted(MONSTER_TABLE, MONSTER_COUNT, MONSTER_TOTAL_WEIGHT, s_rng);
                    }
                    packMax = type->minCount + s_rng.nextInt(1 + type->maxCount - type->minCount);
                }

                if (type->mobId == EntityTypes::IdGhast) {
                    if (level->countInstanceOfType(type->mobId, true) >= 4) continue;
                } else if (type->mobId == EntityTypes::IdEnderman && dimIsEnd()) {

                    int maxEndermen = MobCategory::monster.maxPerLevel;
                    if (level->getDifficulty() == 2)      maxEndermen -= MobCategory::monster.maxPerLevel / 4;
                    else if (level->getDifficulty() <= 1) maxEndermen -= MobCategory::monster.maxPerLevel / 2;
                    if (level->countInstanceOfType(type->mobId, true) >= maxEndermen) continue;
                } else if (level->countInstanceOfType(type->mobId, true) >= MobCategory::monster.maxPerLevel / 2) continue;

                Mob* m = MobFactory::createMob(type->mobId, level);
                if (!m) continue;
                m->moveTo(xx, yy, zz, s_rng.nextFloat() * 360.0f, 0.0f);

                if (!level->inCensusArea(m) || !m->canSpawn()) { delete m; continue; }

                m->checkDespawn();
                if (m->removed) { delete m; continue; }
                m->setDespawnProtected();
                level->addEntity(m);
                finalizeMobSettings(m, level, xx, yy, zz);
                m->finalizeMobSpawn();
                packCount++;

                if (++mobCount >= MobCategory::monster.maxPerLevel) return;

                if (++clusterSize >= m->getMaxSpawnClusterSize()) { clusterSize = MAX_SPAWN_CLUSTER; break; }
            }
        }
    }
}

static const SpawnEntry WATER_TABLE[] = {
    { EntityTypes::IdSquid, 10, 4, 4 },
};
static const int WATER_COUNT = (int)(sizeof(WATER_TABLE) / sizeof(WATER_TABLE[0]));
static const int WATER_TOTAL_WEIGHT = 10;

static bool waterSpawnOk(Level* L, int x, int y, int z) {
    int yo = 0, liquidCount = 0;
    while ((y - yo) >= 0 && yo < 5) {
        unsigned char t = (unsigned char)L->getTile(x, y - yo, z);
        if (isWaterId(t) || isLavaId(t)) liquidCount++;
        yo++;
    }
    bool inEnoughWater = false;
    if (liquidCount == 5) {
        unsigned char a = (unsigned char)L->getTile(x + 5, y, z), b = (unsigned char)L->getTile(x - 5, y, z);
        unsigned char c = (unsigned char)L->getTile(x, y, z + 5), d = (unsigned char)L->getTile(x, y, z - 5);
        if ((isWaterId(a) || isLavaId(a)) && (isWaterId(b) || isLavaId(b)) &&
            (isWaterId(c) || isLavaId(c)) && (isWaterId(d) || isLavaId(d)))
            inEnoughWater = true;
    }
    return inEnoughWater && !L->isSolidBlockingTile(x, y + 1, z);
}

static const int WATER_PROBE_Y0 = 46;
static const int WATER_PROBE_Y1 = 62;

static void spawnWaterCreatures(Level* level) {
    LocalPlayer* p = spawnCentre(level);
    if (!p) return;
    const int pcx = (int)floorf(p->x / 16.0f), pcz = (int)floorf(p->z / 16.0f);
    const int R = 96 / 16;

    int categoryCount = level->countInstanceOfBaseType(MobCategory::water.baseType, true);
    if (categoryCount >= MobCategory::water.maxPerLevel) return;
    int worldSquid = worldCount(level, EntityTypes::IdSquid);
    if (worldSquid >= MobCategory::WORLD_SQUID) return;

    for (int attempt = 0; attempt < SPAWN_ATTEMPTS; attempt++) {
        int cx = pcx + s_rng.nextInt(2 * R + 1) - R;
        int cz = pcz + s_rng.nextInt(2 * R + 1) - R;
        if (!level->hasChunksAt(cx * 16, 0, cz * 16, cx * 16 + 15, 0, cz * 16 + 15)) continue;

        int xStart = cx * 16 + s_rng.nextInt(16);
        int yStart = WATER_PROBE_Y0 + s_rng.nextInt(WATER_PROBE_Y1 - WATER_PROBE_Y0 + 1);
        int zStart = cz * 16 + s_rng.nextInt(16);
        if (level->isSolidBlockingTile(xStart, yStart, zStart)) continue;
        if (!isWaterId((unsigned char)level->getTile(xStart, yStart, zStart))) continue;

        int clusterSize = 0;
        for (int dd = 0; dd < 3; dd++) {
            int x = xStart, y = yStart, z = zStart;
            const int ss = 6;
            const SpawnEntry* type = 0;
            for (int ll = 0; ll < 4; ll++) {
                x += s_rng.nextInt(ss) - s_rng.nextInt(ss);
                z += s_rng.nextInt(ss) - s_rng.nextInt(ss);
                if (!level->hasChunksAt(x, 0, z, x, 0, z)) continue;
                if (!waterSpawnOk(level, x, y, z)) continue;

                float xx = x + 0.5f, yy = (float)y, zz = z + 0.5f;
                if (level->getNearestPlayer(xx, yy, zz, (float)MIN_SPAWN_DISTANCE)) continue;

                if (!type && isMushroomIsland(level->w, x, z)) break;
                if (!type) type = &pickWeighted(WATER_TABLE, WATER_COUNT, WATER_TOTAL_WEIGHT, s_rng);

                Mob* m = MobFactory::createMob(type->mobId, level);
                if (!m) continue;
                m->moveTo(xx, yy, zz, s_rng.nextFloat() * 360.0f, 0.0f);
                if (!level->inCensusArea(m) || !m->canSpawn()) { delete m; continue; }

                m->checkDespawn();
                if (m->removed) { delete m; continue; }
                clusterSize++;
                categoryCount++;
                level->addEntity(m);
                if (categoryCount >= MobCategory::water.maxPerLevel) return;
                if (++worldSquid >= MobCategory::WORLD_SQUID) return;
                if (clusterSize >= MAX_SPAWN_CLUSTER) goto chunkLoop;
            }
        }
        chunkLoop:;
    }
}

static void spawnBats(Level* level) {
    LocalPlayer* p = spawnCentre(level);
    int count = level->countInstanceOfType(EntityTypes::IdBat, true);
    const int pcx = (int)floorf(p->x / 16.0f), pcz = (int)floorf(p->z / 16.0f);
    const int R = 96 / 16;
    for (int attempt = 0; attempt < SPAWN_ATTEMPTS && count < MobCategory::MAX_BATS; attempt++) {
        int x = (pcx + s_rng.nextInt(2 * R + 1) - R) * 16 + s_rng.nextInt(16);
        int z = (pcz + s_rng.nextInt(2 * R + 1) - R) * 16 + s_rng.nextInt(16);
        const int y = 1 + s_rng.nextInt(62);
        if (!level->hasChunksAt(x, 0, z, x, 0, z) || level->getTile(x, y, z) != BLOCK_AIR) continue;
        for (int tries = 0; tries < 12 && count < MobCategory::MAX_BATS; tries++) {
            x += s_rng.nextInt(6) - s_rng.nextInt(6);
            z += s_rng.nextInt(6) - s_rng.nextInt(6);
            if (!level->hasChunksAt(x, 0, z, x, 0, z) || !MobSpawner::isSpawnPositionOk(level, x, y, z)) continue;
            if (level->getNearestPlayer(x + 0.5f, (float)y, z + 0.5f, (float)MIN_SPAWN_DISTANCE)) continue;
            Mob* m = MobFactory::createMob(EntityTypes::IdBat, level);
            if (!m) return;
            m->moveTo(x + 0.5f, (float)y, z + 0.5f, s_rng.nextFloat() * 360.0f, 0.0f);
            if (!level->inCensusArea(m) || !m->canSpawn()) { delete m; continue; }
            m->checkDespawn();
            if (m->removed) { delete m; continue; }
            level->addEntity(m);
            count++;
        }
    }
}

void tick(Level* level, bool spawnEnemies, bool spawnFriendlies, bool spawnWater) {

    if (!level->player) return;
    DimScope dim;
    s_turn = 0;

    if (g_dimSplit) { s_turn = spawnCentre(level); dimensionAt(s_turn->x); }

    if (spawnFriendlies && dimIsNatural()) spawnCreatures(level);
    if (spawnEnemies)                      spawnMonsters(level);
    if (spawnWater && dimIsNatural())      spawnWaterCreatures(level);
    if (spawnFriendlies && dimIsNatural()) spawnBats(level);
}

}
