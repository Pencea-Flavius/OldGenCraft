#include "util/endian.h"
#include "world/level/saveddata/saved_data_storage.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "world/level/storage/level_storage.h"
#include "nbt/compound_tag.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

int MapDataMappings::getDimension(int id) const {
    int offset = 2 * (id % 4);
    int val = (dimensions[id >> 2] & (3 << offset)) >> offset;
    switch (val) {
        case 0:  return 0;
        case 1:  return -1;
        case 2:  return 1;
        default: return 0;
    }
}

void MapDataMappings::setMapping(int id, PlayerUID xuid, int dimension) {
    xuids[id] = xuid;
    int offset = 2 * (id % 4);

    dimensions[id >> 2] &= ~(2 << offset);
    switch (dimension) {
        case 0:  break;
        case -1: dimensions[id >> 2] |= (1 << offset); break;
        case 1:  dimensions[id >> 2] |= (2 << offset); break;
    }
}

static std::string mapFileId(int mapId) {
    char buf[32];
    snprintf(buf, sizeof(buf), "map_%d", mapId);
    return buf;
}

void SavedDataStorage::clear() {
    for (size_t i = 0; i < savedDatas.size(); i++) delete savedDatas[i];
    savedDatas.clear();
    cache.clear();
    mapDataMappings = MapDataMappings();
    saveableMapDataMappings = MapDataMappings();
    mapFilesToDelete.clear();
}

MapItemSavedData* SavedDataStorage::get(const std::string& id) {
    std::map<std::string, SavedData*>::iterator it = cache.find(id);
    if (it != cache.end()) return (MapItemSavedData*)it->second;

    int n = -1;
    if (sscanf(id.c_str(), "map_%d", &n) == 1 &&
        std::find(mapFilesToDelete.begin(), mapFilesToDelete.end(), n) != mapFilesToDelete.end())
        return 0;

    MapItemSavedData* data = 0;
    const char* dir = LevelStorage::getActiveDir();
    if (dir && dir[0]) {
        if (CompoundTag* root = LevelStorage::readDataFile(dir, id.c_str())) {
            data = new MapItemSavedData(id);
            if (CompoundTag* d = root->getCompound("data")) data->load(d);
            root->deleteChildren();
            delete root;
        }
    }
    if (data) {
        cache[id] = data;
        savedDatas.push_back(data);
    }
    return data;
}

void SavedDataStorage::set(const std::string& id, MapItemSavedData* data) {
    if (!data) return;
    std::map<std::string, SavedData*>::iterator it = cache.find(id);
    if (it != cache.end()) {
        SavedData* old = it->second;
        std::vector<SavedData*>::iterator it2 = std::find(savedDatas.begin(), savedDatas.end(), old);
        if (it2 != savedDatas.end()) savedDatas.erase(it2);
        cache.erase(it);

        if (old != data) delete old;
    }
    cache[id] = data;
    savedDatas.push_back(data);
}

int SavedDataStorage::getAuxValueForMap(PlayerUID xuid, int dimension, int, int, int) {
    int mapId = -1;
    bool foundMapping = false;
    for (int i = 0; i < MAXIMUM_MAP_SAVE_DATA; ++i) {
        if (mapDataMappings.xuids[i] == xuid && mapDataMappings.getDimension(i) == dimension) {
            foundMapping = true;
            mapId = i;
            break;
        }
        if (mapId < 0 && mapDataMappings.xuids[i] == INVALID_XUID) mapId = i;
    }
    if (!foundMapping && mapId >= 0 && mapId < MAXIMUM_MAP_SAVE_DATA) {
        mapDataMappings.setMapping(mapId, xuid, dimension);
        saveableMapDataMappings.setMapping(mapId, xuid, dimension);

        const char* dir = LevelStorage::getActiveDir();
        if (dir && dir[0] && LevelStorage::dataFileExists(dir, mapFileId(mapId).c_str()) &&
            std::find(mapFilesToDelete.begin(), mapFilesToDelete.end(), mapId) == mapFilesToDelete.end())
            mapFilesToDelete.push_back(mapId);
    }
    return mapId;
}

static inline void fixMappings(MapDataMappings& m) {
    for (int i = 0; i < MAXIMUM_MAP_SAVE_DATA; i++) leFix(m.xuids[i]);
}

void SavedDataStorage::loadMapIdLookup(const char* absDir) {
    MapDataMappings m;
    if (LevelStorage::readRawFile(absDir, "data/mapDataMappings.dat", &m, sizeof(m))) {
        fixMappings(m);
        saveableMapDataMappings = m;
        mapDataMappings = m;
    }
}

void SavedDataStorage::save(const char* absDir) {

    for (size_t i = 0; i < mapFilesToDelete.size(); i++)
        LevelStorage::deleteDataFile(absDir, mapFileId(mapFilesToDelete[i]).c_str());
    mapFilesToDelete.clear();

    for (size_t i = 0; i < savedDatas.size(); i++) {
        SavedData* data = savedDatas[i];
        if (!data->isDirty()) continue;
        CompoundTag* dataTag = new CompoundTag();
        data->save(dataTag);
        CompoundTag root;
        root.putCompound("data", dataTag);
        if (LevelStorage::writeDataFile(absDir, data->id.c_str(), &root)) data->setDirty(false);
        root.deleteChildren();
    }

    fixMappings(saveableMapDataMappings);
    LevelStorage::writeRawFile(absDir, "data/mapDataMappings.dat",
                               &saveableMapDataMappings, sizeof(saveableMapDataMappings));
    fixMappings(saveableMapDataMappings);
}

CompoundTag* SavedDataStorage::readData(const std::string& id) {
    const char* dir = LevelStorage::getActiveDir();
    if (!dir || !dir[0]) return 0;
    readRoot = LevelStorage::readDataFile(dir, id.c_str());
    if (!readRoot) return 0;
    CompoundTag* d = readRoot->getCompound("data");
    if (!d) { freeData(0); return 0; }
    return d;
}

void SavedDataStorage::freeData(CompoundTag*) {
    if (readRoot) { readRoot->deleteChildren(); delete readRoot; readRoot = 0; }
}
