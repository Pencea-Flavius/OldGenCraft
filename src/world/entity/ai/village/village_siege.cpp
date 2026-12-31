
#include "world/entity/ai/village/village_siege.h"
#include "world/entity/ai/village/villages.h"
#include "world/entity/monster/zombie.h"
#include "world/entity/mob_factory.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/mob_spawner.h"
#include "world/level/levelgen/gen_level_source.h"
#include "util/mth.h"

void VillageSiege::tick() {
    if (level->isDay()) {
        siegeState = SIEGE_CAN_ACTIVATE;
        return;
    }
    if (siegeState == SIEGE_DONE) return;

    if (siegeState == SIEGE_CAN_ACTIVATE) {
        float timeOfDay = worldTimeOfDay(level->w->dayTime, 0.0f);
        if (timeOfDay < 0.50 || timeOfDay > 0.501) return;
        siegeState = Entity::sharedRandom.nextInt(10) == 0 ? SIEGE_TONIGHT : SIEGE_DONE;
        hasSetupSiege = false;
        if (siegeState == SIEGE_DONE) return;
    }

    if (!hasSetupSiege) {
        if (tryToSetupSiege()) hasSetupSiege = true;
        else return;
    }

    if (nextSpawnTime > 0) {
        --nextSpawnTime;
        return;
    }

    nextSpawnTime = 2;
    if (siegeCount > 0) {
        trySpawn();
        --siegeCount;
    } else {
        siegeState = SIEGE_DONE;
    }
}

bool VillageSiege::tryToSetupSiege() {
    for (int i = 0; i < level->playerCount; i++)
        if (tryToSetupSiege(level->players[i])) return true;
    return false;
}

bool VillageSiege::tryToSetupSiege(LocalPlayer* player) {
    Villages* villages = level->getVillages();
    std::shared_ptr<Village> _village = villages->getClosestVillage((int)player->x, (int)player->y, (int)player->z, 1);
    village = _village;

    if (!_village) return false;
    if (_village->getDoorCount() < 10) return false;
    if (_village->getStableAge() < 20) return false;
    if (_village->getPopulationSize() < 20) return false;

    const VillagePos& center = _village->getCenter();
    float radius = (float)_village->getRadius();

    bool overlaps = false;
    for (int i = 0; i < 10; ++i) {

        spawnX = center.x + (int)(gen::mcos(Entity::sharedRandom.nextFloat() * Mth::PI * 2.f) * radius * 0.9);
        spawnY = center.y;
        spawnZ = center.z + (int)(gen::msin(Entity::sharedRandom.nextFloat() * Mth::PI * 2.f) * radius * 0.9);
        overlaps = false;
        std::vector<std::shared_ptr<Village> >& all = villages->getVillages();
        for (size_t v = 0; v < all.size(); v++) {
            if (all[v] == _village) continue;
            if (all[v]->isInside(spawnX, spawnY, spawnZ)) {
                overlaps = true;
                break;
            }
        }
        if (!overlaps) break;
    }
    if (overlaps) return false;

    int sx, sy, sz;
    if (!findRandomSpawnPos(spawnX, spawnY, spawnZ, &sx, &sy, &sz)) return false;

    nextSpawnTime = 0;
    siegeCount = 20;
    return true;
}

bool VillageSiege::trySpawn() {
    int sx, sy, sz;
    if (!findRandomSpawnPos(spawnX, spawnY, spawnZ, &sx, &sy, &sz)) return false;

    Zombie* mob = (Zombie*)MobFactory::createMob(EntityTypes::IdZombie, level);
    if (!mob) return false;
    mob->finalizeMobSpawn();
    mob->setVillager(false);
    mob->moveTo((float)sx, (float)sy, (float)sz, Entity::sharedRandom.nextFloat() * 360, 0);
    level->addEntity(mob);
    std::shared_ptr<Village> _village = village.lock();
    if (!_village) return false;

    const VillagePos& center = _village->getCenter();
    mob->restrictTo(center.x, center.y, center.z, _village->getRadius());
    return true;
}

bool VillageSiege::findRandomSpawnPos(int x, int y, int z, int* ox, int* oy, int* oz) {
    std::shared_ptr<Village> _village = village.lock();
    if (!_village) return false;

    for (int i = 0; i < 10; ++i) {
        int xx = x + Entity::sharedRandom.nextInt(16) - 8;
        int yy = y + Entity::sharedRandom.nextInt(6) - 3;
        int zz = z + Entity::sharedRandom.nextInt(16) - 8;
        if (!_village->isInside(xx, yy, zz)) continue;
        if (MobSpawner::isSpawnPositionOk(level, xx, yy, zz)) { *ox = xx; *oy = yy; *oz = zz; return true; }
    }
    return false;
}
