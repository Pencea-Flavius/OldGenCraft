
#ifndef MCPSP_LEVELGEN_STRUCTURE_START_H
#define MCPSP_LEVELGEN_STRUCTURE_START_H

#include "world/level/levelgen/structure/structure_piece.h"

namespace structure {

class StructureStart {
protected:
    std::list<StructurePiece*> pieces;
    BoundingBox* boundingBox;
    StructureStart();

public:
    virtual ~StructureStart();
    BoundingBox* getBoundingBox();
    std::list<StructurePiece*>* getPieces();

    void postProcess(Level* level, Random* random, BoundingBox* chunkBB);

protected:
    void calculateBoundingBox();
    void moveBelowSeaLevel(Level* level, Random* random, int offset);
    void moveInsideHeights(Level* level, Random* random, int lowestAllowed, int highestAllowed);

public:
    virtual bool isValid();
};

}

#endif
