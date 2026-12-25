
#ifndef MCPSP_LEVELGEN_STRUCTURE_PIECE_H
#define MCPSP_LEVELGEN_STRUCTURE_PIECE_H

#include "world/level/levelgen/structure/structure_level.h"
#include "world/level/levelgen/structure/bounding_box.h"
#include "world/item/item_instance.h"

#include <list>
#include <vector>

class Container;

namespace structure {

struct WeighedTreasure {
    ItemInstance item;
    int minCount, maxCount, randomWeight;
    WeighedTreasure(int itemId, int auxValue, int minCount, int maxCount, int weight)
        : item((short)itemId, 1, (short)auxValue), minCount(minCount), maxCount(maxCount), randomWeight(weight) {}
    WeighedTreasure(const ItemInstance& item, int minCount, int maxCount, int weight)
        : item(item), minCount(minCount), maxCount(maxCount), randomWeight(weight) {}
};
typedef std::vector<WeighedTreasure*> WeighedTreasureArray;

class StructurePiece {
public:

    class BlockSelector {
    protected:
        int nextId;
        int nextData;
    public:
        BlockSelector() : nextId(0), nextData(0) {}
        virtual ~BlockSelector() {}
        virtual void next(Random* random, int worldX, int worldY, int worldZ, bool isEdge) {}
        virtual int getNextId() { return nextId; }
        virtual int getNextData() { return nextData; }
    };

    BoundingBox* boundingBox;

protected:
    int orientation;
    int genDepth;
    StructurePiece(int genDepth);

public:
    virtual ~StructurePiece();
    virtual void addChildren(StructurePiece* startPiece, std::list<StructurePiece*>* pieces, Random* random);
    virtual bool postProcess(Level* level, Random* random, BoundingBox* chunkBB) = 0;
    virtual BoundingBox* getBoundingBox();
    int getGenDepth();

    bool isInChunk(int chunkX, int chunkZ);
    static StructurePiece* findCollisionPiece(std::list<StructurePiece*>* pieces, BoundingBox* box);

    virtual void getLocatorPosition(int* x, int* y, int* z);

protected:
    bool edgesLiquid(Level* level, BoundingBox* chunkBB);

public:
    int getWorldX(int x, int z);
    int getWorldY(int y);
    int getWorldZ(int x, int z);
    int getOrientationData(int tile, int data);
    virtual void placeBlock(Level* level, int block, int data, int x, int y, int z, BoundingBox* chunkBB);

    virtual int getBlock(Level* level, int x, int y, int z, BoundingBox* chunkBB);
    virtual void generateAirBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1);
    virtual void generateBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1,
                             int edgeTile, int fillTile, bool skipAir);
    virtual void generateBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1,
                             int edgeTile, int edgeData, int fillTile, int fillData, bool skipAir);
    virtual void generateBox(Level* level, BoundingBox* chunkBB, BoundingBox* boxBB, int edgeTile, int fillTile, bool skipAir);
    virtual void generateBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1,
                             bool skipAir, Random* random, BlockSelector* selector);
    virtual void generateBox(Level* level, BoundingBox* chunkBB, BoundingBox* boxBB, bool skipAir, Random* random,
                             BlockSelector* selector);
    virtual void generateMaybeBox(Level* level, BoundingBox* chunkBB, Random* random, float probability,
                                  int x0, int y0, int z0, int x1, int y1, int z1, int edgeTile, int fillTile, bool skipAir);
    virtual void maybeGenerateBlock(Level* level, BoundingBox* chunkBB, Random* random, float probability,
                                    int x, int y, int z, int tile, int data);
    virtual void generateUpperHalfSphere(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0,
                                         int x1, int y1, int z1, int fillTile, bool skipAir);
    virtual void generateAirColumnUp(Level* level, int x, int startY, int z, BoundingBox* chunkBB);
    virtual void fillColumnDown(Level* level, int tile, int tileData, int x, int startY, int z, BoundingBox* chunkBB);
    virtual bool createChest(Level* level, BoundingBox* chunkBB, Random* random, int x, int y, int z,
                             const WeighedTreasureArray& treasure, int numRolls);
    virtual bool createDispenser(Level* level, BoundingBox* chunkBB, Random* random, int x, int y, int z,
                                 int facing, const WeighedTreasureArray& items, int numRolls);

protected:
    void createDoor(Level* level, BoundingBox* chunkBB, Random* random, int x, int y, int z, int orientation);
};

void addChestItems(Random* random, const WeighedTreasureArray& items, ::Container* dest, int numRolls);

WeighedTreasureArray addToTreasure(const WeighedTreasureArray& items, WeighedTreasure* extra);

WeighedTreasure* enchantedBookForRandomTreasure(Random* random, int minCount = 1, int maxCount = 1, int weight = 1);

}

#endif
