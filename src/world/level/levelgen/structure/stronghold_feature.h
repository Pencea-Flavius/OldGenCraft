
#ifndef MCPSP_LEVELGEN_STRONGHOLD_FEATURE_H
#define MCPSP_LEVELGEN_STRONGHOLD_FEATURE_H

#include "world/level/levelgen/structure/structure_feature.h"

namespace structure {

class StrongholdFeature : public StructureFeature {
    static const int allowedBiomes[13];
    bool isSpotSelected;
    static const int strongholdPos_length = 1;
    bool hasPos[strongholdPos_length];
    int posX[strongholdPos_length], posZ[strongholdPos_length];

    bool hasTerrainFeature;
    int terrainFeatureX, terrainFeatureZ;

public:
    StrongholdFeature();

    bool terrainFeaturePosition(Level* level, int* chunkX, int* chunkZ);

protected:
    virtual bool isFeatureChunk(int x, int z, bool bIsSuperflat = false);
    virtual bool getGuesstimatedFeaturePositions(std::vector<int>* xyz);
    virtual StructureStart* createStructureStart(int x, int z);

private:
    class StrongholdStart : public StructureStart {
    public:
        StrongholdStart(Level* level, Random* random, int chunkX, int chunkZ);
    };
};

}

#endif
