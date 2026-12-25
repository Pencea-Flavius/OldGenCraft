
#include "world/entity/ai/village/village.h"
#include "world/entity/ai/village/villages.h"
#include "world/entity/mob_factory.h"
#include "world/entity/mob.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/phys/aabb.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"
#include <cmath>
#include <cstdlib>

extern Level g_level;

int DoorInfo::distanceTo(int x2, int y2, int z2) const {
    return (int)sqrtf((float)distanceToSqr(x2, y2, z2));
}

void Village::tick(int tick) {
    _tick = tick;
    updateDoors();
    updateAggressors();
    if (tick % 20 == 0) countPopulation();
    if (tick % 30 == 0) countGolem();

    int idealGolemCount = populationSize / 10;
    if (golemCount < idealGolemCount && doorInfos.size() > 20 &&
        Entity::sharedRandom.nextInt(7000) == 0) {
        int sx, sy, sz;
        if (findRandomSpawnPos(center.x, center.y, center.z, 2, 4, 2, &sx, &sy, &sz)) {

            Mob* vg = MobFactory::createMob(EntityTypes::IdVillagerGolem, &g_level);
            if (vg) {
                vg->setPos((float)sx, (float)sy, (float)sz);
                g_level.addEntity(vg);
                ++golemCount;
            }
        }
    }
}

bool Village::findRandomSpawnPos(int x, int y, int z, int sx, int sy, int sz, int* ox, int* oy, int* oz) {
    for (int i = 0; i < 10; ++i) {
        int xx = x + Entity::sharedRandom.nextInt(16) - 8;
        int yy = y + Entity::sharedRandom.nextInt(6) - 3;
        int zz = z + Entity::sharedRandom.nextInt(16) - 8;
        if (!isInside(xx, yy, zz)) continue;
        if (canSpawnAt(xx, yy, zz, sx, sy, sz)) { *ox = xx; *oy = yy; *oz = zz; return true; }
    }
    return false;
}

bool Village::canSpawnAt(int x, int y, int z, int sx, int sy, int sz) {
    if (!g_level.isTopSolidBlocking(x, y - 1, z)) return false;
    int startX = x - sx / 2;
    int startZ = z - sz / 2;
    for (int xx = startX; xx < startX + sx; xx++)
        for (int yy = y; yy < y + sy; yy++)
            for (int zz = startZ; zz < startZ + sz; zz++)
                if (g_level.isSolidBlockingTile(xx, yy, zz)) return false;
    return true;
}

void Village::countGolem() {
    static EntityList golems;
    golemCount = g_level.getEntitiesOfType(EntityTypes::IdVillagerGolem,
        AABB((float)(center.x - radius), (float)(center.y - 4), (float)(center.z - radius),
             (float)(center.x + radius), (float)(center.y + 4), (float)(center.z + radius)), golems);
}

void Village::countPopulation() {
    static EntityList villagers;
    populationSize = g_level.getEntitiesOfType(EntityTypes::IdVillager,
        AABB((float)(center.x - radius), (float)(center.y - 4), (float)(center.z - radius),
             (float)(center.x + radius), (float)(center.y + 4), (float)(center.z + radius)), villagers);
    if (populationSize == 0) playerStanding.clear();
}

bool Village::isInside(int xx, int yy, int zz) const {
    return center.distSqr(xx, yy, zz) < radius * radius;
}

std::shared_ptr<DoorInfo> Village::getClosestDoorInfo(int x, int y, int z) {
    std::shared_ptr<DoorInfo> closest;
    int closestDistSqr = 0x7fffffff;
    for (size_t i = 0; i < doorInfos.size(); i++) {
        int distSqr = doorInfos[i]->distanceToSqr(x, y, z);
        if (distSqr < closestDistSqr) { closest = doorInfos[i]; closestDistSqr = distSqr; }
    }
    return closest;
}

std::shared_ptr<DoorInfo> Village::getBestDoorInfo(int x, int y, int z) {
    std::shared_ptr<DoorInfo> closest;
    int closestDist = 0x7fffffff;
    for (size_t i = 0; i < doorInfos.size(); i++) {
        const std::shared_ptr<DoorInfo>& dm = doorInfos[i];
        int distSqr = dm->distanceToSqr(x, y, z);
        if (distSqr > 16 * 16) distSqr *= 1000;
        else distSqr = dm->getBookingsCount();
        if (distSqr < closestDist) { closest = dm; closestDist = distSqr; }
    }
    return closest;
}

std::shared_ptr<DoorInfo> Village::getDoorInfo(int x, int y, int z) {
    if (center.distSqr(x, y, z) > radius * radius) return std::shared_ptr<DoorInfo>();
    for (size_t i = 0; i < doorInfos.size(); i++) {
        const std::shared_ptr<DoorInfo>& di = doorInfos[i];
        if (di->x == x && di->z == z && abs(di->y - y) <= 1) return di;
    }
    return std::shared_ptr<DoorInfo>();
}

void Village::addDoorInfo(const std::shared_ptr<DoorInfo>& di) {
    doorInfos.push_back(di);
    accCenter.x += di->x;
    accCenter.y += di->y;
    accCenter.z += di->z;
    calcInfo();
    stableSince = di->timeStamp;
}

void Village::addAggressor(Mob* mob) {
    for (size_t i = 0; i < aggressors.size(); i++) {
        if (aggressors[i].mobId == mob->entityId) { aggressors[i].timeStamp = _tick; return; }
    }
    Aggressor a = { mob->entityId, _tick };
    aggressors.push_back(a);
}

Mob* Village::getClosestAggressor(Mob* from) {
    double closestSqr = 1.7976931348623157e308;
    Mob* closest = 0;
    for (size_t i = 0; i < aggressors.size(); i++) {
        Entity* e = g_level.getEntity(aggressors[i].mobId);
        if (!e || !e->isMob()) continue;
        double distSqr = e->distanceToSqr(from);
        if (distSqr > closestSqr) continue;
        closest = (Mob*)e;
        closestSqr = distSqr;
    }
    return closest;
}

void Village::updateAggressors() {
    for (std::vector<Aggressor>::iterator it = aggressors.begin(); it != aggressors.end();) {
        Entity* e = g_level.getEntity(it->mobId);
        if (!e || !e->isAlive() || abs(_tick - it->timeStamp) > 300) it = aggressors.erase(it);
        else ++it;
    }
}

void Village::updateDoors() {
    bool removed = false;
    bool resetBookings = Entity::sharedRandom.nextInt(50) == 0;
    for (std::vector<std::shared_ptr<DoorInfo> >::iterator it = doorInfos.begin(); it != doorInfos.end();) {
        DoorInfo* dm = it->get();
        if (resetBookings) dm->resetBookingCount();
        if (!isDoor(dm->x, dm->y, dm->z) || abs(_tick - dm->timeStamp) > 1200) {
            accCenter.x -= dm->x;
            accCenter.y -= dm->y;
            accCenter.z -= dm->z;
            removed = true;
            dm->removed = true;
            it = doorInfos.erase(it);
        } else {
            ++it;
        }
    }
    if (removed) calcInfo();
}

bool Village::isDoor(int x, int y, int z) {
    int tileId = g_level.getTile(x, y, z);
    if (tileId <= 0) return false;
    return tileId == BLOCK_DOOR_WOOD;
}

void Village::calcInfo() {
    int s = (int)doorInfos.size();
    if (s == 0) {
        center = VillagePos();
        radius = 0;
        return;
    }
    center.x = accCenter.x / s;
    center.y = accCenter.y / s;
    center.z = accCenter.z / s;
    int maxRadiusSqr = 0;
    for (size_t i = 0; i < doorInfos.size(); i++) {
        int d = doorInfos[i]->distanceToSqr(center.x, center.y, center.z);
        if (d > maxRadiusSqr) maxRadiusSqr = d;
    }
    int r = (int)sqrtf((float)maxRadiusSqr) + 1;
    radius = r > Villages::MaxDoorDist ? r : Villages::MaxDoorDist;
}

int Village::getStanding(const std::string& playerName) const {
    std::map<std::string, int>::const_iterator it = playerStanding.find(playerName);
    return it != playerStanding.end() ? it->second : 0;
}

int Village::modifyStanding(const std::string& playerName, int delta) {
    int current = getStanding(playerName);
    int newValue = current + delta;
    if (newValue < -30) newValue = -30;
    if (newValue > 10) newValue = 10;
    playerStanding.insert(std::make_pair(playerName, newValue));
    return newValue;
}

bool Village::isBreedTimerOk() const {
    return noBreedTimer == 0 || (_tick - noBreedTimer) >= (20 * 60 * 3);
}

void Village::rewardAllPlayers(int amount) {

    std::vector<std::string> names;
    for (std::map<std::string, int>::iterator it = playerStanding.begin(); it != playerStanding.end(); ++it)
        names.push_back(it->first);
    for (size_t i = 0; i < names.size(); i++) modifyStanding(names[i], amount);
}

void Village::readAdditionalSaveData(CompoundTag* tag) {
    populationSize = tag->getInt("PopSize");
    radius = tag->getInt("Radius");
    golemCount = tag->getInt("Golems");
    stableSince = tag->getInt("Stable");
    _tick = tag->getInt("Tick");
    noBreedTimer = tag->getInt("MTick");
    center.x = tag->getInt("CX");
    center.y = tag->getInt("CY");
    center.z = tag->getInt("CZ");
    accCenter.x = tag->getInt("ACX");
    accCenter.y = tag->getInt("ACY");
    accCenter.z = tag->getInt("ACZ");

    ListTag* doorTags = tag->getList("Doors");
    for (int i = 0; i < doorTags->size(); i++) {
        CompoundTag* d = (CompoundTag*)doorTags->get(i);
        if (!d) continue;
        doorInfos.push_back(std::make_shared<DoorInfo>(d->getInt("X"), d->getInt("Y"), d->getInt("Z"),
                                                       d->getInt("IDX"), d->getInt("IDZ"), d->getInt("TS")));
    }
    ListTag* playerTags = tag->getList("Players");
    for (int i = 0; i < playerTags->size(); i++) {
        CompoundTag* p = (CompoundTag*)playerTags->get(i);
        if (!p) continue;
        playerStanding.insert(std::make_pair(p->getString("Name"), p->getInt("S")));
    }
}

void Village::addAdditonalSaveData(CompoundTag* tag) {
    tag->putInt("PopSize", populationSize);
    tag->putInt("Radius", radius);
    tag->putInt("Golems", golemCount);
    tag->putInt("Stable", stableSince);
    tag->putInt("Tick", _tick);
    tag->putInt("MTick", noBreedTimer);
    tag->putInt("CX", center.x);
    tag->putInt("CY", center.y);
    tag->putInt("CZ", center.z);
    tag->putInt("ACX", accCenter.x);
    tag->putInt("ACY", accCenter.y);
    tag->putInt("ACZ", accCenter.z);

    ListTag* doorTags = new ListTag("Doors");
    for (size_t i = 0; i < doorInfos.size(); i++) {
        const DoorInfo* dm = doorInfos[i].get();
        CompoundTag* d = new CompoundTag();
        d->putInt("X", dm->x);
        d->putInt("Y", dm->y);
        d->putInt("Z", dm->z);
        d->putInt("IDX", dm->insideDx);
        d->putInt("IDZ", dm->insideDz);
        d->putInt("TS", dm->timeStamp);
        doorTags->add(d);
    }
    tag->put("Doors", doorTags);

    ListTag* playerTags = new ListTag("Players");
    for (std::map<std::string, int>::iterator it = playerStanding.begin(); it != playerStanding.end(); ++it) {
        CompoundTag* p = new CompoundTag();
        p->putString("Name", it->first);
        p->putInt("S", it->second);
        playerTags->add(p);
    }
    tag->put("Players", playerTags);
}
