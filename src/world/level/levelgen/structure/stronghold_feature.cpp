#include "world/level/levelgen/structure/stronghold_feature.h"
#include "world/level/levelgen/structure/stronghold_pieces.h"

#include <cmath>

namespace structure {

static const int MAX_STRONGHOLD_ATTEMPTS = 10;
static const double PI = 3.141592653589793;

const int StrongholdFeature::allowedBiomes[13] = {
    Biome::desert, Biome::forest, Biome::extremeHills, Biome::swampland, Biome::taiga,
    Biome::iceFlats, Biome::iceMountains, Biome::desertHills, Biome::forestHills,
    Biome::smallerExtremeHills, Biome::taigaHills, Biome::jungle, Biome::jungleHills,
};

StrongholdFeature::StrongholdFeature()
    : isSpotSelected(false), hasTerrainFeature(false), terrainFeatureX(0), terrainFeatureZ(0) {
    for (int i = 0; i < strongholdPos_length; i++) hasPos[i] = false;

    StrongholdPieces::hasStrongholdEndPortal = false;
    StrongholdPieces::hasEndPortalFeature = false;
}

bool StrongholdFeature::terrainFeaturePosition(Level* lvl, int* chunkX, int* chunkZ) {
    if (!isSpotSelected) {
        Level* const was = level;
        level = lvl;
        isFeatureChunk(0, 0);
        level = was;
    }
    if (!hasTerrainFeature) return false;
    *chunkX = terrainFeatureX;
    *chunkZ = terrainFeatureZ;
    return true;
}

static long long javaRound(double d) { return (long long)std::floor(d + 0.5); }

bool StrongholdFeature::isFeatureChunk(int x, int z, bool) {
    if (!isSpotSelected) {
        Random random;
        random.setSeed(level->getSeed());
        double angle = random.nextDoubleExact() * PI * 2.0;

        bool hasFoundValidPos = false;
        int findAttempts = 0;
        do {
            for (int i = 0; i < strongholdPos_length; i++) {

                double dist = (1.25 + random.nextDoubleExact()) * (3 + random.nextInt(4));

                int selectedX = (int)javaRound(std::cos(angle) * dist);
                int selectedZ = (int)javaRound(std::sin(angle) * dist);

                int px, pz;
                if (level->getBiomeSource()->findBiome((selectedX << 4) + 8, (selectedZ << 4) + 8, 7 << 4,
                                                       allowedBiomes, 13, &random, &px, &pz)) {
                    selectedX = px >> 4;
                    selectedZ = pz >> 4;

                    if (!hasTerrainFeature) {
                        hasTerrainFeature = true;
                        terrainFeatureX = selectedX;
                        terrainFeatureZ = selectedZ;
                    }
                    hasFoundValidPos = true;
                }

                hasPos[i] = true;
                posX[i] = selectedX;
                posZ[i] = selectedZ;

                angle += PI * 2.0 / (double)strongholdPos_length;
            }

            ++findAttempts;
        } while (!hasFoundValidPos && findAttempts < MAX_STRONGHOLD_ATTEMPTS);

        if (!hasFoundValidPos && !hasTerrainFeature) {
            hasTerrainFeature = true;
            terrainFeatureX = posX[0];
            terrainFeatureZ = posZ[0];
        }

        isSpotSelected = true;
    }

    for (int i = 0; i < strongholdPos_length; i++)
        if (hasPos[i] && x == posX[i] && z == posZ[i]) return true;
    return false;
}

bool StrongholdFeature::getGuesstimatedFeaturePositions(std::vector<int>* xyz) {
    for (int i = 0; i < strongholdPos_length; i++) {
        if (!hasPos[i]) continue;

        xyz->push_back((posX[i] << 4) + 8);
        xyz->push_back(64);
        xyz->push_back((posZ[i] << 4) + 8);
    }
    return true;
}

StructureStart* StrongholdFeature::createStructureStart(int x, int z) {
    StrongholdStart* start = new StrongholdStart(level, random, x, z);

    while (start->getPieces()->empty() ||
           ((StrongholdPieces::StartPiece*)start->getPieces()->front())->portalRoomPiece == NULL) {
        delete start;

        start = new StrongholdStart(level, random, x, z);
    }
    return start;
}

StrongholdFeature::StrongholdStart::StrongholdStart(Level* level, Random* random, int chunkX, int chunkZ) {
    StrongholdPieces::resetPieces();

    StrongholdPieces::StartPiece* startRoom = new StrongholdPieces::StartPiece(0, random, (chunkX << 4) + 2, (chunkZ << 4) + 2, level);
    pieces.push_back(startRoom);
    startRoom->addChildren(startRoom, &pieces, random);

    std::vector<StructurePiece*>* pendingChildren = &startRoom->pendingChildren;
    while (!pendingChildren->empty()) {
        int pos = random->nextInt((int)pendingChildren->size());
        std::vector<StructurePiece*>::iterator it = pendingChildren->begin() + pos;
        StructurePiece* structurePiece = *it;
        pendingChildren->erase(it);
        structurePiece->addChildren(startRoom, &pieces, random);
    }

    calculateBoundingBox();
    moveBelowSeaLevel(level, random, 10);
}

}
