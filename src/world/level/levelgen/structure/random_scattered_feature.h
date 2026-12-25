
#ifndef MCPSP_LEVELGEN_RANDOM_SCATTERED_FEATURE_H
#define MCPSP_LEVELGEN_RANDOM_SCATTERED_FEATURE_H

#include "world/level/levelgen/structure/structure_feature.h"

namespace structure {

class RandomScatteredLargeFeature : public StructureFeature {
public:
    static const int allowedBiomes[4];
    RandomScatteredLargeFeature();
protected:
    virtual bool isFeatureChunk(int x, int z, bool bIsSuperflat = false);
    virtual StructureStart* createStructureStart(int x, int z);

public:
    class ScatteredFeatureStart : public StructureStart {
    public:
        ScatteredFeatureStart(Level* level, Random* random, int chunkX, int chunkZ);
    };
};

bool insideWitchHut(const struct ::World* w, int x, int y, int z);

}

#endif
