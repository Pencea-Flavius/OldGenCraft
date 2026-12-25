#include "world/level/levelgen/structure/random_scattered_feature.h"
#include "world/level/levelgen/structure/scattered_feature_pieces.h"
#include "world/level/levelgen/tutorial_rules.h"
#include "world/level/levelgen/biome_colours.h"
#include "world/level/storage/level_storage.h"
#include "world/level/world.h"

namespace structure {

const int RandomScatteredLargeFeature::allowedBiomes[4] = {
    Biome::desert, Biome::desertHills, Biome::jungle, Biome::swampland
};

RandomScatteredLargeFeature::RandomScatteredLargeFeature() {}

bool RandomScatteredLargeFeature::isFeatureChunk(int x, int z, bool) {
    int featureSpacing = 32;
    int minFeatureSeparation = 8;

    int xx = x;
    int zz = z;
    if (x < 0) x -= featureSpacing - 1;
    if (z < 0) z -= featureSpacing - 1;

    int xCenterFeatureChunk = x / featureSpacing;
    int zCenterFeatureChunk = z / featureSpacing;
    Random* r = level->getRandomFor(xCenterFeatureChunk, zCenterFeatureChunk, 14357617);
    xCenterFeatureChunk *= featureSpacing;
    zCenterFeatureChunk *= featureSpacing;
    xCenterFeatureChunk += r->nextInt(featureSpacing - minFeatureSeparation);
    zCenterFeatureChunk += r->nextInt(featureSpacing - minFeatureSeparation);
    x = xx;
    z = zz;

    bool forcePlacement = tutorial::isFeatureChunk(x, z, tutorial::FEATURE_TEMPLES);
    if (forcePlacement || (x == xCenterFeatureChunk && z == zCenterFeatureChunk)) {
        bool biomeOk = level->getBiomeSource()->containsOnly(x * 16 + 8, z * 16 + 8, 0, allowedBiomes, 4);
        if (biomeOk) return true;
    }
    return false;
}

StructureStart* RandomScatteredLargeFeature::createStructureStart(int x, int z) {
    return new ScatteredFeatureStart(level, random, x, z);
}

RandomScatteredLargeFeature::ScatteredFeatureStart::ScatteredFeatureStart(Level* level, Random* random, int chunkX, int chunkZ) {
    if (level->getBiome(chunkX * 16 + 8, chunkZ * 16 + 8) == Biome::jungle) {
        ScatteredFeaturePieces::JunglePyramidPiece* startRoom = new ScatteredFeaturePieces::JunglePyramidPiece(random, chunkX * 16, chunkZ * 16);
        pieces.push_back(startRoom);
    } else if (level->getBiome(chunkX * 16 + 8, chunkZ * 16 + 8) == Biome::swampland) {
        pieces.push_back(new ScatteredFeaturePieces::SwamplandHutPiece(random, chunkX * 16, chunkZ * 16));
    } else {
        ScatteredFeaturePieces::DesertPyramidPiece* startRoom = new ScatteredFeaturePieces::DesertPyramidPiece(random, chunkX * 16, chunkZ * 16);
        pieces.push_back(startRoom);
    }
    calculateBoundingBox();
}

bool insideWitchHut(const ::World* w, int x, int y, int z) {

    if ((x & 15) > 8 || (z & 15) > 8 || worldBiomeAt(w, x, z) != LCE_BIOME_SWAMPLAND) return false;
    if (worldBlock(w, x, y - 1, z) != BLOCK_PLANKS || worldData(w, x, y - 1, z) != PLANK_SPRUCE) return false;
    const int cx = x >> 4, cz = z >> 4;
    const int cellX = cx >> 5, cellZ = cz >> 5;
    static Random r;
    r.setSeed((long long)((unsigned long long)cellX * 341873128712ULL + (unsigned long long)cellZ * 132897987541ULL) +
              LevelStorage::getActiveSeed() + 14357617);
    const int fx = cellX * 32 + r.nextInt(32 - 8), fz = cellZ * 32 + r.nextInt(32 - 8);
    return cx == fx && cz == fz;
}

}
