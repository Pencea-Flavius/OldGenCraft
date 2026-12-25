
#include "world/entity/ai/goals/sit_goal.h"
#include "world/entity/entity_types.h"
#include "world/entity/ai/goals/follow_owner_goal.h"
#include "world/entity/animal/tamable_animal.h"
#include "world/level/storage/chunk_entities.h"
#include "world/level/storage/chunk_storage.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/entity/entity.h"
#include "world/entity/item_entity.h"
#include "world/entity/entity_factory.h"
#include "world/entity/local_player.h"
#include "world/level/tile/entity/tile_entity.h"
#include "world/level/tile/entity/tile_entity_factory.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/music_tile_entity.h"
#include "world/level/tile/entity/dispenser_tile_entity.h"
#include "world/level/tile/entity/piston_piece_entity.h"
#include "world/level/tile/entity/record_player_tile_entity.h"
#include "world/level/tile/entity/brewing_stand_tile_entity.h"
#include "world/level/tile/entity/enchantment_table_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/level/tile/entity/skull_tile_entity.h"
#include "nbt/nbt_io.h"
#include "util/data_io.h"
#include "util/mth.h"
#include <cstdio>
#include <cstring>
#include <string>

extern Level g_level;

static const char* tileEntityName(int type) {
    if (type == TE_SIGN)    return "Sign";
    if (type == TE_CHEST)   return "Chest";
    if (type == TE_FURNACE) return "Furnace";
    if (type == TE_MOB_SPAWNER) return "MobSpawner";
    if (type == TE_SKULL)   return "Skull";
    if (type == TE_MUSIC)   return "Music";
    if (type == TE_TRAP)    return "Trap";
    if (type == TE_PISTON)  return "Piston";
    if (type == TE_RECORD_PLAYER) return "RecordPlayer";
    if (type == TE_BREWING_STAND) return "Cauldron";
    if (type == TE_ENCHANTMENT_TABLE) return "EnchantTable";
    if (type == TE_END_PORTAL) return "Airportal";
    if (type == TE_ENDER_CHEST) return "EnderChest";
    if (type == TE_HOPPER) return "Hopper";
    if (type == TE_DROPPER) return "Dropper";
    if (type == TE_COMPARATOR) return "Comparator";
    if (type == TE_BEACON) return "Beacon";
    return "";
}

static TileEntity* createTileEntityByName(const std::string& id) {
    for (int type = 1; type < TE_TYPE_COUNT; type++)
        if (id == tileEntityName(type)) return TileEntityFactory::createTileEntity(type);
    return NULL;
}

static inline bool inChunk(float x, float z, int cx, int cz) {
    return (Mth::floor(x) >> 4) == cx && (Mth::floor(z) >> 4) == cz;
}

static bool staysInLevel(Entity* e) {
    if (e == (Entity*)g_level.player || e->shouldAlwaysRender() || e->isLevelGlobal()) return true;
    for (Entity* p = e; p; p = p->riding) if (p == (Entity*)g_level.player) return true;
    for (Entity* p = e; p; p = p->rider)  if (p == (Entity*)g_level.player) return true;
    return false;
}

static bool livesIn(Entity* e, int cx, int cz) {
    return !e->removed && inChunk(e->x, e->z, cx, cz) && !staysInLevel(e);
}
static bool teLivesIn(TileEntity* te, int cx, int cz) {
    return te && !te->removed && (te->x >> 4) == cx && (te->z >> 4) == cz;
}

static bool savedUnderRider(Entity* e, int cx, int cz) {
    return e->rider && livesIn(e->rider, cx, cz);
}

static void buildTail(World* w, int cx, int cz, int keep, MemWriter& out) {
    ListTag* ents = new ListTag();
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (!livesIn(e, cx, cz)) continue;
        if (keep < 2 && e->isItemEntity()) continue;
        if (keep < 1 && !e->isHangingEntity()) continue;
        if (savedUnderRider(e, cx, cz)) continue;
        CompoundTag* t = new CompoundTag();
        if (e->save(t)) {
            if (e->riding && livesIn(e->riding, cx, cz)) {
                CompoundTag* m = new CompoundTag();
                if (e->riding->save(m)) t->put("Riding", m);
                else delete m;
            }
            ents->add(t);
        } else delete t;
    }
    if (keep == 2) drops::saveChunk(cx, cz, [](CompoundTag* t, void* l) { ((ListTag*)l)->add(t); }, ents);
    ListTag* tes = new ListTag();
    for (size_t i = 0; i < g_level.tileEntities.size(); i++) {
        TileEntity* te = g_level.tileEntities[i];
        if (!teLivesIn(te, cx, cz) || !te->shouldSave()) continue;
        CompoundTag* t = new CompoundTag();
        if (te->save(t)) {
            t->putString("id", tileEntityName(te->type));
            tes->add(t);
        } else delete t;
    }
    if (ents->size() == 0 && tes->size() == 0) { delete ents; delete tes; return; }
    CompoundTag root;
    root.put("Entities", ents);
    root.put("TileEntities", tes);
    root.putLong("SavedAt", (long long)w->time);
    NbtIo::write(&root, &out);
    root.deleteChildren();
}

static int hookWrite(World* w, int cx, int cz, unsigned char* out, int cap, bool trim) {
    int full = 0;
    for (int keep = 2; keep >= (trim ? 0 : 2); keep--) {
        MemWriter mw;
        buildTail(w, cx, cz, keep, mw);
        if (mw.buf.empty()) return 0;
        if (keep == 2) full = (int)mw.buf.size();
        if ((int)mw.buf.size() <= cap) {
            if (keep < 2)
                printf("chunkEntities: chunk %d,%d tail %d bytes > %d, dropped %s\n", cx, cz,
                       full, cap, keep == 1 ? "items" : "items and mobs");
            memcpy(out, &mw.buf[0], mw.buf.size());
            return (int)mw.buf.size();
        }
    }
    return -full;
}

static bool hookHas(World*, int cx, int cz) {
    if (drops::anyIn(cx, cz)) return true;
    for (size_t i = 0; i < g_level.entities.size(); i++)
        if (livesIn(g_level.entities[i], cx, cz)) return true;
    for (size_t i = 0; i < g_level.tileEntities.size(); i++)
        if (teLivesIn(g_level.tileEntities[i], cx, cz)) return true;
    return false;
}

static const int CENSUS_SIDE = WORLD_SIZE_CHUNKS > 0 ? WORLD_SIZE_CHUNKS : 1;
static unsigned char s_census[CENSUS_KINDS][CENSUS_SIDE * CENSUS_SIDE];
static int s_censusSum[CENSUS_KINDS];

int censusKindOf(int t) {
    switch (t) {
        case EntityTypes::IdCow:         return CENSUS_COW;
        case EntityTypes::IdSheep:       return CENSUS_SHEEP;
        case EntityTypes::IdPig:         return CENSUS_PIG;
        case EntityTypes::IdChicken:     return CENSUS_CHICKEN;
        case EntityTypes::IdWolf:        return CENSUS_WOLF;
        case EntityTypes::IdMushroomCow: return CENSUS_MOOSHROOM;
        case EntityTypes::IdSquid:       return CENSUS_SQUID;
        default:                         return -1;
    }
}
int censusStored(int kind) { return s_censusSum[kind]; }
void censusReset() { memset(s_census, 0, sizeof(s_census)); memset(s_censusSum, 0, sizeof(s_censusSum)); }
int censusBytes() { return (int)sizeof(s_census); }
void censusExport(void* out) { memcpy(out, s_census, sizeof(s_census)); }
void censusImport(const void* in) {
    memcpy(s_census, in, sizeof(s_census));
    for (int k = 0; k < CENSUS_KINDS; k++) {
        int n = 0;
        for (int i = 0; i < CENSUS_SIDE * CENSUS_SIDE; i++) n += s_census[k][i];
        s_censusSum[k] = n;
    }
}

static int censusCell(int cx, int cz) {
    if (WORLD_SIZE_CHUNKS <= 0 || !worldChunkInBounds(cx, cz)) return -1;
    const int x = cx + CENSUS_SIDE / 2, z = cz + CENSUS_SIDE / 2;
    if (x < 0 || z < 0 || x >= CENSUS_SIDE || z >= CENSUS_SIDE) return -1;
    return x * CENSUS_SIDE + z;
}
static void censusSet(int cell, const int* n) {
    for (int k = 0; k < CENSUS_KINDS; k++) {
        const int v = n[k] > 255 ? 255 : n[k];
        s_censusSum[k] += v - s_census[k][cell];
        s_census[k][cell] = (unsigned char)v;
    }
}

static void hookDrop(World*, int cx, int cz) {
    drops::dropChunk(cx, cz);
    int n[CENSUS_KINDS] = {};
    for (size_t i = 0; i < g_level.entities.size(); ) {
        Entity* e = g_level.entities[i];
        if (livesIn(e, cx, cz)) {
            const int k = censusKindOf(e->getEntityTypeId());
            if (k >= 0 && !e->removed) n[k]++;
            g_level.removeEntityNow(e);
        } else {
            i++;
        }
    }
    const int cell = censusCell(cx, cz);
    if (cell >= 0) censusSet(cell, n);
    std::vector<TileEntity*>& tes = g_level.tileEntities;
    for (size_t i = 0; i < tes.size(); ) {

        if (teLivesIn(tes[i], cx, cz)) {
            if (tes[i]->worksUnloaded()) g_level.farTileEntities.push_back(tes[i]);
            else delete tes[i];
            tes[i] = tes.back();
            tes.pop_back();
        } else {
            i++;
        }
    }
}

static void hookLeaving(World*, int cx, int cz) {
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        const int t = e->getEntityTypeId();
        if ((t != EntityTypes::IdWolf && t != EntityTypes::IdOcelot) || !livesIn(e, cx, cz)) continue;
        TamableAnimal* pet = (TamableAnimal*)e;
        if (!pet->isTame() || pet->isSitting() || pet->getSitGoal()->wantsToSit() || pet->riding || pet->rider) continue;
        Mob* owner = pet->getOwner();
        if (!owner) continue;
        const float T = FollowOwnerGoal::TeleportDistance;
        if (pet->distanceToSqr(owner) < T * T) continue;
        FollowOwnerGoal::teleportNearOwner(pet, owner);
    }
}

void chunkEntitiesSpawn(World* w, int cx, int cz, const unsigned char* tail, int len, bool protect) {
    {
        const int cell = censusCell(cx, cz);
        const int zero[CENSUS_KINDS] = {};
        if (cell >= 0) censusSet(cell, zero);
    }
    MemReader mr(tail, len);
    CompoundTag* root = NbtIo::read(&mr);
    if (!root) return;
    long long elapsed = (long long)w->time - root->getLong("SavedAt");
    if (elapsed < 0) elapsed = 0;
    if (root->contains("Entities", Tag::TAG_List)) {
        ListTag* list = root->getList("Entities");
        for (int i = 0; i < list->size(); i++) {
            Tag* et = list->get(i);
            if (!et || et->getId() != Tag::TAG_Compound) continue;
            Entity* e = EntityFactory::loadEntity((CompoundTag*)et, &g_level);
            if (!e) continue;

            Entity* mount = 0;
            if (((CompoundTag*)et)->contains("Riding", Tag::TAG_Compound)) {
                mount = EntityFactory::loadEntity(((CompoundTag*)et)->getCompound("Riding"), &g_level);
                if (mount) g_level.addEntity(mount);
            }
            if (e->isItemEntity()) {

                ItemEntity* it = (ItemEntity*)e;
                long long age = it->age + elapsed;
                if (age >= it->getLifeTime()) { delete e; continue; }
                it->age = (int)age;
            }
            if (protect) e->setDespawnProtected();
            g_level.addEntity(e);
            if (mount) e->ride(mount);
        }
    }
    if (root->contains("TileEntities", Tag::TAG_List)) {
        ListTag* list = root->getList("TileEntities");
        for (int i = 0; i < list->size(); i++) {
            Tag* et = list->get(i);
            if (!et || et->getId() != Tag::TAG_Compound) continue;
            CompoundTag* c = (CompoundTag*)et;
            TileEntity* te = createTileEntityByName(c->getString("id"));
            if (!te) continue;
            te->level = &g_level;
            te->load(c);
            if (!teLivesIn(te, cx, cz)) { delete te; continue; }
            g_level.setTileEntity(te->x, te->y, te->z, te);
        }
    }
    root->deleteChildren();
    delete root;
}

static void hookSpawn(World* w, int cx, int cz, const unsigned char* tail, int len) {
    chunkEntitiesSpawn(w, cx, cz, tail, len, false);
}

void chunkEntitiesInstall() {
    g_chunkEntityHooks.write = hookWrite;
    g_chunkEntityHooks.has   = hookHas;
    g_chunkEntityHooks.drop  = hookDrop;
    g_chunkEntityHooks.leaving = hookLeaving;
    g_chunkEntityHooks.spawn = hookSpawn;
}
