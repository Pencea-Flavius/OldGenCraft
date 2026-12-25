
#ifndef MCPSP_LEVELGEN_NETHER_BRIDGE_FEATURE_H
#define MCPSP_LEVELGEN_NETHER_BRIDGE_FEATURE_H

#include "world/level/levelgen/structure/structure_feature.h"

namespace structure {

struct MobSpawnerData { int mobId, weight, minCount, maxCount; };

class NetherBridgeFeature : public StructureFeature {
    std::vector<MobSpawnerData> bridgeEnemies;
    bool isSpotSelected;
    int fortressX, fortressZ;

public:
    NetherBridgeFeature();
    const std::vector<MobSpawnerData>& getBridgeEnemies() const { return bridgeEnemies; }
    void clearCachedBuildings();

protected:
    virtual bool isFeatureChunk(int x, int z, bool bIsSuperflat = false);
    virtual StructureStart* createStructureStart(int x, int z);

public:
    class NetherBridgeStart : public StructureStart {
    public:
        NetherBridgeStart(Level* level, Random* random, int chunkX, int chunkZ);
    };
};

}

#endif
