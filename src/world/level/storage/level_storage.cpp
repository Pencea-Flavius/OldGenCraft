#include "platform/fs.h"
#include "world/level/storage/chunk_entities.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/weather.h"
#include <unistd.h>
#include <sys/stat.h>
#include "util/prof.h"
#include "util/endian.h"
#include "world/level/storage/level_storage.h"
#include "world/inventory/player_ender_chest_container.h"
#include "platform/power.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/storage/region_file.h"
#include "world/level/storage/chunk_storage.h"
#include "world/level/chunk/chunk_cache.h"
#include "world/level/levelgen/world_gen.h"
#include "world/level/dimension.h"

#include "world/level/world.h"
#include "util/mth.h"
#include "world/level/level.h"
#include "world/entity/entity.h"
#include "world/entity/entity_factory.h"
#include "world/level/tile/entity/tile_entity.h"
#include "world/level/tile/entity/sign_tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/inventory/inventory.h"
#include "world/item/item_instance.h"
#include "client/player/player_state.h"
extern bool g_dimHopRespawn;

#include "nbt/nbt_io.h"

#include <cstdio>

#define STORAGE_LOG 0
#if STORAGE_LOG
#define LOGI printf
#else
#define LOGI(...) ((void)0)
#endif
#include <cstring>
#if defined(PLATFORM_GC)
#include "platform/gc/gc.h"
extern bool g_quitAfterSave;
#include <zlib.h>
#endif
#include <strings.h>
#include <string>

static const int STORAGE_VERSION = 3;

static std::string join(const char* dir, const char* name) {
    std::string s = dir; s += "/"; s += name; return s;
}

static char s_activeDir[320] = "";
static char s_activeName[64] = "World";
static long long s_activeSeed = 0;
static int  s_activeGameType = 1;
static int  s_activeWorldType = WORLD_TYPE_OLD;

extern bool g_saveShowProgress;
#if defined(PLATFORM_GC) || defined(PLATFORM_PC)

static bool s_saveIncomplete = false;
bool saveWasIncomplete() { return s_saveIncomplete; }
#endif
static void saveChunks(World* w, bool onlyDirty) {

#if defined(PLATFORM_3DS)
    if (!onlyDirty) chunkStorageMany(true);
#endif
    for (int i = 0; i < w->slotN * w->slotN; i++) {
        LevelChunk* c = &w->slots[i];
        if (!c->resident) continue;

        if (worldSlotBusy(c)) continue;
        if (onlyDirty && !chunkStorageNeedsWrite(w, c)) continue;
        if (!chunkStorageSave(w, c->x, c->z)) {

            LOGI("LevelStorage: chunk write failed, dropping meshes\n");
            for (int k = 0; k < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; k++) {
                chunkFreeMesh(&w->chunks[k]);
                for (int si = 0; si < N_SECTIONS; si++) w->chunks[k].sec[si].dirty = true;
            }
            const bool ok = chunkStorageSave(w, c->x, c->z);
#if defined(PLATFORM_GC)
            if (!ok) s_saveIncomplete = true;
#endif
            (void)ok;
        }
        if (g_saveShowProgress) g_terrainProgress = (i + 1) * 100 / (w->slotN * w->slotN);
    }
#if defined(PLATFORM_3DS)
    if (!onlyDirty) chunkStorageMany(false);
#endif
}

static int s_loadProgBase = 0;
static void loadChunks(World* w, int cxCentre, int czCentre) {

    const int R = worldLoadRadius(w);
    int done = 0, total = worldFitsInWindow(w) ? w->slotN * w->slotN : (2 * R + 1) * (2 * R + 1);
    const int base = s_loadProgBase;
    s_loadProgBase = 0;

    if (worldFitsInWindow(w)) {
        for (int cz = WORLD_MIN_CHUNK; cz < WORLD_MAX_CHUNK; cz++)
            for (int cx = WORLD_MIN_CHUNK; cx < WORLD_MAX_CHUNK; cx++) {
                worldGetChunk(w, cx, cz);
                g_terrainProgress = base + (++done) * (60 - base) / total;
            }
        return;
    }
    for (int dz = -R; dz <= R; dz++)
        for (int dx = -R; dx <= R; dx++) {
            worldGetChunk(w, cxCentre + dx, czCentre + dz);
            g_terrainProgress = base + (++done) * (60 - base) / total;
        }
}

int g_autosave = 18000;

bool g_saveShowProgress = true;

static bool fileExists(const std::string& path) {
    FILE* f = fopen(path.c_str(), "rb");
    if (f) { fclose(f); return true; }
    return false;
}

static CompoundTag* readDatFile(const char* absDir, const char* name, int hdr,
                                const char* magic = "ENT") {
    std::string base = join(absDir, name);
    for (int attempt = 0; attempt < 2; attempt++) {
        FILE* f = fopen(attempt ? (base + "_old").c_str() : base.c_str(), "rb");
        if (!f) continue;
        CompoundTag* tag = NULL;
        fseek(f, 0, SEEK_END);
        long fsize = ftell(f);
        fseek(f, 0, SEEK_SET);
        unsigned char head[12];
        int size = 0;
        if (fsize > hdr && (int)fread(head, 1, hdr, f) == hdr) {
            getLE(size, head + hdr - 4);
            int version = 0;
            getLE(version, head + hdr - 8);
            bool headerOk = (hdr == 12) ? memcmp(head, magic, 3) == 0 : version >= 2;
            if (headerOk && size > 0 && size <= fsize - hdr) {
                unsigned char* buf = (unsigned char*)malloc(size);
                if (buf && (int)fread(buf, 1, size, f) == size) {
                    MemReader mr(buf, size);
                    tag = NbtIo::read(&mr);
                    if (tag && mr.failed()) { tag->deleteChildren(); delete tag; tag = NULL; }
                }
                free(buf);
            }
        }
        fclose(f);
        if (tag) return tag;
    }
    return NULL;
}

#if defined(PLATFORM_PC)
static bool s_journal = false;
#endif

static bool writeDatFile(const char* absDir, const char* name,
                         const unsigned char* head, int hdr, const MemWriter& mw) {
    PowerHold hold;
    std::string dat = join(absDir, name);
    std::string tmp = dat + "_new";
    std::string old = dat + "_old";
    FILE* f = fopen(tmp.c_str(), "wb");
    if (!f) return false;
    int size = (int)mw.buf.size();
    bool ok = (int)fwrite(head, 1, hdr, f) == hdr;
    if (ok && size > 0) ok = (int)fwrite(&mw.buf[0], 1, size, f) == size;
#if defined(PLATFORM_PC)

    if (!s_journal && (fflush(f) != 0 || fsync(fileno(f)) != 0)) ok = false;
#endif
    if (fclose(f) != 0) ok = false;
    if (!ok) { remove(tmp.c_str()); return false; }
    remove(old.c_str());
    if (fileExists(dat)) fsRename(dat.c_str(), old.c_str());
    return fsRename(tmp.c_str(), dat.c_str()) == 0;
}

static CompoundTag* buildPlayerTag(World* w) {
    (void)w;
    CompoundTag* p = new CompoundTag();

    float px = g_level.player->x, py = g_level.player->bb.y0 + PLAYER_EYE, pz = g_level.player->z;
    if (!(px == px) || !(py == py) || !(pz == pz) || py < 0.0f) {
        int fx, fz, feetY; worldFindSpawn(w, &fx, &fz, &feetY);
        px = fx + 0.5f; py = feetY + PLAYER_EYE; pz = fz + 0.5f;
    }

    int dim = g_dimension;

    if (g_dimHopRespawn) {
        LocalPlayer* lp = g_level.player;
        bool bed = lp->hasRespawnPosition();
        px = (bed ? lp->respawnX : g_level.spawnX) + 0.5f;
        py = (bed ? lp->respawnY : g_level.spawnY) + 1.0f + PLAYER_EYE;
        pz = (bed ? lp->respawnZ : g_level.spawnZ) + 0.5f;
        dim = DIM_OVERWORLD;
    }
    p->put("Pos",      floatList(px, py, pz));
    p->put("Motion",   floatList(0.0f, 0.0f, 0.0f));
    p->put("Rotation", floatList(g_level.player->yRot, g_level.player->xRot));
    p->putInt("Dimension", dim);
    p->putShort("Health", (short)g_level.player->health);
    g_level.player->foodData.addAdditonalSaveData(p);
    p->putFloat("XpP",     g_level.player->experienceProgress);
    p->putInt("XpLevel",   g_level.player->experienceLevel);
    p->putInt("XpTotal",   g_level.player->totalExperience);
    p->putInt("GamePrivileges", (int)g_level.player->m_uiGamePrivileges);

    p->putBoolean("Sleeping", g_level.player->sleeping);
    p->putShort("SleepTimer", g_level.player->sleepCounter);
    p->putInt("BedPositionX", g_level.player->bedX);
    p->putInt("BedPositionY", g_level.player->bedY);
    p->putInt("BedPositionZ", g_level.player->bedZ);

    p->putInt("SpawnX", g_level.player->respawnX);
    p->putInt("SpawnY", g_level.player->respawnY);
    p->putInt("SpawnZ", g_level.player->respawnZ);

    ListTag* inv = new ListTag();
    {

        const int LINKS = 9;
        for (int i = 0; i < LINKS; i++) {
            int link = (i < Inventory::HOTBAR) ? g_level.player->inventory->linkedSlots[i].inventorySlot : -1;
            CompoundTag* slot = new CompoundTag();
            slot->putByte("Slot", (char)i);
            slot->putShort("id", 255);
            slot->putByte("Count", (char)255);
            slot->putShort("Damage", (short)(link < 0 ? -1 : link - Inventory::HOTBAR + LINKS));
            inv->add(slot);
        }
        for (int s = 0; s < Inventory::SURVIVAL_SLOTS; s++) {
            ItemInstance* it = g_level.player->inventory->gridItem(s);
            if (!it || it->isNull()) continue;
            CompoundTag* slot = new CompoundTag();
            slot->putByte("Slot", (char)(s + LINKS));
            it->save(slot);
            inv->add(slot);
        }
    }
    p->put("Inventory", inv);

    {
        ListTag* ar = new ListTag();
        for (int i = 0; i < Player::NUM_ARMOR; i++) {
            ItemInstance& it = g_level.player->armor[i];
            CompoundTag* slot = new CompoundTag();
            it.save(slot);
            ar->add(slot);
        }
        p->put("Armor", ar);
    }

    p->put("EnderItems", g_level.player->getEnderChestInventory()->createTag());
    p->putBoolean("seenCredits", g_level.player->seenCredits);
    return p;
}

static bool saveLevelDat(World* w, const char* absDir, long long seed, int gameType, const char* levelName,
                         bool newPlayer) {
    CompoundTag root;
    root.putLong("RandomSeed", seed);
    root.putInt("GameType", gameType);

    root.putInt("SpawnX", g_level.spawnX);
    root.putInt("SpawnY", g_level.spawnY);
    root.putInt("SpawnZ", g_level.spawnZ);

    root.putBoolean("hasStronghold", g_level.hasStronghold);
    root.putInt("StrongholdX", g_level.xStronghold);
    root.putInt("StrongholdY", g_level.yStronghold);
    root.putInt("StrongholdZ", g_level.zStronghold);
    root.putBoolean("hasStrongholdEndPortal", g_level.hasStrongholdEndPortal);
    root.putInt("StrongholdEndPortalX", g_level.xStrongholdEndPortal);
    root.putInt("StrongholdEndPortalZ", g_level.zStrongholdEndPortal);
    root.putLong("Time", (long long)w->dayTime);

    root.putLong("GameTime", (long long)w->time);

    root.putInt("rainTime", w->rainTime);
    root.putBoolean("raining", w->raining);
    root.putInt("thunderTime", w->thunderTime);
    root.putBoolean("thundering", w->thundering);
    root.putLong("SizeOnDisk", 0);
    root.putLong("LastPlayed", 0);
    root.putString("LevelName", levelName ? levelName : "World");
    root.putInt("StorageVersion", STORAGE_VERSION);

    root.putInt("HellScale", HELL_SCALE);
    root.putInt("Platform", 2);
    CompoundTag* player = buildPlayerTag(w);

    if (newPlayer) player->putBoolean("NewPlayer", true);
    root.putCompound("Player", player);

    MemWriter mw;
    NbtIo::write(&root, &mw);
    root.deleteChildren();

    unsigned char head[8];
    int version = STORAGE_VERSION, size = (int)mw.buf.size();
    putLE(head, version);
    putLE(head + 4, size);
    return writeDatFile(absDir, "level.dat", head, 8, mw);
}

struct SavedSlot { ItemInstance item; bool used; };
static SavedSlot g_loadedStorage[Inventory::SURVIVAL_SLOTS];
static int       g_loadedLinks[Inventory::HOTBAR];

static bool      g_loadedPlayerPos = false;
static bool      g_loadedPlayerData = false;

static int       s_loadedDimension = DIM_OVERWORLD;
static bool      s_movedFromNether = false;

static void clearLoadedHotbar() {
    for (int i = 0; i < Inventory::HOTBAR; i++) g_loadedLinks[i] = -1;
    for (int i = 0; i < Inventory::SURVIVAL_SLOTS; i++) g_loadedStorage[i].used = false;
    g_loadedPlayerPos = false;
    g_loadedPlayerData = false;
    s_loadedDimension = DIM_OVERWORLD;
    s_movedFromNether = false;
}

static void loadLevelDat(World* w, const char* absDir, long long* outSeed, int* outGameType) {
    CompoundTag* tag = readDatFile(absDir, "level.dat", 8);
    if (tag) {
        if (outSeed)     *outSeed = tag->getLong("RandomSeed");
        if (outGameType) *outGameType = tag->getInt("GameType");
        w->dayTime = (long)tag->getLong("Time");
        w->time = (long)tag->getLong("GameTime");
        w->rainTime = tag->getInt("rainTime");
        w->raining = tag->getBoolean("raining");
        w->thunderTime = tag->getInt("thunderTime");
        w->thundering = tag->getBoolean("thundering");
        weatherPrepare(w);

        if (tag->contains("SpawnY")) {
            g_level.setSpawnPos(tag->getInt("SpawnX"),
                                tag->getInt("SpawnY"),
                                tag->getInt("SpawnZ"));
        }

        g_level.hasStronghold = tag->getBoolean("hasStronghold");
        g_level.xStronghold = g_level.hasStronghold ? tag->getInt("StrongholdX") : 0;
        g_level.yStronghold = g_level.hasStronghold ? tag->getInt("StrongholdY") : 0;
        g_level.zStronghold = g_level.hasStronghold ? tag->getInt("StrongholdZ") : 0;
        g_level.hasStrongholdEndPortal = tag->getBoolean("hasStrongholdEndPortal");
        g_level.xStrongholdEndPortal = g_level.hasStrongholdEndPortal ? tag->getInt("StrongholdEndPortalX") : 0;
        g_level.zStrongholdEndPortal = g_level.hasStrongholdEndPortal ? tag->getInt("StrongholdEndPortalZ") : 0;
        CompoundTag* p = tag->getCompound("Player");
        if (p) {
            g_loadedPlayerData = !p->getBoolean("NewPlayer");
            ListTag* pos = p->getList("Pos");
            ListTag* rot = p->getList("Rotation");
            if (pos->size() >= 3) {
                float px = pos->getFloat(0), py = pos->getFloat(1), pz = pos->getFloat(2);

                if (px == px && py == py && pz == pz && py >= 0.0f) {
                    g_level.player->x = px; g_level.player->y = py; g_level.player->z = pz;
                    g_loadedPlayerPos = true;
                }
            }
            if (rot->size() >= 2) { g_level.player->yRot = rot->getFloat(0); g_level.player->xRot = rot->getFloat(1); }
            {
                const int d = p->getInt("Dimension");
                s_loadedDimension = (d == DIM_NETHER || d == DIM_END) ? d : DIM_OVERWORLD;
            }
            if (p->contains("Health")) g_level.player->health = p->getShort("Health");

            g_level.player->experienceProgress = p->getFloat("XpP");
            g_level.player->experienceLevel    = p->getInt("XpLevel");
            g_level.player->totalExperience    = p->getInt("XpTotal");
            g_level.player->m_uiGamePrivileges = (unsigned int)p->getInt("GamePrivileges");

            g_level.player->foodData = FoodData();
            g_level.player->foodData.readAdditionalSaveData(p);

            if (p->getBoolean("Sleeping")) {
                g_level.player->sleeping = true;
                g_level.player->sleepCounter = p->getShort("SleepTimer");
                g_level.player->bedX = p->getInt("BedPositionX");
                g_level.player->bedY = p->getInt("BedPositionY");
                g_level.player->bedZ = p->getInt("BedPositionZ");
            }

            if (p->contains("SpawnY"))
                g_level.player->setRespawnPosition(p->getInt("SpawnX"),
                                                   p->getInt("SpawnY"),
                                                   p->getInt("SpawnZ"));

            g_level.player->getEnderChestInventory()->setItemsByTag(p->getList("EnderItems"));
            g_level.player->seenCredits = p->getBoolean("seenCredits");
            ListTag* inv = p->getList("Inventory");

            const int LINKS = 9;
            for (int i = 0; i < inv->size(); i++) {
                Tag* st = inv->get(i);
                if (!st || st->getId() != Tag::TAG_Compound) continue;
                CompoundTag* slot = (CompoundTag*)st;
                int si = (unsigned char)slot->getByte("Slot");
                short id  = slot->getShort("id");
                int   cnt = (unsigned char)slot->getByte("Count");
                if (si < LINKS) {
                    if (id == 255 && cnt == 255 && si < Inventory::HOTBAR) {
                        int link = (short)slot->getShort("Damage");
                        g_loadedLinks[si] = (link < 0) ? -1 : link - LINKS;
                    }
                    continue;
                }
                si -= LINKS;
                if (si < 0 || si >= Inventory::SURVIVAL_SLOTS) continue;
                g_loadedStorage[si].item = ItemInstance::fromTag(slot);
                g_loadedStorage[si].used = true;
            }

            if (p->contains("Armor")) {
                ListTag* ar = p->getList("Armor");
                int na = ar->size(); if (na > Player::NUM_ARMOR) na = Player::NUM_ARMOR;
                for (int i = 0; i < na; i++) {
                    Tag* st = ar->get(i);
                    if (!st || st->getId() != Tag::TAG_Compound) continue;
                    CompoundTag* slot = (CompoundTag*)st;
                    g_level.player->armor[i] = ItemInstance::fromTag(slot);
                }
            }
        }
        tag->deleteChildren();
        delete tag;
    }
}

extern int g_lowMemHeap;

static std::string dataFileName(const char* id) { return std::string("data/") + id + ".dat"; }

namespace LevelStorage {

CompoundTag* readDataFile(const char* absDir, const char* id) {
    return readDatFile(absDir, dataFileName(id).c_str(), 12, "DAT");
}

bool writeDataFile(const char* absDir, const char* id, CompoundTag* root) {
    MemWriter mw;
    NbtIo::write(root, &mw);
    unsigned char head[12];
    int version = 1, numBytes = (int)mw.buf.size();
    memcpy(head, "DAT\0", 4);
    putLE(head + 4, version);
    putLE(head + 8, numBytes);
    return writeDatFile(absDir, dataFileName(id).c_str(), head, 12, mw);
}

bool dataFileExists(const char* absDir, const char* id) {
    std::string base = join(absDir, dataFileName(id).c_str());
    return fileExists(base) || fileExists(base + "_old");
}

void deleteDataFile(const char* absDir, const char* id) {
    std::string base = join(absDir, dataFileName(id).c_str());
    remove(base.c_str());
    remove((base + "_old").c_str());
    remove((base + "_new").c_str());
}

bool readRawFile(const char* absDir, const char* name, void* out, int size) {
    std::string base = join(absDir, name);
    for (int attempt = 0; attempt < 2; attempt++) {
        FILE* f = fopen(attempt ? (base + "_old").c_str() : base.c_str(), "rb");
        if (!f) continue;
        unsigned char head[12];
        int len = 0;
        bool ok = fread(head, 1, 12, f) == 12 && memcmp(head, "RAW", 3) == 0;
        if (ok) { getLE(len, head + 8); ok = len == size; }
#if defined(PLATFORM_GC)
        if (ok) {
            fseek(f, 0, SEEK_END);
            const long packed = ftell(f) - 12;
            fseek(f, 12, SEEK_SET);
            unsigned char* z = packed > 0 && packed <= (long)compressBound(size) ? (unsigned char*)malloc(packed) : 0;
            uLongf got = size;
            ok = z && (long)fread(z, 1, packed, f) == packed && uncompress((Bytef*)out, &got, z, packed) == Z_OK && got == (uLongf)size;
            free(z);
        }
#else
        if (ok) ok = (int)fread(out, 1, size, f) == size;
#endif
        fclose(f);
        if (ok) return true;
    }
    return false;
}

bool writeRawFile(const char* absDir, const char* name, const void* data, int size) {
    MemWriter mw;
#if defined(PLATFORM_GC)
    uLongf packed = compressBound(size);
    mw.buf.resize(packed);
    if (compress2(&mw.buf[0], &packed, (const Bytef*)data, size, 1) != Z_OK) return false;
    mw.buf.resize(packed);
#else
    mw.buf.assign((const unsigned char*)data, (const unsigned char*)data + size);
#endif
    unsigned char head[12];
    int version = 1;
    memcpy(head, "RAW\0", 4);
    putLE(head + 4, version);
    putLE(head + 8, size);
    return writeDatFile(absDir, name, head, 12, mw);
}

bool hasSave(const char* absDir) {
    return chunkStorageHasSave(absDir);
}

static const char* kGenWritesFile = "genwrites.dat";

static void saveGenWrites(const char* dimDir) {
    const int bytes = 4 + worldGenWritesBytes();
    unsigned char* buf = (unsigned char*)malloc(bytes);
    if (!buf) return;
    const int n = worldGenWritesExport(buf + 4);
    putLE(buf, n);
    writeRawFile(dimDir, kGenWritesFile, buf, bytes);
    free(buf);
}

static void loadGenWrites(const char* dimDir) {
    const int bytes = 4 + worldGenWritesBytes();
    unsigned char* buf = (unsigned char*)malloc(bytes);
    if (!buf) return;

    if (readRawFile(chunkScratchDir(dimDir).c_str(), kGenWritesFile, buf, bytes) ||
        readRawFile(dimDir, kGenWritesFile, buf, bytes)) {
        int n = 0;
        getLE(n, buf);
        worldGenWritesImport(buf + 4, n);
    }
    free(buf);
}

static const char* kCensusFile = "mobcensus.dat";

static void saveCensus(const char* dimDir) {
    const int bytes = censusBytes();
    unsigned char* buf = (unsigned char*)malloc(bytes);
    if (!buf) return;
    censusExport(buf);
    writeRawFile(dimDir, kCensusFile, buf, bytes);
    free(buf);
}

static void loadCensus(const char* dimDir) {
    censusReset();
    const int bytes = censusBytes();
    unsigned char* buf = (unsigned char*)malloc(bytes);
    if (!buf) return;
    if (readRawFile(chunkScratchDir(dimDir).c_str(), kCensusFile, buf, bytes) ||
        readRawFile(dimDir, kCensusFile, buf, bytes))
        censusImport(buf);
    free(buf);
}

static const char* kGlobalsFile = "globals.dat";

static void saveGlobals(const char* dir) {
    CompoundTag root;
    ListTag* list = new ListTag();
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (e->removed || !e->isLevelGlobal()) continue;
        CompoundTag* t = new CompoundTag();
        if (e->save(t)) list->add(t);
        else { t->deleteChildren(); delete t; }
    }
    root.put("Entities", list);
    MemWriter mw;
    NbtIo::write(&root, &mw);
    root.deleteChildren();
    unsigned char head[8];
    int version = STORAGE_VERSION, size = (int)mw.buf.size();
    putLE(head, version);
    putLE(head + 4, size);
    writeDatFile(dir, kGlobalsFile, head, 8, mw);
}

static void loadGlobals(const char* dimDir) {
    CompoundTag* tag = readDatFile(chunkScratchDir(dimDir).c_str(), kGlobalsFile, 8);
    if (!tag) tag = readDatFile(dimDir, kGlobalsFile, 8);
    if (!tag) return;
    ListTag* list = tag->getList("Entities");
    for (int i = 0; list && i < list->size(); i++) {
        Tag* t = list->get(i);
        if (!t || t->getId() != Tag::TAG_Compound || !Entity::hasFreeSlot()) continue;
        Entity* e = EntityFactory::loadEntity((CompoundTag*)t, &g_level);
        if (e) g_level.addEntity(e);
    }
    tag->deleteChildren();
    delete tag;
}

static void forEachDimDir(const char* absDir, void (*fn)(const char*)) {
    for (int dim : DIM_ALL) {
        char dimDir[340];
        dimensionChunkDir(dimDir, sizeof(dimDir), absDir, dim);
        fn(dimDir);
    }
}
static void commitDim(const char* dimDir)  {
    const bool ok = chunkStorageCommitScratch(dimDir);
#if defined(PLATFORM_GC)
    if (!ok) s_saveIncomplete = true;
#endif
    (void)ok;
}
static void discardDim(const char* dimDir) { chunkStorageDiscardScratch(dimDir); }

#if defined(PLATFORM_PC)

static const char* kJournal = "saving";

static bool s_commitOk;
static void journalSync(const char* dimDir) { if (!chunkStorageSyncScratch(dimDir)) s_commitOk = false; }
static void journalApply(const char* dimDir) { if (!chunkStorageCommitScratch(dimDir)) s_commitOk = false; }

static bool journalCommit(const char* absDir) {
    s_commitOk = true;
    forEachDimDir(absDir, journalApply);
    if (!s_commitOk) return false;
    fsSync(absDir);
    remove(join(absDir, kJournal).c_str());
    fsSync(absDir);
    return true;
}
bool saveCutShort(const char* absDir) { return fileExists(join(absDir, kJournal)); }
#endif

void discardUnsaved(const char* absDir) {
    if (!absDir || !absDir[0]) return;
#if defined(PLATFORM_PC)
    if (saveCutShort(absDir)) { journalCommit(absDir); return; }
#endif
    forEachDimDir(absDir, discardDim);
}

bool save(World* w, const char* absDir, long long seed, int gameType, const char* levelName,
          bool fullSave, bool commit) {
    ProfScope prof(PROF_LSAVE);
#if defined(PLATFORM_GC)
    s_saveIncomplete = false;
#endif

    chunkMeshHeapProbe();
    if (g_lowMemHeap && chunkMeshHeapLow()) {
        for (int i = 0; i < WORLD_CHUNKS_X * WORLD_CHUNKS_Z; i++) {
            chunkFreeMesh(&w->chunks[i]);
            for (int si = 0; si < N_SECTIONS; si++) w->chunks[i].sec[si].dirty = true;
        }
    }
    {
        char dimDir[340];
        dimensionChunkDir(dimDir, sizeof(dimDir), absDir, g_dimension);
        chunkStorageInit(dimDir);
    }

    if (!commit) {
        saveChunks(w, !fullSave);
        char dimDir[340];
        dimensionChunkDir(dimDir, sizeof(dimDir), absDir, g_dimension);
        saveGenWrites(chunkScratchDir(dimDir).c_str());
        saveCensus(chunkScratchDir(dimDir).c_str());
        saveGlobals(chunkScratchDir(dimDir).c_str());
        return true;
    }
#if defined(PLATFORM_PC)
    {
        char dimDir[340];
        dimensionChunkDir(dimDir, sizeof(dimDir), absDir, g_dimension);
        const std::string scratch = chunkScratchDir(dimDir), top = chunkScratchDir(absDir);
        s_journal = true;
        saveChunks(w, !fullSave);
        saveGenWrites(scratch.c_str());
        saveCensus(scratch.c_str());
        saveGlobals(scratch.c_str());
        mkdir(top.c_str(), 0777);
        bool ok = saveLevelDat(w, top.c_str(), seed, gameType, levelName, fullSave);
        s_journal = false;
        s_commitOk = true;
        forEachDimDir(absDir, journalSync);

        if (!fullSave) remove(join(absDir, "unsaved").c_str());
        ok = ok && s_commitOk && fsWriteSmall(join(absDir, kJournal).c_str(), "1", 1) && journalCommit(absDir);
        mkdir(join(absDir, "data").c_str(), 0777);
        g_level.savedDataStorage.save(absDir);
        s_saveIncomplete = !ok;
        return ok;
    }
#endif

    forEachDimDir(absDir, commitDim);
    mkdir(join(absDir, "data").c_str(), 0777);
    chunkStorageWriteToSave(true);
    saveChunks(w, !fullSave);
    chunkStorageWriteToSave(false);
    {
        char dimDir[340];
        dimensionChunkDir(dimDir, sizeof(dimDir), absDir, g_dimension);
        saveGenWrites(dimDir);
        saveCensus(dimDir);
        saveGlobals(dimDir);
    }
    bool ok = saveLevelDat(w, absDir, seed, gameType, levelName, fullSave);

    g_level.savedDataStorage.save(absDir);
#if defined(PLATFORM_GC)

    if (!g_quitAfterSave) cardFlushSoon();
    if (!ok || (g_quitAfterSave && !cardFlush())) s_saveIncomplete = true;
#endif
    return ok;
}

bool loadedValidPlayerPos() { return g_loadedPlayerPos; }
bool loadedPlayerData() { return g_loadedPlayerData; }
bool loadedMovedFromNether() { return s_movedFromNether; }

bool resetDimensionPlayerPositions(const char* absDir, int dim) {
    CompoundTag* tag = readDatFile(absDir, "level.dat", 8);
    if (!tag) return true;
    bool ok = true;
    CompoundTag* p = tag->getCompound("Player");
    if (p && p->getInt("Dimension") == dim && p->contains("Pos")) {

        ListTag* pos = p->getList("Pos");
        p->put("Pos", floatList(pos->getFloat(0), 1.0e30f, pos->getFloat(2)));
        MemWriter mw;
        NbtIo::write(tag, &mw);
        unsigned char head[8];
        int version = STORAGE_VERSION, size = (int)mw.buf.size();
        putLE(head, version);
        putLE(head + 4, size);
        ok = writeDatFile(absDir, "level.dat", head, 8, mw);
    }
    tag->deleteChildren();
    delete tag;
    return ok;
}

void applyLoadedHotbar() {

    for (int s = 0; s < Inventory::SURVIVAL_SLOTS; s++) {

        if (!g_loadedStorage[s].used || g_loadedStorage[s].item.isNull()) continue;

        ItemInstance stack = g_loadedStorage[s].item;
        g_level.player->inventory->setItem(
            s + g_level.player->inventory->firstGridSlot(), &stack);
    }

    Inventory* inv = g_level.player->inventory;
    int at[Inventory::SURVIVAL_SLOTS];
    for (int g = 0; g < Inventory::SURVIVAL_SLOTS; g++) at[g] = g;
    for (int i = 0; i < Inventory::HOTBAR; i++) {
        int src = g_loadedLinks[i];
        if (src < 0 || src >= Inventory::SURVIVAL_SLOTS) continue;
        int g = 0;
        while (g < Inventory::SURVIVAL_SLOTS && at[g] != src) g++;
        if (g == i || g >= Inventory::SURVIVAL_SLOTS) continue;
        inv->linkSlot(i, g + inv->firstGridSlot());
        int t = at[i]; at[i] = at[g]; at[g] = t;
    }
}

static const char* kPregenMarker = "pregen.dat";

static void pregenerateDimension(World* w) {
    worldPregenerate(w, 50);

    chunkStorageWriteToSave(true);
    saveChunks(w, true);
    chunkStorageWriteToSave(false);
}

static void openDimensionStore(World* w, const char* absDir) {
    char dimDir[340];
    dimensionChunkDir(dimDir, sizeof(dimDir), absDir, g_dimension);
    chunkStorageInit(dimDir);
    loadGenWrites(dimDir);
    loadCensus(dimDir);
    if (dimHasCeiling() && !fileExists(join(dimDir, kPregenMarker))) {
        const bool show = g_saveShowProgress;
        g_saveShowProgress = false;
        pregenerateDimension(w);
        g_saveShowProgress = show;

        saveGlobals(dimDir);

        for (size_t i = 0; i < g_level.entities.size(); i++)
            if (g_level.entities[i]->isLevelGlobal()) g_level.entities[i]->remove();
        const int one = 1;
        writeRawFile(dimDir, kPregenMarker, &one, sizeof(one));
        s_loadProgBase = 50;
    }
}

bool load(World* w, const char* absDir, long long* outSeed, int* outGameType) {
    ProfScope prof(PROF_LLOAD);
#if defined(PLATFORM_PC)
    if (saveCutShort(absDir)) discardUnsaved(absDir);
#endif
    if (!hasSave(absDir)) return false;

    discardUnsaved(absDir);
    if (!worldAllocArrays(w)) return false;
    clearLoadedHotbar();
    g_level.removeAllEntities();
    g_level.removeAllTileEntities();

    g_level.savedDataStorage.clear();
    g_level.savedDataStorage.loadMapIdLookup(absDir);

    loadLevelDat(w, absDir, outSeed, outGameType);
    worldSetSeed(outSeed ? *outSeed : 0);

    if (g_loadedPlayerPos &&
        ((s_loadedDimension == DIM_NETHER && g_level.player->y - PLAYER_EYE > 125.0f) ||
         (s_loadedDimension == DIM_END && g_level.player->y > 1.0e29f))) {
        s_loadedDimension = DIM_OVERWORLD;
        s_movedFromNether = true;
        LocalPlayer* p = g_level.player;
        p->x = (p->hasRespawnPosition() ? p->respawnX : g_level.spawnX) + 0.5f;
        p->z = (p->hasRespawnPosition() ? p->respawnZ : g_level.spawnZ) + 0.5f;
        p->y = (float)(p->hasRespawnPosition() ? p->respawnY : g_level.spawnY) + 1.0f;
    }

    dimensionApply(s_loadedDimension);

    activeLevelSource().genInit(outSeed ? *outSeed : 0);

    openDimensionStore(w, absDir);

    loadChunks(w, Mth::floor(g_level.player->x) >> 4, Mth::floor(g_level.player->z) >> 4);
    g_terrainProgress = 60;
    {
        char dimDir[340];
        dimensionChunkDir(dimDir, sizeof(dimDir), absDir, g_dimension);
        loadGlobals(dimDir);
    }

    lightCompactAll(w);
    g_terrainProgress = 100;
    w->lightReady = true;

    worldUpdateSkyDarken(w);
    return true;
}

bool loadDimension(World* w, const char* absDir) {
    ProfScope prof(PROF_LLOAD);

    const long time = w->time, dayTime = w->dayTime;
    const int rainTime = w->rainTime, thunderTime = w->thunderTime;
    const bool raining = w->raining, thundering = w->thundering;
    const float oRain = w->oRainLevel, rain = w->rainLevel, oThunder = w->oThunderLevel, thunder = w->thunderLevel;
    if (!worldAllocArrays(w)) return false;
    w->time = time; w->dayTime = dayTime;
    w->rainTime = rainTime; w->thunderTime = thunderTime;
    w->raining = raining; w->thundering = thundering;
    w->oRainLevel = oRain; w->rainLevel = rain; w->oThunderLevel = oThunder; w->thunderLevel = thunder;
    g_level.removeAllEntities();
    g_level.removeAllTileEntities();

    activeLevelSource().genInit(s_activeSeed);
    openDimensionStore(w, absDir);
    loadChunks(w, Mth::floor(g_level.player->x) >> 4, Mth::floor(g_level.player->z) >> 4);
    g_terrainProgress = 60;
    {
        char dimDir[340];
        dimensionChunkDir(dimDir, sizeof(dimDir), absDir, g_dimension);
        loadGlobals(dimDir);
    }
    lightCompactAll(w);
    g_terrainProgress = 100;
    w->lightReady = true;
    worldUpdateSkyDarken(w);
    return true;
}

bool readInfo(const char* absDir, char* nameOut, int nameCap, int* outGameType, long long* outSeed) {
    bool ok = false;
    CompoundTag* tag = readDatFile(absDir, "level.dat", 8);
    if (tag) {
        if (nameOut && nameCap > 0) {
            std::string nm = tag->getString("LevelName");
            strncpy(nameOut, nm.c_str(), nameCap - 1);
            nameOut[nameCap - 1] = '\0';
        }
        if (outGameType) *outGameType = tag->getInt("GameType");
        if (outSeed)     *outSeed = tag->getLong("RandomSeed");
        ok = true;
        tag->deleteChildren();
        delete tag;
    }
    return ok;
}

static int s_activeBorder = WORLD_BORDER_BY_TYPE;

static const char* const kBorderNames[] = { "ocean", "superflat", "void" };

static int borderForWorld(const char* absDir) {
    if (!absDir || !absDir[0]) return WORLD_BORDER_BY_TYPE;
    if (fileExists(join(absDir, "level.txt"))) return WORLD_BORDER_BY_TYPE;

    const std::string path = join(absDir, "border.txt");
    if (FILE* f = fopen(path.c_str(), "rb")) {
        char line[128];
        int border = WORLD_BORDER_OCEAN;
        while (fgets(line, sizeof(line), f)) {
            char* w = line;
            while (*w == ' ' || *w == '\t') w++;
            if (*w == '#' || *w == '\r' || *w == '\n' || *w == '\0') continue;
            for (int i = 0; i < 3; i++) {
                const size_t n = strlen(kBorderNames[i]);
                if (strncasecmp(w, kBorderNames[i], n) == 0) { border = i; break; }
            }
            break;
        }
        fclose(f);
        return border;
    }
    if (FILE* f = fopen(path.c_str(), "wb")) {
        fputs("# World border: what you see past the edge of this world.\n"
              "# Lines starting with # are only notes -- the game skips them and reads\n"
              "# the first line that is not a note. Put ONE of these words there, save,\n"
              "# and enter the world again:\n"
              "#\n"
              "#   ocean      endless sea: calm water over stone, like Legacy Console Edition\n"
              "#   superflat  endless superflat ground: grass on dirt\n"
              "#   void       nothing at all: the edge of the world is open\n"
              "#\n"
              "# Only what lies past the edge changes. The sky, the clouds and the fog\n"
              "# stay this world's own.\n"
              "ocean\n", f);
        fclose(f);
    }
    return WORLD_BORDER_OCEAN;
}

int getActiveBorder() { return s_activeBorder; }

static bool s_activeMapFeatures = true;
static bool s_activeBonusChest = false;

void setActiveWorld(const char* absDir, long long seed, int gameType, const char* levelName,
                    int worldType, bool mapFeatures, bool bonusChest) {
    s_activeMapFeatures = mapFeatures;
    s_activeBonusChest = bonusChest;
    s_activeBorder = borderForWorld(absDir);
    if (absDir) strncpy(s_activeDir, absDir, sizeof(s_activeDir) - 1);
    s_activeDir[sizeof(s_activeDir) - 1] = '\0';
    if (levelName) strncpy(s_activeName, levelName, sizeof(s_activeName) - 1);
    s_activeName[sizeof(s_activeName) - 1] = '\0';
    s_activeSeed = seed;
    s_activeGameType = gameType;
    s_activeWorldType = worldType;
    tutorial::open(absDir);
}

const char* getActiveDir() { return s_activeDir; }
long long getActiveSeed() { return s_activeSeed; }
int getActiveGameType() { return s_activeGameType; }
int getActiveWorldType() { return s_activeWorldType; }
bool getActiveMapFeatures() { return s_activeMapFeatures; }
bool getActiveBonusChest() { return s_activeBonusChest; }
const char* getActiveName() { return s_activeName; }

}
