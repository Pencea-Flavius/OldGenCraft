
#include "world/entity/ai/village/villages.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/tile.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"
#include <cstdlib>

extern Level g_level;

const char* const Villages::VILLAGE_FILE_ID = "villages";

void Villages::queryUpdateAround(int x, int y, int z) {
    if (queries.size() > 64) return;
    if (!hasQuery(x, y, z)) { Query q = { x, y, z }; queries.push_back(q); }
}

void Villages::tick() {
    ++_tick;
    for (size_t i = 0; i < villages.size(); i++) villages[i]->tick(_tick);
    removeVillages();
    processNextQuery();
    cluster();
    if ((_tick % 400) == 0) setDirty();
}

void Villages::removeVillages() {
    for (std::vector<std::shared_ptr<Village> >::iterator it = villages.begin(); it != villages.end();) {
        if ((*it)->canRemove()) { it = villages.erase(it); setDirty(); }
        else ++it;
    }
}

std::shared_ptr<Village> Villages::getClosestVillage(int x, int y, int z, int maxDist) {
    std::shared_ptr<Village> closest;
    float closestDistSqr = 3.4028235e38f;
    for (size_t i = 0; i < villages.size(); i++) {
        const std::shared_ptr<Village>& village = villages[i];
        float distSqr = village->getCenter().distSqr(x, y, z);
        if (distSqr >= closestDistSqr) continue;
        float requiredDist = (float)(maxDist + village->getRadius());
        if (distSqr > requiredDist * requiredDist) continue;
        closest = village;
        closestDistSqr = distSqr;
    }
    return closest;
}

void Villages::processNextQuery() {
    if (queries.empty()) return;
    Query q = queries.front();
    queries.pop_front();
    addDoorInfos(q);
}

void Villages::cluster() {
    for (size_t i = 0; i < unclustered.size(); i++) {
        const std::shared_ptr<DoorInfo>& di = unclustered[i];
        bool found = false;
        for (size_t v = 0; v < villages.size(); v++) {
            const std::shared_ptr<Village>& village = villages[v];
            int dist = (int)village->getCenter().distSqr(di->x, di->y, di->z);
            int radius = MaxDoorDist + village->getRadius();
            if (dist > radius * radius) continue;
            village->addDoorInfo(di);
            found = true;
            break;
        }
        if (found) continue;

        std::shared_ptr<Village> village = std::make_shared<Village>();
        village->addDoorInfo(di);
        villages.push_back(village);
        setDirty();
    }
    unclustered.clear();
}

void Villages::addDoorInfos(const Query& pos) {
    const int scanX = 16, scanY = 4, scanZ = 16;
    for (int xx = pos.x - scanX; xx < pos.x + scanX; xx++)
        for (int yy = pos.y - scanY; yy < pos.y + scanY; yy++)
            for (int zz = pos.z - scanZ; zz < pos.z + scanZ; zz++)
                if (isDoor(xx, yy, zz)) {
                    std::shared_ptr<DoorInfo> currentDoor = getDoorInfo(xx, yy, zz);
                    if (!currentDoor) createDoorInfo(xx, yy, zz);
                    else currentDoor->timeStamp = _tick;
                }
}

std::shared_ptr<DoorInfo> Villages::getDoorInfo(int x, int y, int z) {
    for (size_t i = 0; i < unclustered.size(); i++) {
        const std::shared_ptr<DoorInfo>& di = unclustered[i];
        if (di->x == x && di->z == z && abs(di->y - y) <= 1) return di;
    }
    for (size_t i = 0; i < villages.size(); i++) {
        std::shared_ptr<DoorInfo> di = villages[i]->getDoorInfo(x, y, z);
        if (di) return di;
    }
    return std::shared_ptr<DoorInfo>();
}

void Villages::createDoorInfo(int x, int y, int z) {
    World* w = g_level.w;
    int dir = doorGetDir(w, x, y, z);
    if (dir == 0 || dir == 2) {
        int canSeeX = 0;
        for (int i = -5; i < 0; ++i)  if (worldCanSeeSky(w, x + i, y, z)) canSeeX--;
        for (int i = 1; i <= 5; ++i)  if (worldCanSeeSky(w, x + i, y, z)) canSeeX++;
        if (canSeeX != 0)
            unclustered.push_back(std::make_shared<DoorInfo>(x, y, z, canSeeX > 0 ? -2 : 2, 0, _tick));
    } else {
        int canSeeZ = 0;
        for (int i = -5; i < 0; ++i)  if (worldCanSeeSky(w, x, y, z + i)) canSeeZ--;
        for (int i = 1; i <= 5; ++i)  if (worldCanSeeSky(w, x, y, z + i)) canSeeZ++;
        if (canSeeZ != 0)
            unclustered.push_back(std::make_shared<DoorInfo>(x, y, z, 0, canSeeZ > 0 ? -2 : 2, _tick));
    }
}

bool Villages::hasQuery(int x, int y, int z) {
    for (size_t i = 0; i < queries.size(); i++)
        if (queries[i].x == x && queries[i].y == y && queries[i].z == z) return true;
    return false;
}

bool Villages::isDoor(int x, int y, int z) {
    return g_level.getTile(x, y, z) == BLOCK_DOOR_WOOD;
}

void Villages::load(CompoundTag* tag) {
    _tick = tag->getInt("Tick");
    ListTag* villageTags = tag->getList("Villages");
    for (int i = 0; i < villageTags->size(); i++) {
        CompoundTag* t = (CompoundTag*)villageTags->get(i);
        if (!t) continue;
        std::shared_ptr<Village> village = std::make_shared<Village>();
        village->readAdditionalSaveData(t);
        villages.push_back(village);
    }
}

void Villages::save(CompoundTag* tag) {
    tag->putInt("Tick", _tick);
    ListTag* villageTags = new ListTag("Villages");
    for (size_t i = 0; i < villages.size(); i++) {
        CompoundTag* t = new CompoundTag();
        villages[i]->addAdditonalSaveData(t);
        villageTags->add(t);
    }
    tag->put("Villages", villageTags);
}
