#include "world/level/levelgen/structure/village_feature.h"
#include "world/level/levelgen/structure/village_pieces.h"

namespace structure {

const int VillageFeature::allowedBiomes[2] = { Biome::plains, Biome::desert };

VillageFeature::VillageFeature(int villageSizeModifier, int iXZSize)
    : villageSizeModifier(villageSizeModifier), m_iXZSize(iXZSize) {
    static bool s_static = false;
    if (!s_static) { VillagePieces::Smithy::staticCtor(); s_static = true; }
}

bool VillageFeature::isFeatureChunk(int x, int z, bool bIsSuperflat) {
    int townSpacing;

    if (bIsSuperflat) townSpacing = 32;
    else townSpacing = 16;

    int minTownSeparation = 8;

    int xx = x;
    int zz = z;
    if (x < 0) x -= townSpacing - 1;
    if (z < 0) z -= townSpacing - 1;

    int xCenterTownChunk = x / townSpacing;
    int zCenterTownChunk = z / townSpacing;
    Random* r = level->getRandomFor(xCenterTownChunk, zCenterTownChunk, 10387312);
    xCenterTownChunk *= townSpacing;
    zCenterTownChunk *= townSpacing;
    xCenterTownChunk += r->nextInt(townSpacing - minTownSeparation);
    zCenterTownChunk += r->nextInt(townSpacing - minTownSeparation);
    x = xx;
    z = zz;

    if (x == xCenterTownChunk && z == zCenterTownChunk) {
        bool biomeOk = level->getBiomeSource()->containsOnly(x * 16 + 8, z * 16 + 8, 0, allowedBiomes, 2);
        if (biomeOk) return true;
    }
    return false;
}

StructureStart* VillageFeature::createStructureStart(int x, int z) {
    return new VillageStart(level, random, x, z, villageSizeModifier, m_iXZSize);
}

VillageFeature::VillageStart::VillageStart(Level* level, Random* random, int chunkX, int chunkZ, int villageSizeModifier, int) {
    std::list<VillagePieces::PieceWeight*>* pieceSet = VillagePieces::createPieceSet(random, villageSizeModifier);

    VillagePieces::StartPiece* startRoom = new VillagePieces::StartPiece(level->getBiomeSource(), 0, random, (chunkX << 4) + 2, (chunkZ << 4) + 2, pieceSet, villageSizeModifier, level);
    pieces.push_back(startRoom);
    startRoom->addChildren(startRoom, &pieces, random);

    std::vector<StructurePiece*>* pendingRoads = &startRoom->pendingRoads;
    std::vector<StructurePiece*>* pendingHouses = &startRoom->pendingHouses;
    while (!pendingRoads->empty() || !pendingHouses->empty()) {

        if (pendingRoads->empty()) {
            int pos = random->nextInt((int)pendingHouses->size());
            std::vector<StructurePiece*>::iterator it = pendingHouses->begin() + pos;
            StructurePiece* structurePiece = *it;
            pendingHouses->erase(it);
            structurePiece->addChildren(startRoom, &pieces, random);
        } else {
            int pos = random->nextInt((int)pendingRoads->size());
            std::vector<StructurePiece*>::iterator it = pendingRoads->begin() + pos;
            StructurePiece* structurePiece = *it;
            pendingRoads->erase(it);
            structurePiece->addChildren(startRoom, &pieces, random);
        }
    }

    calculateBoundingBox();

}

}
