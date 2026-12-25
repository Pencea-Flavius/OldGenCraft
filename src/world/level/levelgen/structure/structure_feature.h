
#ifndef MCPSP_LEVELGEN_STRUCTURE_FEATURE_H
#define MCPSP_LEVELGEN_STRUCTURE_FEATURE_H

#include "world/level/levelgen/structure/structure_start.h"

#include <map>

namespace structure {

class LargeFeature {
protected:
    int radius;
    Random* random;
    Level* level;

public:
    LargeFeature();
    virtual ~LargeFeature();

    virtual void apply(Level* level, int xOffs, int zOffs);

protected:
    virtual void addFeature(Level* level, int x, int z, int xOffs, int zOffs) {}
};

class StructureFeature : public LargeFeature {
public:

    enum EFeatureTypes {
        eFeature_Mineshaft,
        eFeature_NetherBridge,
        eFeature_Temples,
        eFeature_Stronghold,
        eFeature_Village,
    };

protected:
    std::map<long long, StructureStart*> cachedStructures;

public:
    virtual ~StructureFeature();
    virtual void addFeature(Level* level, int x, int z, int xOffs, int zOffs);
    bool postProcess(Level* level, Random* random, int chunkX, int chunkZ);
    bool isIntersection(int cellX, int cellZ);
    bool isInsideFeature(int cellX, int cellY, int cellZ);

    bool getNearestGeneratedFeature(Level* level, int cellX, int cellY, int cellZ, int* outX, int* outY, int* outZ);

protected:

    virtual bool getGuesstimatedFeaturePositions(std::vector<int>* xyz) { return false; }
    virtual bool isFeatureChunk(int x, int z, bool bIsSuperflat = false) = 0;
    virtual StructureStart* createStructureStart(int x, int z) = 0;
};

static inline long long chunkPosHash(int x, int z) {
    return (long long)(unsigned int)x | ((long long)(unsigned int)z << 32);
}

}

#endif
