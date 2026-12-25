#include "world/level/levelgen/structure/mine_shaft_feature.h"
#include "world/level/levelgen/structure/mine_shaft_pieces.h"

#include <algorithm>
#include <cstdlib>

namespace structure {

MineShaftFeature::MineShaftFeature() {
    static bool s_static = false;
    if (!s_static) { MineShaftPieces::staticCtor(); s_static = true; }
}

bool MineShaftFeature::isFeatureChunk(int x, int z, bool) {

    return random->nextInt(100) == 0 && random->nextInt(80) < std::max(std::abs(x), std::abs(z));
}

StructureStart* MineShaftFeature::createStructureStart(int x, int z) {
    return new MineShaftStart(level, random, x, z);
}

MineShaftStart::MineShaftStart(Level* level, Random* random, int chunkX, int chunkZ) {
    MineShaftPieces::MineShaftRoom* mineShaftRoom = new MineShaftPieces::MineShaftRoom(0, random, (chunkX << 4) + 2, (chunkZ << 4) + 2);
    pieces.push_back(mineShaftRoom);
    mineShaftRoom->addChildren(mineShaftRoom, &pieces, random);

    calculateBoundingBox();
    moveBelowSeaLevel(level, random, 10);
}

}
