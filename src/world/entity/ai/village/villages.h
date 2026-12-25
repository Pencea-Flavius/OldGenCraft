
#ifndef MCPSP_WORLD_ENTITY_AI_VILLAGE_VILLAGES_H
#define MCPSP_WORLD_ENTITY_AI_VILLAGE_VILLAGES_H

#include "world/entity/ai/village/village.h"
#include "world/level/saveddata/saved_data.h"
#include <deque>

class Villages : public SavedData {
public:
    static const char* const VILLAGE_FILE_ID;
    static const int MaxDoorDist = 32;

    explicit Villages(const std::string& id) : SavedData(id) {}

    void queryUpdateAround(int x, int y, int z);
    void tick();
    std::vector<std::shared_ptr<Village> >& getVillages() { return villages; }
    std::shared_ptr<Village> getClosestVillage(int x, int y, int z, int maxDist);

    virtual void load(CompoundTag* tag);
    virtual void save(CompoundTag* tag);

private:
    struct Query { int x, y, z; };

    void removeVillages();
    void processNextQuery();
    void cluster();
    void addDoorInfos(const Query& pos);
    std::shared_ptr<DoorInfo> getDoorInfo(int x, int y, int z);
    void createDoorInfo(int x, int y, int z);
    bool hasQuery(int x, int y, int z);
    bool isDoor(int x, int y, int z);

    std::deque<Query> queries;
    std::vector<std::shared_ptr<DoorInfo> > unclustered;
    std::vector<std::shared_ptr<Village> > villages;
    int _tick = 0;
};

#endif
