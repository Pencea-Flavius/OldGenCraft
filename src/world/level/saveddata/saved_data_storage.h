#ifndef MCPSP_WORLD_LEVEL_SAVEDDATA_SAVED_DATA_STORAGE_H
#define MCPSP_WORLD_LEVEL_SAVEDDATA_SAVED_DATA_STORAGE_H

#include "world/level/saveddata/saved_data.h"
#include <cstring>
#include <map>
#include <string>
#include <vector>

class MapItemSavedData;

typedef long long PlayerUID;
static const PlayerUID INVALID_XUID = 0;

#define MAXIMUM_MAP_SAVE_DATA 256

struct MapDataMappings {
    PlayerUID xuids[MAXIMUM_MAP_SAVE_DATA];
    unsigned char dimensions[MAXIMUM_MAP_SAVE_DATA / 4];

    MapDataMappings() { memset(xuids, 0, sizeof(xuids)); memset(dimensions, 0, sizeof(dimensions)); }
    int  getDimension(int id) const;
    void setMapping(int id, PlayerUID xuid, int dimension);
};

class SavedDataStorage {
public:

    SavedDataStorage() {}
    ~SavedDataStorage() { for (size_t i = 0; i < savedDatas.size(); i++) delete savedDatas[i]; }

    MapItemSavedData* get(const std::string& id);
    void set(const std::string& id, MapItemSavedData* data);

    template <class T> T* getTyped(const std::string& id) {
        std::map<std::string, SavedData*>::iterator it = cache.find(id);
        if (it != cache.end()) return (T*)it->second;
        CompoundTag* d = readData(id);
        if (!d) return 0;
        T* data = new T(id);
        data->load(d);
        freeData(d);
        adopt(id, data);
        return data;
    }

    void adopt(const std::string& id, SavedData* data) { cache[id] = data; savedDatas.push_back(data); }

    int getAuxValueForMap(PlayerUID xuid, int dimension, int centreXC, int centreZC, int scale);

    void loadMapIdLookup(const char* absDir);

    void save(const char* absDir);

    void clear();

    const MapDataMappings& mappings() const { return mapDataMappings; }

private:
    CompoundTag* readData(const std::string& id);
    void freeData(CompoundTag* d);
    CompoundTag* readRoot = 0;
    std::map<std::string, SavedData*> cache;
    std::vector<SavedData*> savedDatas;

    MapDataMappings mapDataMappings;
    MapDataMappings saveableMapDataMappings;
    std::vector<int> mapFilesToDelete;
};

#endif
