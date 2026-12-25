#include "world/level/levelgen/structure/nether_bridge_feature.h"
#include "world/level/levelgen/structure/nether_bridge_pieces.h"
#include "world/entity/entity_types.h"

namespace structure {

NetherBridgeFeature::NetherBridgeFeature() : isSpotSelected(false), fortressX(0), fortressZ(0) {
    const MobSpawnerData blaze     = { EntityTypes::IdBlaze,     10, 2, 3 };
    const MobSpawnerData pigZombie = { EntityTypes::IdPigZombie, 10, 4, 4 };
    const MobSpawnerData lavaSlime = { EntityTypes::IdLavaSlime,  3, 4, 4 };

    const MobSpawnerData witherSkeleton = { EntityTypes::IdWitherSkeleton, 8, 4, 4 };
    const MobSpawnerData skeleton       = { EntityTypes::IdSkeleton,       2, 4, 4 };
    bridgeEnemies.push_back(blaze);
    bridgeEnemies.push_back(pigZombie);
    bridgeEnemies.push_back(lavaSlime);
    bridgeEnemies.push_back(witherSkeleton);
    bridgeEnemies.push_back(skeleton);
}

bool NetherBridgeFeature::isFeatureChunk(int x, int z, bool) {

    if (!isSpotSelected) {

        random->setSeed(level->getSeed());
        random->nextInt();

        int chunk = random->nextInt(49);
        fortressX = chunk % 7;
        fortressZ = chunk / 7;
        isSpotSelected = true;
    }

    return x == fortressX && z == fortressZ;
}

StructureStart* NetherBridgeFeature::createStructureStart(int x, int z) {
    return new NetherBridgeStart(level, random, x, z);
}

void NetherBridgeFeature::clearCachedBuildings() {
    for (std::map<long long, StructureStart*>::iterator it = cachedStructures.begin(); it != cachedStructures.end(); ++it)
        delete it->second;
    cachedStructures.clear();
}

NetherBridgeFeature::NetherBridgeStart::NetherBridgeStart(Level* level, Random* random, int chunkX, int chunkZ) {
    NetherBridgePieces::StartPiece* start =
        new NetherBridgePieces::StartPiece(random, (chunkX << 4) + 2, (chunkZ << 4) + 2, level);
    pieces.push_back(start);
    start->addChildren(start, &pieces, random);

    std::vector<StructurePiece*>* pendingChildren = &start->pendingChildren;
    while (!pendingChildren->empty()) {
        int pos = random->nextInt((int)pendingChildren->size());
        std::vector<StructurePiece*>::iterator it = pendingChildren->begin() + pos;
        StructurePiece* structurePiece = *it;
        pendingChildren->erase(it);
        structurePiece->addChildren(start, &pieces, random);
    }

    calculateBoundingBox();
    moveInsideHeights(level, random, 48, 70);
}

}
