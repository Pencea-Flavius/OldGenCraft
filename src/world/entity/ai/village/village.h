
#ifndef MCPSP_WORLD_ENTITY_AI_VILLAGE_VILLAGE_H
#define MCPSP_WORLD_ENTITY_AI_VILLAGE_VILLAGE_H

#include <map>
#include <memory>
#include <string>
#include <vector>

class Level;
class Mob;
class CompoundTag;

struct VillagePos {
    int x = 0, y = 0, z = 0;
    float distSqr(int x2, int y2, int z2) const {
        int dx = x - x2, dy = y - y2, dz = z - z2;
        return (float)(dx * dx + dy * dy + dz * dz);
    }
};

class DoorInfo {
public:
    const int x, y, z;
    const int insideDx, insideDz;
    int  timeStamp;
    bool removed = false;

    DoorInfo(int x, int y, int z, int insideDx, int insideDz, int timeStamp)
        : x(x), y(y), z(z), insideDx(insideDx), insideDz(insideDz), timeStamp(timeStamp) {}

    int distanceTo(int x2, int y2, int z2) const;
    int distanceToSqr(int x2, int y2, int z2) const {
        int dx = x2 - x, dy = y2 - y, dz = z2 - z;
        return dx * dx + dy * dy + dz * dz;
    }
    int distanceToInsideSqr(int x2, int y2, int z2) const {
        int dx = x2 - x - insideDx, dy = y2 - y, dz = z2 - z - insideDz;
        return dx * dx + dy * dy + dz * dz;
    }
    int getIndoorX() const { return x + insideDx; }
    int getIndoorY() const { return y; }
    int getIndoorZ() const { return z + insideDz; }
    bool isInsideSide(int testX, int testZ) const {
        return (testX - x) * insideDx + (testZ - z) * insideDz >= 0;
    }

    void resetBookingCount() { bookings = 0; }
    void incBookingCount() { ++bookings; }
    int  getBookingsCount() const { return bookings; }

private:
    int bookings = 0;
};

class Village {
public:
    Village() {}

    void tick(int tick);

    const VillagePos& getCenter() const { return center; }
    int  getRadius() const { return radius; }
    int  getDoorCount() const { return (int)doorInfos.size(); }
    int  getStableAge() const { return _tick - stableSince; }
    int  getPopulationSize() const { return populationSize; }
    bool isInside(int xx, int yy, int zz) const;
    std::vector<std::shared_ptr<DoorInfo> >& getDoorInfos() { return doorInfos; }
    std::shared_ptr<DoorInfo> getClosestDoorInfo(int x, int y, int z);
    std::shared_ptr<DoorInfo> getBestDoorInfo(int x, int y, int z);
    bool hasDoorInfo(int x, int y, int z) { return getDoorInfo(x, y, z) != 0; }
    std::shared_ptr<DoorInfo> getDoorInfo(int x, int y, int z);
    void addDoorInfo(const std::shared_ptr<DoorInfo>& di);
    bool canRemove() const { return doorInfos.empty(); }
    void addAggressor(Mob* mob);
    Mob* getClosestAggressor(Mob* from);

    int  getStanding(const std::string& playerName) const;
    int  modifyStanding(const std::string& playerName, int delta);
    bool isGoodStanding(const std::string& playerName) const { return getStanding(playerName) >= 0; }
    bool isBadStanding(const std::string& playerName) const { return getStanding(playerName) <= -5; }
    bool isVeryBadStanding(const std::string& playerName) const { return getStanding(playerName) <= -15; }
    void readAdditionalSaveData(CompoundTag* tag);
    void addAdditonalSaveData(CompoundTag* tag);
    void resetNoBreedTimer() { noBreedTimer = _tick; }
    bool isBreedTimerOk() const;
    void rewardAllPlayers(int amount);

private:
    bool findRandomSpawnPos(int x, int y, int z, int sx, int sy, int sz, int* ox, int* oy, int* oz);
    bool canSpawnAt(int x, int y, int z, int sx, int sy, int sz);
    void countGolem();
    void countPopulation();
    void updateAggressors();
    void updateDoors();
    bool isDoor(int x, int y, int z);
    void calcInfo();

    std::vector<std::shared_ptr<DoorInfo> > doorInfos;
    VillagePos accCenter, center;
    int radius = 0;
    int stableSince = 0;
    int _tick = 0;
    int populationSize = 0;
    int noBreedTimer = 0;
    int golemCount = 0;

    std::map<std::string, int> playerStanding;

    struct Aggressor { int mobId; int timeStamp; };
    std::vector<Aggressor> aggressors;
};

#endif
