
#ifndef MCPSP_LEVELGEN_MINE_SHAFT_FEATURE_H
#define MCPSP_LEVELGEN_MINE_SHAFT_FEATURE_H

#include "world/level/levelgen/structure/structure_feature.h"

namespace structure {

class MineShaftFeature : public StructureFeature {
public:
    MineShaftFeature();
protected:
    virtual bool isFeatureChunk(int x, int z, bool bIsSuperflat = false);
    virtual StructureStart* createStructureStart(int x, int z);
};

class MineShaftStart : public StructureStart {
public:
    MineShaftStart(Level* level, Random* random, int chunkX, int chunkZ);
};

}

#endif
