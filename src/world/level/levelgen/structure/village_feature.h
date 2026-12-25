
#ifndef MCPSP_LEVELGEN_VILLAGE_FEATURE_H
#define MCPSP_LEVELGEN_VILLAGE_FEATURE_H

#include "world/level/levelgen/structure/structure_feature.h"

namespace structure {

class VillageFeature : public StructureFeature {
    const int villageSizeModifier;
public:
    static const int allowedBiomes[2];
    VillageFeature(int villageSizeModifier, int iXZSize);

protected:
    virtual bool isFeatureChunk(int x, int z, bool bIsSuperflat = false);
    virtual StructureStart* createStructureStart(int x, int z);

private:

    class VillageStart : public StructureStart {
    public:
        VillageStart(Level* level, Random* random, int chunkX, int chunkZ, int villageSizeModifier, int iXZSize);
    };

    int m_iXZSize;
};

}

#endif
