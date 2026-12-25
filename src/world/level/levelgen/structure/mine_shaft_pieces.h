
#ifndef MCPSP_LEVELGEN_MINE_SHAFT_PIECES_H
#define MCPSP_LEVELGEN_MINE_SHAFT_PIECES_H

#include "world/level/levelgen/structure/structure_piece.h"

namespace structure {
class MineShaftPieces
{
private:
	static const int DEFAULT_SHAFT_WIDTH = 3;
	static const int DEFAULT_SHAFT_HEIGHT = 3;
	static const int DEFAULT_SHAFT_LENGTH = 5;

	static const int MAX_DEPTH = 8;

	static StructurePiece *createRandomShaftPiece(std::list<StructurePiece *> *pieces, Random *random, int footX, int footY, int footZ, int direction, int genDepth);
	static StructurePiece *generateAndAddPiece(StructurePiece *startPiece, std::list<StructurePiece *> *pieces, Random *random, int footX, int footY, int footZ, int direction, int depth);

public:
	class MineShaftRoom : public StructurePiece
	{
	private:
		std::list<BoundingBox *> childEntranceBoxes;

	public:
		MineShaftRoom(int genDepth, Random *random, int west, int north);
		~MineShaftRoom();

		virtual void addChildren(StructurePiece *startPiece, std::list<StructurePiece *> *pieces, Random *random);
		virtual bool postProcess(Level *level, Random *random, BoundingBox *chunkBB);
	};

	class MineShaftCorridor : public StructurePiece
	{
	private:
		bool hasRails;
		bool spiderCorridor;
		bool hasPlacedSpider;
		int numSections;

		bool createCart(Level *level, BoundingBox *chunkBB, Random *random, int x, int y, int z, const WeighedTreasureArray &treasure, int numRolls);

	public:
		MineShaftCorridor(int genDepth, Random *random, BoundingBox *corridorBox, int direction);

		static BoundingBox *findCorridorSize(std::list<StructurePiece *> *pieces, Random *random, int footX, int footY, int footZ, int direction);
		virtual void addChildren(StructurePiece *startPiece, std::list<StructurePiece *> *pieces, Random *random);
		virtual bool postProcess(Level *level, Random *random, BoundingBox *chunkBB);
	};

	class MineShaftCrossing : public StructurePiece
	{
	private:
		const int direction;
		const bool isTwoFloored;

	public:
		MineShaftCrossing(int genDepth, Random *random, BoundingBox *crossingBox, int direction);

		static BoundingBox *findCrossing(std::list<StructurePiece *> *pieces, Random *random, int footX, int footY, int footZ, int direction);
		virtual void addChildren(StructurePiece *startPiece, std::list<StructurePiece *> *pieces, Random *random);
		virtual bool postProcess(Level *level, Random *random, BoundingBox *chunkBB);
	};

	class MineShaftStairs : public StructurePiece
	{
	public:
		MineShaftStairs(int genDepth, Random *random, BoundingBox *stairsBox, int direction);

		static BoundingBox *findStairs(std::list<StructurePiece *> *pieces, Random *random, int footX, int footY, int footZ, int direction);
		virtual void addChildren(StructurePiece *startPiece, std::list<StructurePiece *> *pieces, Random *random);
		virtual bool postProcess(Level *level, Random *random, BoundingBox *chunkBB);

	};

private:
	static WeighedTreasureArray smallTreasureItems;

public:
	static void staticCtor();

};

}

#endif
