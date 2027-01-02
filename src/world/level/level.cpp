#include "world/level/game_options.h"
#include "world/level/dimension.h"
#include "world/level/level.h"
#include "world/entity/item_entity.h"
#include "util/prof.h"
#include "world/entity/mob.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/material.h"
#include "world/entity/entity.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/entity/entity_types.h"
#include "world/entity/experience_orb.h"
#include "world/entity/boat.h"
#include "world/difficulty.h"
#include "world/entity/mob_category.h"
#include "world/level/tile/entity/tile_entity.h"
#include "client/player/physics.h"
#include "world/level/pathfinder/path_finder.h"
#include "world/level/mob_spawner.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/entity/tile_entity_factory.h"
#include "world/entity/minecart.h"
#include "platform/audio/sound.h"
#include "util/mth.h"
#include <cstring>

Level::Level(World* world) : w(world), player(0), isClientSide(false),
                             spawnX(0), spawnY(64), spawnZ(0),
                             villageSiege(this), caveMood(0.0f) {
    entities.reserve(Entity::ENTITY_POOL_MAX + 16);
    boxes.reserve(64);
    for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) chunkEntityHead[i] = 0;
    for (int i = 0; i < MAX_TILE_CRACKS; i++) tileCracks[i].id = 0;
}

void Level::validateSpawn() { worldValidateSpawn(w, &spawnX, &spawnY, &spawnZ); }

static inline int colOf(float x, float z) {
    return (((int)Mth::floor(z) >> 4) & (WORLD_CHUNKS_Z - 1)) * WORLD_CHUNKS_X
         + (((int)Mth::floor(x) >> 4) & (WORLD_CHUNKS_X - 1));
}

void Level::linkEntity(Entity* e) {
    if (!e || e->inChunk) return;
    int col = colOf(e->x, e->z);
    e->xChunk = col % WORLD_CHUNKS_X;
    e->zChunk = col / WORLD_CHUNKS_X;
    e->yChunk = Mth::floor(e->y) >> 4;
    e->nextInChunk = chunkEntityHead[col];
    chunkEntityHead[col] = e;
    e->inChunk = true;
}

void Level::unlinkEntity(Entity* e) {
    if (!e || !e->inChunk) return;
    int col = e->zChunk * WORLD_CHUNKS_X + e->xChunk;
    Entity** p = &chunkEntityHead[col];
    while (*p && *p != e) p = &(*p)->nextInChunk;
    if (*p) *p = e->nextInChunk;
    e->nextInChunk = 0;
    e->inChunk = false;
}

void Level::relinkIfMoved(Entity* e) {
    if (!e) return;
    int col = colOf(e->x, e->z);
    if (e->inChunk && col == e->zChunk * WORLD_CHUNKS_X + e->xChunk) {
        e->yChunk = Mth::floor(e->y) >> 4;
        return;
    }
    unlinkEntity(e);
    linkEntity(e);
}

static inline void colRange(const AABB& b, int* cx0, int* cx1, int* cz0, int* cz1) {
    *cx0 = ((int)Mth::floor(b.x0 - 2.0f)) >> 4; *cx1 = ((int)Mth::floor(b.x1 + 2.0f)) >> 4;
    *cz0 = ((int)Mth::floor(b.z0 - 2.0f)) >> 4; *cz1 = ((int)Mth::floor(b.z1 + 2.0f)) >> 4;
}

static inline int colIdx(int cx, int cz) {
    return (cz & (WORLD_CHUNKS_Z - 1)) * WORLD_CHUNKS_X + (cx & (WORLD_CHUNKS_X - 1));
}

int Level::getTile(int x, int y, int z) const {
    return worldBlock(w, x, y, z);
}
int Level::getData(int x, int y, int z) const {
    return worldData(w, x, y, z);
}
void Level::setTile(int x, int y, int z, int id) {
    worldSetBlockAndData(w, x, y, z, (unsigned char)id, 0);
}
int Level::getRawBrightness(int x, int y, int z) const {
    return lightRawAt(w, x, y, z);
}
float Level::getBrightness(int x, int y, int z) const {

    return g_gameRamp[getRawBrightness(x, y, z)];
}
bool Level::hasChunksAt(int x0, int y0, int z0, int x1, int y1, int z1) const {

    if (y1 < 0 || y0 >= WORLD_H) return false;
    for (int cz = z0 >> 4; cz <= (z1 >> 4); cz++)
        for (int cx = x0 >> 4; cx <= (x1 >> 4); cx++) {

            if (!worldChunkInBounds(cx, cz)) continue;
            if (!worldChunkSettled(w, cx, cz)) return false;

            if (worldSlotBusy(worldSlot(w, cx, cz))) return false;
        }
    return true;
}

bool Level::isSolidBlockingTile(int x, int y, int z) const {
    return isOpaque((unsigned char)worldBlock(w, x, y, z));
}

bool Level::containsAnyLiquid(const AABB& box) const {
    int x0 = Mth::floor(box.x0), x1 = Mth::floor(box.x1 + 1);
    int y0 = Mth::floor(box.y0), y1 = Mth::floor(box.y1 + 1);
    int z0 = Mth::floor(box.z0), z1 = Mth::floor(box.z1 + 1);
    if (box.x0 < 0) x0--;
    if (box.y0 < 0) y0--;
    if (box.z0 < 0) z0--;
    for (int x = x0; x < x1; x++)
        for (int y = y0; y < y1; y++)
            for (int z = z0; z < z1; z++) {
                unsigned char id = (unsigned char)worldBlock(w, x, y, z);
                if (isWaterId(id) || isLavaId(id)) return true;
            }
    return false;
}

bool Level::containsLiquid(const AABB& box, const Material& material) const {
    int x0 = Mth::floor(box.x0), x1 = Mth::floor(box.x1 + 1);
    int y0 = Mth::floor(box.y0), y1 = Mth::floor(box.y1 + 1);
    int z0 = Mth::floor(box.z0), z1 = Mth::floor(box.z1 + 1);
    for (int x = x0; x < x1; x++)
        for (int y = y0; y < y1; y++)
            for (int z = z0; z < z1; z++) {
                unsigned char id = (unsigned char)worldBlock(w, x, y, z);
                if (&materialOf(id) != &material) continue;
                int data = worldData(w, x, y, z);
                float yh1 = (float)(y + 1);
                if (data < 8) yh1 = y + 1 - data / 8.0f;
                if (yh1 >= box.y0) return true;
            }
    return false;
}

bool Level::containsFireTile(const AABB& box) const {
    int x0 = Mth::floor(box.x0), x1 = Mth::floor(box.x1 + 1);
    int y0 = Mth::floor(box.y0), y1 = Mth::floor(box.y1 + 1);
    int z0 = Mth::floor(box.z0), z1 = Mth::floor(box.z1 + 1);
    for (int x = x0; x < x1; x++)
        for (int y = y0; y < y1; y++)
            for (int z = z0; z < z1; z++) {
                unsigned char id = (unsigned char)worldBlock(w, x, y, z);
                if (id == BLOCK_FIRE || isLavaId(id)) return true;
            }
    return false;
}

void Level::handleFallOn(int x, int y, int z, Entity* e, float dist) const {
    int t = getTile(x, y, z);
    if (t > 0) Tile::tiles[t]->fallOn(w, x, y, z, e, dist);
}

bool Level::isSolidTile(int x, int y, int z) const {
    return materialOf((unsigned char)worldBlock(w, x, y, z)).isSolid();
}

std::vector<AABB>& Level::getCubes(Entity* except, const AABB& box) {
    std::vector<AABB>& out = boxes;
    out.clear();
    int x0 = Mth::floor(box.x0), x1 = Mth::floor(box.x1);
    int y0 = Mth::floor(box.y0), y1 = Mth::floor(box.y1);
    int z0 = Mth::floor(box.z0), z1 = Mth::floor(box.z1);

#if WORLD_SIZE_CHUNKS
    const WorldBox in = worldBoxAt(x0);
#endif
    for (int x = x0; x <= x1; x++)
        for (int z = z0; z <= z1; z++) {
#if WORLD_SIZE_CHUNKS
            const bool outside = x < in.x0 || x >= in.x1 || z < in.z0 || z >= in.z1;
#else
            const bool outside = false;
#endif
            const bool loaded = !outside && worldReady(w, x, z);
            for (int y = y0 - 1; y <= y1; y++) {
                if (outside || y < 0) {
                    AABB a((float)x, (float)y, (float)z, (float)(x + 1), (float)(y + 1), (float)(z + 1));
                    if (a.intersects(box)) out.push_back(a);
                    continue;
                }
                if (!loaded) continue;

                if (except && worldBlock(w, x, y, z) == BLOCK_WATERLILY && except->getEntityTypeId() == EntityTypes::IdBoat) continue;
                BlockAABB b[TILE_MAX_BOXES];
                int n = getBlockAABBs(w, x, y, z, b);
                for (int i = 0; i < n; i++) {
                    AABB a(b[i].x0, b[i].y0, b[i].z0, b[i].x1, b[i].y1, b[i].z1);
                    if (a.intersects(box)) out.push_back(a);
                }
            }
        }

    const bool against = except && (except->getEntityTypeId() == EntityTypes::IdMinecart ||
                                     except->getEntityTypeId() == EntityTypes::IdBoat);
    if (except && (against || Boat::liveCount > 0)) {
        static EntityList near;
        const float r = 0.25f;
        getEntities(except, box.grow(r, r, r), near);
        for (int i = 0; i < playerCount; i++) if (players[i] != except && players[i]->riding != except) near.push_back(players[i]);
        for (size_t i = 0; i < near.size(); i++) {
            const AABB* c = near[i]->getCollideBox();
            if (c && c->intersects(box)) out.push_back(*c);
            if (near[i]->isItemEntity()) continue;
            c = except->getCollideAgainstBox(near[i]);
            if (c && c->intersects(box)) out.push_back(*c);
        }
    }
    return out;
}

enum { FILTER_ANY = -0x7fffffff };
static int gather(Entity* const* heads, const AABB& box, const Entity* except,
                  int wantType, int wantClass, EntityList& out);

void Level::getEntities(Entity* except, const AABB& box, EntityList& out) const {
    gather(chunkEntityHead, box, except, FILTER_ANY, FILTER_ANY, out);
}
int Level::getEntitiesOfType(int entityType, const AABB& box, EntityList& out) const {
    return gather(chunkEntityHead, box, 0, entityType, FILTER_ANY, out);
}
int Level::getEntitiesOfClass(int baseType, const AABB& box, EntityList& out) const {
    return gather(chunkEntityHead, box, 0, FILTER_ANY, baseType, out);
}

static int gather(Entity* const* heads, const AABB& box, const Entity* except,
                  int wantType, int wantClass, EntityList& out) {
    out.clear();
    int cx0, cx1, cz0, cz1;
    colRange(box, &cx0, &cx1, &cz0, &cz1);
    for (int cz = cz0; cz <= cz1; cz++)
        for (int cx = cx0; cx <= cx1; cx++)
            for (Entity* e = heads[colIdx(cx, cz)]; e; e = e->nextInChunk) {
                if (e == except || e->removed) continue;
                if (wantType  != FILTER_ANY && e->getEntityTypeId()     != wantType)  continue;
                if (wantClass != FILTER_ANY && e->getCreatureBaseType() != wantClass) continue;
                if (!e->bb.intersects(box)) continue;
                out.push_back(e);

                if (wantType == FILTER_ANY && wantClass == FILTER_ANY) {
                    const std::vector<Entity*>* subs = e->getSubEntities();
                    if (subs)
                        for (size_t j = 0; j < subs->size(); j++) {
                            Entity* sub = (*subs)[j];
                            if (sub != except && sub->bb.intersects(box)) out.push_back(sub);
                        }
                }
            }
    return (int)out.size();
}

Entity* Level::getClosestEntityOfClass(int entityType, const AABB& box, Entity* source) const {
    static EntityList found;
    gather(chunkEntityHead, box, source, entityType == ANY_MOB ? FILTER_ANY : entityType, FILTER_ANY, found);

    for (int i = 0; i < playerCount && entityType == ANY_MOB; i++)
        if ((Entity*)players[i] != source && !players[i]->removed && players[i]->bb.intersects(box))
            found.push_back(players[i]);
    Entity* closest = 0;
    float closestDistSqr = 3.4028235e38f;
    for (size_t i = 0; i < found.size(); i++) {
        Entity* e = found[i];
        if (entityType == ANY_MOB && !e->isMob()) continue;
        float distSqr = source->distanceToSqr(e);
        if (distSqr > closestDistSqr) continue;
        closest = e;
        closestDistSqr = distSqr;
    }
    return closest;
}

bool Level::isUnobstructed(const AABB& box) const {

    int cx0, cx1, cz0, cz1;
    colRange(box, &cx0, &cx1, &cz0, &cz1);
    for (int cz = cz0; cz <= cz1; cz++)
        for (int cx = cx0; cx <= cx1; cx++)
            for (Entity* e = chunkEntityHead[colIdx(cx, cz)]; e; e = e->nextInChunk)
                if (!e->removed && e->blocksBuilding && e->bb.intersects(box)) return false;

    for (int i = 0; i < playerCount; i++)
        if (!players[i]->removed && players[i]->bb.intersects(box)) return false;
    return true;
}

#if MAX_LOCAL_PLAYERS > 1
PlayerStateBase* PlayerStateBase::first = 0;
void playerBytesSwap(void* a, void* b, unsigned n) {
    unsigned char *p = (unsigned char*)a, *q = (unsigned char*)b;
    for (unsigned char tmp[256]; n;) {
        const unsigned k = n < sizeof tmp ? n : sizeof tmp;
        memcpy(tmp, p, k); memcpy(p, q, k); memcpy(q, tmp, k);
        p += k; q += k; n -= k;
    }
}
int currentPlayerSlot() { return g_level.currentPlayerIdx(); }
extern bool g_worldBuilt;
void Level::setCurrentPlayer(int slot) {
    const int was = currentPlayerIdx();
    if (slot == was) return;
    if (!slot != !was) {
        for (PlayerStateBase* s = PlayerStateBase::first; s; s = s->next) s->look();
        for (PlayerStateBase* s = PlayerStateBase::first; s; s = s->next) s->swap();
    }
    player = players[slot];

    if (g_dimSplit && g_worldBuilt) dimensionLook(dimAtX((int)player->x));
}
void Level::forgetPlayerState() {
    for (PlayerStateBase* s = PlayerStateBase::first; s; s = s->next) s->forget();
}
#endif

const char* Level::currentPlayerName() const {
    static char guest[24];
    const char* name = g_netHost ? netNameOf(player) : "";
    if (!*name) return currentPlayerIdx() ? "Player2" : "Player";
    snprintf(guest, sizeof guest, "@%s", name);
    return guest;
}

bool Level::isDay() const { return g_skyDarken < 4; }

LocalPlayer* Level::getNearestPlayer(Entity* from, float maxDist) const {
    LocalPlayer* best = 0;
    float bestD = 0;
    for (int i = 0; i < playerCount; i++) {
        if (!players[i]->isAlive()) continue;
        const float d = from->distanceToSqr((Entity*)players[i]);
        if (maxDist >= 0.0f && d > maxDist * maxDist) continue;
        if (!best || d < bestD) { best = players[i]; bestD = d; }
    }
    return best;
}

static float attackableDist(LocalPlayer* player, Entity* from, float maxDist) {
    if (!player->isAlive()) return -1;
    if (player->inventory->isCreative()) return -1;
    float visibleDist = maxDist;
    if (player->isSneaking()) visibleDist *= .8f;
    if (player->invisible) {
        int count = 0;
        for (int i = 0; i < Player::NUM_ARMOR; i++) if (player->getArmor(i)) count++;
        float cover = (float)count / (float)Player::NUM_ARMOR;
        if (cover < .1f) cover = .1f;
        visibleDist *= (.7f * cover);
    }
    float dist = from->distanceToSqr((Entity*)player);

    if ((visibleDist < 0 || dist < visibleDist * visibleDist) && !player->hasInvisiblePrivilege()) return dist;
    return -1;
}

LocalPlayer* Level::getNearestAttackablePlayer(Entity* from, float maxDist) const {
    LocalPlayer* best = 0;
    float bestD = 0;
    for (int i = 0; i < playerCount; i++) {
        const float d = attackableDist(players[i], from, maxDist);
        if (d >= 0 && (!best || d < bestD)) { best = players[i]; bestD = d; }
    }
    return best;
}

static PathFinder s_pathFinder;

static const long PATH_RETRY_TICKS = 20;
static struct { int id; long until; } s_pathHold[32];
static bool pathHeld(const Level* l, Entity* e) {
    const int i = e->entityId & 31;

    const long left = s_pathHold[i].until - l->w->time;
    return s_pathHold[i].id == e->entityId && left > 0 && left <= PATH_RETRY_TICKS;
}
bool Level::pathOnHold(Entity* e) const { return pathHeld(this, e); }

static const int PATH_TICK_STEPS = 256, PATH_WAIT_TICKS = 10;
static long s_pathTick = -1;
static int  s_pathSteps = 0;
static bool pathBusy(const Level* l, Entity* e) {
    if (s_pathTick != l->w->time || s_pathSteps < PATH_TICK_STEPS) return false;
    if (e->isMob() && (((Mob*)e)->path.isEmpty() || ((Mob*)e)->path.isDone())) {
        s_pathHold[e->entityId & 31].id = e->entityId;
        s_pathHold[e->entityId & 31].until = l->w->time + PATH_WAIT_TICKS;
    }
    return true;
}
static bool pathNote(const Level* l, Entity* e, bool found) {
    if (s_pathTick != l->w->time) { s_pathTick = l->w->time; s_pathSteps = 0; }
    s_pathSteps += s_pathFinder.lastSteps;
    if (!s_pathFinder.lastReached) {
        const int i = e->entityId & 31;
        s_pathHold[i].id = e->entityId;
        s_pathHold[i].until = l->w->time + PATH_RETRY_TICKS;
    }
    return found;
}

bool Level::findPath(Path* path, Entity* from, Entity* to, float maxDist, bool openDoors, bool avoidWater) {
    if (from && (pathHeld(this, from) || pathBusy(this, from))) { if (path) path->destroy(); return false; }
    s_pathFinder.setLevel(this);
    s_pathFinder.avoidWater = avoidWater;
    s_pathFinder.passDoors = openDoors;
    const bool found = s_pathFinder.findPath(path, from, to, maxDist);
    return from ? pathNote(this, from, found) : found;
}
bool Level::findPath(Path* path, Entity* from, int x, int y, int z, float maxDist, bool openDoors, bool avoidWater) {
    if (from && pathHeld(this, from)) { if (path) path->destroy(); return false; }
    s_pathFinder.setLevel(this);
    s_pathFinder.avoidWater = avoidWater;
    s_pathFinder.passDoors = openDoors;
    const bool found = s_pathFinder.findPath(path, from, x, y, z, maxDist);
    return from ? pathNote(this, from, found) : found;
}

bool Level::canTickAt(float x, float z) const {
    const int xc = Mth::floor(x), zc = Mth::floor(z), r = 16;
    return hasChunksAt(xc - r, 0, zc - r, xc + r, 0, zc + r);
}

bool Level::isLoadedAt(float x, float z) const {
    return worldChunkSettled(w, Mth::floor(x) >> 4, Mth::floor(z) >> 4);
}

static bool spawnerBorn(Entity* e) { return e->isMob() && ((Mob*)e)->fromSpawner; }

static const float CENSUS_HALF = 64.0f;
bool Level::inCensusArea(const Entity* e) const {
    if (!playerCount) return true;
    for (int i = 0; i < playerCount; i++) {
        const float dx = e->x - players[i]->x, dz = e->z - players[i]->z;
        if (dx > -CENSUS_HALF && dx < CENSUS_HALF && dz > -CENSUS_HALF && dz < CENSUS_HALF) return true;
    }
    return false;
}

int Level::countInstanceOfBaseType(int baseType, bool excludeSpawner) const {
    int n = 0;
    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (e && !e->removed && e->isMob() && e->getCreatureBaseType() == baseType &&
            !(excludeSpawner && spawnerBorn(e)) && inCensusArea(e)) n++;
    }
    return n;
}

int Level::countInstanceOfType(int entityType, bool excludeSpawner) const {
    int n = 0;
    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (e && !e->removed && e->getEntityTypeId() == entityType &&
            !(excludeSpawner && spawnerBorn(e)) && inCensusArea(e)) n++;
    }
    return n;
}

int Level::countSpawnerMobs() const {
    int n = 0;
    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (e && !e->removed && spawnerBorn(e) && inCensusArea(e)) n++;
    }
    return n;
}

bool Level::canCreateMore(int mobType, SpawnAttempt how, int* why) const {
    if (why) *why = MobCap::OK;

    const bool egg = (how == SPAWN_EGG);
    const int  base = MobCategory::baseTypeOf(mobType);

    if (how == SPAWN_SPAWNER && base != 0) {
        if (base == EntityTypes::BaseEnemy && g_difficulty == Difficulty::PEACEFUL) {
            if (why) *why = MobCap::PEACEFUL;
            return false;
        }
        if (countSpawnerMobs() >= MobCategory::MAX_SPAWNER_MOBS) {
            if (why) *why = MobCap::TOO_MANY_SPAWNED;
            return false;
        }
        return canCreateMore(mobType, SPAWN_EGG, why);
    }

    if (mobType == EntityTypes::IdSnowMan || mobType == EntityTypes::IdVillagerGolem) {
        const int max = mobType == EntityTypes::IdSnowMan ? MobCategory::MAX_SNOWMEN
                                                          : MobCategory::MAX_IRONGOLEM;
        return countInstanceOfType(mobType) < max;
    }

    if (mobType == EntityTypes::IdVillager) {
        int max = egg ? MobCategory::MAX_VILLAGERS_EGG : MobCategory::MAX_VILLAGERS_BREED;
        if (countInstanceOfType(EntityTypes::IdVillager) >= max) {
            if (why) *why = MobCap::TOO_MANY_VILLAGERS;
            return false;
        }
        return true;
    }

    if (base == EntityTypes::BaseEnemy) {
        if (g_difficulty == Difficulty::PEACEFUL) {
            if (why) *why = MobCap::PEACEFUL;
            return false;
        }

        int max = egg ? MobCategory::MAX_MONSTERS_EGG : MobCategory::monster.maxPerLevel;
        if (countInstanceOfBaseType(EntityTypes::BaseEnemy) >= max) {
            if (why) *why = MobCap::TOO_MANY_ENEMIES;
            return false;
        }
        return true;
    }

    if (base == EntityTypes::BaseCreature) {

        if (mobType == EntityTypes::IdChicken) {
            int max = egg ? MobCategory::MAX_CHICKENS_EGG : MobCategory::MAX_CHICKENS_BREED;
            if (countInstanceOfType(EntityTypes::IdChicken) >= max) {
                if (why) *why = MobCap::TOO_MANY_CHICKENS;
                return false;
            }
        }

        if (mobType == EntityTypes::IdMushroomCow) {
            int max = egg ? MobCategory::MAX_MUSHROOMCOWS_EGG : MobCategory::MAX_MUSHROOMCOWS_BREED;
            if (countInstanceOfType(EntityTypes::IdMushroomCow) >= max) {
                if (why) *why = MobCap::TOO_MANY_MOOSHROOMS;
                return false;
            }
        }
        int max = egg ? MobCategory::MAX_ANIMALS_EGG : MobCategory::MAX_ANIMALS_BREED;
        if (countInstanceOfBaseType(EntityTypes::BaseCreature) >= max) {
            if (why) *why = MobCap::TOO_MANY_ANIMALS;
            return false;
        }
        return true;
    }

    if (base == EntityTypes::BaseWolf) {
        int max = egg ? MobCategory::MAX_WOLVES_EGG : MobCategory::MAX_WOLVES_BREED;
        if (countInstanceOfType(EntityTypes::IdWolf) >= max) {
            if (why) *why = MobCap::TOO_MANY_WOLVES;
            return false;
        }
        return true;
    }

    if (base == EntityTypes::BaseWaterCreature) {
        int max = egg ? MobCategory::MAX_SQUIDS_EGG : MobCategory::water.maxPerLevel;
        if (countInstanceOfType(EntityTypes::IdSquid) >= max) {
            if (why) *why = MobCap::TOO_MANY_SQUID;
            return false;
        }
        return true;
    }

    if (base == EntityTypes::BaseAmbient) {
        if (countInstanceOfType(EntityTypes::IdBat) >= (egg ? MobCategory::MAX_BATS_EGG : MobCategory::MAX_BATS)) {
            if (why) *why = MobCap::TOO_MANY_BATS;
            return false;
        }
        return true;
    }

    return true;
}

Entity* Level::getNearestPlayer(float px, float py, float pz, float maxDist) const {
    const LocalPlayer* player = nearestPlayer(px, py, pz);
    if (!player || player->removed) return 0;
    float dx = player->x - px, dy = player->y - py, dz = player->z - pz;
    if (dx * dx + dy * dy + dz * dz <= maxDist * maxDist) return (Entity*)player;
    return 0;
}

Entity* Level::getEntity(int id) const {
    if (id == 0) return 0;
    for (int i = 0; i < playerCount; i++) if (players[i]->entityId == id) return (Entity*)players[i];
    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (e && !e->removed && e->entityId == id) return e;
    }
    return 0;
}

int Level::getDifficulty() const { return g_netClient ? netDifficulty() : g_difficulty; }

int Level::getTopSolidBlock(int x, int z) const {
    if (!worldReady(w, x, z)) return WORLD_H;
    return w->heightmap[worldColumn(w, x, z)];
}

void Level::addEntity(Entity* e) {
    if (g_netClient) { if (g_netQuiet) e->removed = true; addMirror(e); return; }
    if (e->getEntityTypeId() == EntityTypes::IdItemEntity && drops::take((ItemEntity*)e)) return;

    if (e->isLevelGlobal()) {
        const int type = e->getEntityTypeId();
        for (size_t i = 0; i < entities.size(); i++) {
            Entity* o = entities[i];
            if (o->removed || o->getEntityTypeId() != type) continue;
            const float dx = o->x - e->x, dy = o->y - e->y, dz = o->z - e->z;
            if (type == EntityTypes::IdEnderDragon || dx * dx + dy * dy + dz * dz < 1.0f) {
                delete e;
                return;
            }
        }
    }

    if (e->getEntityTypeId() == EntityTypes::IdExperienceOrb) {
        int live = 0; Entity* oldest = 0;
        for (size_t i = 0; i < entities.size(); i++) {
            Entity* o = entities[i];
            if (o->removed || o->getEntityTypeId() != EntityTypes::IdExperienceOrb) continue;
            if (!oldest) oldest = o;
            live++;
        }
        if (live >= ExperienceOrb::MAX_ORBS && oldest) oldest->remove();
    }
    entities.push_back(e);
    linkEntity(e);
}

static const int SPAWN_INTERVAL = 2;

void Level::tickEntities() {

    DimScope dim;

    const bool naturalSpawn = gameRule(RULE_MOB_SPAWNING) && !g_netClient;
    static int s_spawnTimer = 0;
    if (++s_spawnTimer >= SPAWN_INTERVAL) { s_spawnTimer = 0; if (naturalSpawn) MobSpawner::tick(this, true, false); }

    if ((w->time % 40) == 0 && naturalSpawn) MobSpawner::tick(this, false, true, true);
    if (!g_netClient) Mob::tickExtraWandering(this);

    for (size_t i = 0; i < entities.size(); i++) {
        Entity* e = entities[i];
        if (g_netClient) { netEntityTick(e); if (!e->removed) relinkIfMoved(e); continue; }

        if (!e->removed && (e->shouldAlwaysRender() || e->isLevelGlobal() || canTickAt(e->x, e->z))) {

#if PROF
            const unsigned int profT0 = profNow();
#endif
            dimensionAt(e->x);
            if (e->riding) e->rideTick(); else e->tick();
#if PROF
            profEntityAdd(e->getEntityTypeId(), profNow() - profT0);
#endif

            relinkIfMoved(e);
        } else if (!e->removed && e->rider && e->rider->isPlayer()) {
            e->positionRider(false);
        } else if (!e->removed && e->isMob()) {

            ((Mob*)e)->noActionTime++;
            ((Mob*)e)->checkDespawn();
        }
    }
    Minecart::soundTick();

    for (size_t i = 0; i < entities.size(); ) {
        if (entities[i]->removed) {

            Entity* dead = entities[i];
            if (dead->rider)  { dead->positionRider(true); dead->rider->riding = 0; dead->rider = 0; }
            if (dead->riding) { dead->riding->rider = 0; dead->riding = 0; }
            unlinkEntity(entities[i]);
            delete entities[i];
            entities[i] = entities.back();
            entities.pop_back();
        } else {
            i++;
        }
    }
    drops::settle();
}

void Level::removeEntityNow(Entity* e) {
    for (size_t i = 0; i < entities.size(); i++) {
        if (entities[i] != e) continue;
        if (e->rider)  { e->rider->riding = 0; e->rider = 0; }
        if (e->riding) { e->riding->rider = 0; e->riding = 0; }
        unlinkEntity(e);
        delete e;
        entities[i] = entities.back();
        entities.pop_back();
        return;
    }
}

void Level::removeAllEntities() {
    drops::clear();

    for (size_t i = 0; i < entities.size(); i++) { entities[i]->rider = 0; entities[i]->riding = 0; }
    for (size_t i = 0; i < entities.size(); i++) delete entities[i];
    entities.clear();
    for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) chunkEntityHead[i] = 0;
    for (int i = 0; i < MAX_TILE_CRACKS; i++) tileCracks[i].id = 0;
}

void Level::destroyTileProgress(int id, int x, int y, int z, int progress) {
    TileCrack* slot = 0;
    for (int i = 0; i < MAX_TILE_CRACKS; i++) {
        if (tileCracks[i].id == id) { slot = &tileCracks[i]; break; }
        if (!slot && tileCracks[i].id == 0) slot = &tileCracks[i];
    }
    if (progress < 0 || progress > 9) {
        if (slot && slot->id == id) slot->id = 0;
        return;
    }
    if (!slot) return;
    slot->id = id; slot->x = x; slot->y = y; slot->z = z; slot->progress = progress;
}

TileEntity* Level::findTileEntity(int x, int y, int z) {
    for (size_t i = 0; i < tileEntities.size(); i++) {
        TileEntity* te = tileEntities[i];
        if (te && !te->removed && te->x == x && te->y == y && te->z == z) return te;
    }
    return 0;
}

TileEntity* Level::getTileEntity(int x, int y, int z) {
    if (TileEntity* found = findTileEntity(x, y, z)) return found;
    int id = getTile(x, y, z);
    if (id <= 0 || !Tile::isEntityTile[id]) return 0;
    TileEntity* made = TileEntityFactory::createTileEntity(Tile::tiles[id]->getTileEntityType());
    if (!made) return 0;
    setTileEntity(x, y, z, made);

    return findTileEntity(x, y, z);
}

void Level::setTileEntity(int x, int y, int z, TileEntity* te) {

    if (!te) return;
    removeTileEntity(x, y, z);

    if (findTileEntity(x, y, z)) { delete te; return; }
    te->setLevelAndPos(this, x, y, z);
    tileEntities.push_back(te);
}

void Level::removeTileEntity(int x, int y, int z) {
    for (size_t i = 0; i < tileEntities.size(); ) {
        TileEntity* te = tileEntities[i];
        if (te && te->x == x && te->y == y && te->z == z) {
            te->setRemoved();
            if (!te->isRemoved()) { i++; continue; }
            if (te == tickingTileEntity) { i++; continue; }
            delete te;
            tileEntities[i] = tileEntities.back();
            tileEntities.pop_back();
        } else {
            i++;
        }
    }
}

void Level::removeAllTileEntities() {
    for (size_t i = 0; i < tileEntities.size(); i++) delete tileEntities[i];
    tileEntities.clear();
    for (size_t i = 0; i < farTileEntities.size(); i++) delete farTileEntities[i];
    farTileEntities.clear();
}

void Level::tickTileEntities() {
    DimScope dim;
    for (size_t i = 0; i < farTileEntities.size(); ) {
        TileEntity* te = farTileEntities[i];
        if (!isLoadedAt((float)te->x, (float)te->z)) { dimensionAt((float)te->x); te->tick(); i++; continue; }
        delete te;
        farTileEntities[i] = farTileEntities.back();
        farTileEntities.pop_back();
    }
    for (size_t i = 0; i < tileEntities.size(); ) {
        TileEntity* te = tileEntities[i];

        if (te && !te->removed && isLoadedAt((float)te->x, (float)te->z)) {
            tickingTileEntity = te;
            dimensionAt((float)te->x);
            te->tick();
            tickingTileEntity = 0;

            if (i >= tileEntities.size() || tileEntities[i] != te) {
                size_t j = 0;
                while (j < tileEntities.size() && tileEntities[j] != te) j++;
                if (j == tileEntities.size()) continue;
                if (te->removed) { delete te; tileEntities[j] = tileEntities.back(); tileEntities.pop_back(); }
                continue;
            }
        }
        if (te && te->removed) {
            delete te;
            tileEntities[i] = tileEntities.back();
            tileEntities.pop_back();
        } else {
            i++;
        }
    }
}

#include "world/level/tile/entity/furnace_tile_entity.h"
bool g_furnaceNoDrop = false;
void furnaceSetLitBlock(Level* level, int x, int y, int z, bool lit) {
    if (!level || !level->w) return;
    unsigned char id = (unsigned char)level->getTile(x, y, z);
    if (id != BLOCK_FURNACE && id != BLOCK_FURNACE_LIT) return;
    unsigned char data = (unsigned char)level->getData(x, y, z);

    TileEntity* te = level->getTileEntity(x, y, z);
    FurnaceTileEntity* fte = (te && te->type == TE_FURNACE) ? (FurnaceTileEntity*)te : 0;
    if (fte) fte->keepOnRemove = true;
    g_furnaceNoDrop = true;
    worldSetBlockAndData(level->w, x, y, z, lit ? BLOCK_FURNACE_LIT : BLOCK_FURNACE, data);
    g_furnaceNoDrop = false;
    worldSetData(level->w, x, y, z, data);
    if (fte) fte->keepOnRemove = false;
    worldRebuildAroundNow(level->w, x, y, z);
}

bool Level::isInWater(Entity* e, const AABB& box) const {
    int x0 = Mth::floor(box.x0), x1 = Mth::floor(box.x1 + 1);
    int y0 = Mth::floor(box.y0), y1 = Mth::floor(box.y1 + 1);
    int z0 = Mth::floor(box.z0), z1 = Mth::floor(box.z1 + 1);
    if (!hasChunksAt(x0, y0, z0, x1, y1, z1)) return false;
    bool ok = false;
    float cx = 0, cy = 0, cz = 0;
    for (int x = x0; x < x1; x++)
        for (int y = y0; y < y1; y++)
            for (int z = z0; z < z1; z++) {
                unsigned char id = worldBlock(w, x, y, z);
                if (!isWaterId(id)) continue;

                float yt0 = y + 1 - liquidTileHeight(worldData(w, x, y, z));
                if (!((float)y1 >= yt0)) continue;
                ok = true;
                float fx, fy, fz;
                liquidFlow(w, x, y, z, id, &fx, &fy, &fz);
                cx += fx * 0.5f; cy += fy * 0.5f; cz += fz * 0.5f;
            }

    float len = Mth::sqrt(cx * cx + cy * cy + cz * cz);
    if (len > 0.0f && e) {
        float p = 0.014f / len;
        e->xd += cx * p; e->yd += cy * p; e->zd += cz * p;
    }
    return ok;
}

bool Level::isInLava(const AABB& box) const {
    int x0 = Mth::floor(box.x0), x1 = Mth::floor(box.x1 + 1);
    int y0 = Mth::floor(box.y0), y1 = Mth::floor(box.y1 + 1);
    int z0 = Mth::floor(box.z0), z1 = Mth::floor(box.z1 + 1);
    for (int x = x0; x < x1; x++)
        for (int y = y0; y < y1; y++)
            for (int z = z0; z < z1; z++)
                if (isLavaId(worldBlock(w, x, y, z))) return true;
    return false;
}

void Level::playSound(float x, float y, float z, const char* name, float volume, float pitch,
                      float clipDist) const {

    if (g_netHost && name) netSound(x, y, z, name, volume, pitch);
    const LocalPlayer* player = g_netHost ? players[0] : nearestPlayer(x, y, z);
    if (!name || !player) return;
    float dx = x - player->x, dy = y - player->y, dz = z - player->z;
    float d2 = dx * dx + dy * dy + dz * dz;

    if (clipDist != 16.0f) d2 *= (16.0f / clipDist) * (16.0f / clipDist);

    if (strncmp(name, "mob.ghast.", 10) == 0) d2 *= (16.0f / 30.0f) * (16.0f / 30.0f);
    float v = soundAttenuate(d2, volume);
    if (v > 0.0f) soundPlay(name, v, pitch);
}

void Level::tickCaveMood() {
    if (!player) return;

    const int   kExtent    = 8;
    const float kTickDelay = 6000.0f;
    const float kPosOffset = 2.0f;

    int bx = Mth::floor(player->x) + (rand() % (2 * kExtent + 1)) - kExtent;
    int by = Mth::floor(player->y) + (rand() % (2 * kExtent + 1)) - kExtent;
    int bz = Mth::floor(player->z) + (rand() % (2 * kExtent + 1)) - kExtent;

    if (!hasChunksAt(bx, by, bz, bx, by, bz)) return;

    int sky = lightSkyGet(w, bx, by, bz);
    if (sky > 0) caveMood -= (sky / 15.0f) * 0.001f;
    else         caveMood -= (lightBlockGet(w, bx, by, bz) - 1) / kTickDelay;

    if (caveMood < 1.0f) {
        if (caveMood < 0.0f) caveMood = 0.0f;
        return;
    }
    caveMood = 0.0f;

    float dx = (bx + 0.5f) - player->x;
    float dy = (by + 0.5f) - player->y;
    float dz = (bz + 0.5f) - player->z;
    float d  = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d < 0.0001f) return;
    float off = d + kPosOffset;
    playSound(player->x + dx / d * off, player->y + dy / d * off, player->z + dz / d * off,
              "ambient.cave", 1.0f, 1.0f);
}

void Level::playSound(Entity* e, const char* name, float volume, float pitch) const {
    if (!e) return;
    playSound(e->x, e->y - e->heightOffset, e->z, name, volume, pitch);
}

void Level::playStepSound(Entity* e, int x, int y, int z, int tileId) const {
    int soundTile = tileId & 0xFF;
    if (getTile(x, y + 1, z) == BLOCK_TOPSNOW) {
        soundTile = BLOCK_TOPSNOW;
    } else if (isLiquidId((unsigned char)soundTile)) {
        return;
    }
    const SoundType& s = g_tileSounds[Tile::tiles[soundTile]->soundType];
    if (!s.stepSound) return;

    playSound(e, s.stepSound, s.volume * 0.15f, s.pitch);
}

void Level::playLandSound(Entity* e, int , int , int , int tileId) const {
    const SoundType& s = g_tileSounds[Tile::tiles[tileId & 0xFF]->soundType];
    if (!s.stepSound) return;
    playSound(e, s.stepSound, s.volume * 0.5f, s.pitch * 0.75f);
}

#include "world/entity/ai/village/villages.h"

Villages* Level::getVillages() {
    Villages* v = savedDataStorage.getTyped<Villages>(Villages::VILLAGE_FILE_ID);
    if (!v) {
        v = new Villages(Villages::VILLAGE_FILE_ID);
        savedDataStorage.adopt(Villages::VILLAGE_FILE_ID, v);
    }
    return v;
}

void Level::tickVillages() {
    DimScope dim(0.0f);
    if (g_dimension != DIM_OVERWORLD) return;
    getVillages()->tick();
    villageSiege.tick();
}
