#include "platform/sys.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/level/level.h"
#include "world/level/levelgen/Random.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/phys/aabb.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "nbt/nbt_io.h"
#include "util/data_io.h"

static Random& spawnerRandom() {
    static Random r((long)sysTimeUs());
    return r;
}

static const struct { const char* name; int type; } kNames[] = {
    { "Pig",       EntityTypes::IdPig },
    { "Sheep",     EntityTypes::IdSheep },
    { "Cow",       EntityTypes::IdCow },
    { "MushroomCow", EntityTypes::IdMushroomCow },
    { "Chicken",   EntityTypes::IdChicken },
    { "Squid",     EntityTypes::IdSquid },
    { "Wolf",      EntityTypes::IdWolf },
    { "Ozelot",    EntityTypes::IdOcelot },
    { "SnowMan",   EntityTypes::IdSnowMan },
    { "VillagerGolem", EntityTypes::IdVillagerGolem },
    { "Villager",  EntityTypes::IdVillager },
    { "Zombie",    EntityTypes::IdZombie },
    { "Creeper",   EntityTypes::IdCreeper },
    { "Skeleton",  EntityTypes::IdSkeleton },
    { "Spider",    EntityTypes::IdSpider },
    { "CaveSpider", EntityTypes::IdCaveSpider },
    { "Slime",     EntityTypes::IdSlime },
    { "PigZombie", EntityTypes::IdPigZombie },
    { "Ghast",     EntityTypes::IdGhast },
    { "Blaze",     EntityTypes::IdBlaze },
    { "LavaSlime", EntityTypes::IdLavaSlime },
    { "Enderman",  EntityTypes::IdEnderman },
    { "Silverfish", EntityTypes::IdSilverfish },
    { "Bat",       EntityTypes::IdBat },
    { "Witch",     EntityTypes::IdWitch },
    { "WitherSkeleton", EntityTypes::IdWitherSkeleton },
};

int MobSpawnerTileEntity::typeForName(const std::string& name) {
    for (unsigned i = 0; i < sizeof(kNames) / sizeof(kNames[0]); i++)
        if (name == kNames[i].name) return kNames[i].type;
    return 0;
}

const char* MobSpawnerTileEntity::nameForType(int mobType) {
    for (unsigned i = 0; i < sizeof(kNames) / sizeof(kNames[0]); i++)
        if (kNames[i].type == mobType) return kNames[i].name;
    return 0;
}

MobSpawnerTileEntity::MobSpawnerTileEntity() : TileEntity(TE_MOB_SPAWNER) {
    rendererId = TR_MOB_SPAWNER_RENDERER;
    spin = 0;
    oSpin = 0;
    entityId = "";
    spawnDelay = 20;
    minSpawnDelay = 20 * 10;
    maxSpawnDelay = 20 * 40;
    spawnCount = 4;
}

void MobSpawnerTileEntity::setEntityId(const std::string& id) { entityId = id; }

bool MobSpawnerTileEntity::setEntityType(int mobType) {
    const char* n = nameForType(mobType);
    if (!n) return false;
    entityId = n;
    return true;
}

int MobSpawnerTileEntity::getEntityType() const { return typeForName(entityId); }

bool MobSpawnerTileEntity::isNearPlayer() {
    return level && level->getNearestPlayer(x + 0.5f, y + 0.5f, z + 0.5f, (float)MAX_DIST) != 0;
}

void MobSpawnerTileEntity::tick() {
    if (entityId.empty()) return;
    if (!isNearPlayer()) return;
    Random& rnd = spawnerRandom();

    {
        float xP = x + rnd.nextFloat();
        float yP = y + rnd.nextFloat();
        float zP = z + rnd.nextFloat();
        particlesFlameSmoke(xP, yP, zP);

        oSpin = spin;
        spin += 1000 / 220.0f;
        while (spin > 360) spin -= 360;
        while (oSpin > 360) oSpin -= 360;
    }

    if (spawnDelay == -1) delay();

    if (spawnDelay > 0) {
        spawnDelay--;
        return;
    }

    for (int c = 0; c < spawnCount; c++) {

        const int mobType = getEntityType();
        if (mobType == 0) return;

        {
            EntityList nearby;
            AABB box = AABB((float)x, (float)y, (float)z, x + 1.0f, y + 1.0f, z + 1.0f).grow(8, 4, 8);
            int nearBy = level->getEntitiesOfType(mobType, box, nearby);
            if (nearBy >= 6) {
                delay();
                return;
            }
        }

        if (!level->canCreateMore(mobType, Level::SPAWN_SPAWNER)) return;

        Mob* entity = MobFactory::createMob(mobType, level);
        if (!entity) return;

        float xp = x + (float)(rnd.nextDouble() - rnd.nextDouble()) * 4;
        float yp = (float)(y + rnd.nextInt(3) - 1);
        float zp = z + (float)(rnd.nextDouble() - rnd.nextDouble()) * 4;
        entity->moveTo(xp, yp, zp, rnd.nextFloat() * 360, 0);

        if (entity->canSpawn()) {
            fillExtraData(entity);
            entity->fromSpawner = true;
            level->addEntity(entity);

            particlesMobTileSpawn(x, y, z);

            particlesMobDeath(entity->x, entity->y, entity->z, entity->bbWidth, entity->bbHeight);
            delay();
        } else {
            delete entity;
        }
    }

    TileEntity::tick();
}

void MobSpawnerTileEntity::fillExtraData(Entity* entity) {
    if (spawnData.empty()) return;
    MemReader mr(&spawnData[0], (int)spawnData.size());
    CompoundTag* extra = NbtIo::read(&mr);
    if (!extra) return;
    if (mr.failed()) { extra->deleteChildren(); delete extra; return; }

    CompoundTag data;
    entity->save(&data);
    std::vector<Tag*> all;
    extra->getAllTags(all);
    for (size_t i = 0; i < all.size(); i++) data.put(all[i]->getName(), all[i]);
    delete extra;
    entity->load(&data);
    data.deleteChildren();
}

void MobSpawnerTileEntity::delay() {
    spawnDelay = minSpawnDelay + spawnerRandom().nextInt(maxSpawnDelay - minSpawnDelay);
}

void MobSpawnerTileEntity::load(CompoundTag* tag) {
    TileEntity::load(tag);
    entityId = tag->getString("EntityId");
    spawnDelay = tag->getShort("Delay");

    spawnData.clear();
    if (CompoundTag* sd = tag->getCompound("SpawnData")) {
        MemWriter mw;
        NbtIo::write(sd, &mw);
        spawnData = mw.buf;
    }

    if (tag->contains("MinSpawnDelay")) {
        minSpawnDelay = tag->getShort("MinSpawnDelay");
        maxSpawnDelay = tag->getShort("MaxSpawnDelay");
        spawnCount = tag->getShort("SpawnCount");
    }

    if (maxSpawnDelay <= minSpawnDelay) maxSpawnDelay = minSpawnDelay + 1;
}

bool MobSpawnerTileEntity::save(CompoundTag* tag) {
    TileEntity::save(tag);
    tag->putString("EntityId", entityId);
    tag->putShort("Delay", (short)spawnDelay);
    tag->putShort("MinSpawnDelay", (short)minSpawnDelay);
    tag->putShort("MaxSpawnDelay", (short)maxSpawnDelay);
    tag->putShort("SpawnCount", (short)spawnCount);
    if (!spawnData.empty()) {
        MemReader mr(&spawnData[0], (int)spawnData.size());
        CompoundTag* sd = NbtIo::read(&mr);
        if (sd) tag->putCompound("SpawnData", sd);
    }
    return true;
}
