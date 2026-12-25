
#include "world/level/levelgen/structure/structure_piece.h"
#include "world/level/level.h"
#include "world/level/tile/entity/tile_entity.h"
#include "world/level/tile/entity/chest_tile_entity.h"
#include "world/level/tile/entity/dispenser_tile_entity.h"
#include "world/item/enchanted_book_item.h"
#include "world/item/item_instance.h"
#include "world/item/tile_item.h"
#include "world/Container.h"

namespace structure {

const int Direction::DIRECTION_OPPOSITE[4] = { Direction::NORTH, Direction::EAST, Direction::SOUTH, Direction::WEST };
const int Direction::STEP_X[4] = { 0, -1, 0, 1 };
const int Direction::STEP_Z[4] = { 1, 0, -1, 0 };
const int Facing::OPPOSITE_FACING[6] = { Facing::UP, Facing::DOWN, Facing::SOUTH, Facing::NORTH, Facing::EAST, Facing::WEST };

TileEntity* Level::getTileEntity(int x, int y, int z) { return ::g_level.getTileEntity(x, y, z); }

StructurePiece::StructurePiece(int genDepth) : boundingBox(0), orientation(Direction::UNDEFINED), genDepth(genDepth) {}

StructurePiece::~StructurePiece() { delete boundingBox; }

void StructurePiece::addChildren(StructurePiece*, std::list<StructurePiece*>*, Random*) {}

BoundingBox* StructurePiece::getBoundingBox() { return boundingBox; }

int StructurePiece::getGenDepth() { return genDepth; }

bool StructurePiece::isInChunk(int chunkX, int chunkZ) {
    int cx = chunkX << 4;
    int cz = chunkZ << 4;
    return boundingBox->intersects(cx, cz, cx + 15, cz + 15);
}

StructurePiece* StructurePiece::findCollisionPiece(std::list<StructurePiece*>* pieces, BoundingBox* box) {
    for (std::list<StructurePiece*>::iterator it = pieces->begin(); it != pieces->end(); ++it) {
        StructurePiece* piece = *it;
        if (piece->getBoundingBox() != 0 && piece->getBoundingBox()->intersects(box)) return piece;
    }
    return 0;
}

void StructurePiece::getLocatorPosition(int* x, int* y, int* z) {
    *x = boundingBox->getXCenter();
    *y = boundingBox->getYCenter();
    *z = boundingBox->getZCenter();
}

bool StructurePiece::edgesLiquid(Level* level, BoundingBox* chunkBB) {
    int x0 = boundingBox->x0 - 1 > chunkBB->x0 ? boundingBox->x0 - 1 : chunkBB->x0;
    int y0 = boundingBox->y0 - 1 > chunkBB->y0 ? boundingBox->y0 - 1 : chunkBB->y0;
    int z0 = boundingBox->z0 - 1 > chunkBB->z0 ? boundingBox->z0 - 1 : chunkBB->z0;
    int x1 = boundingBox->x1 + 1 < chunkBB->x1 ? boundingBox->x1 + 1 : chunkBB->x1;
    int y1 = boundingBox->y1 + 1 < chunkBB->y1 ? boundingBox->y1 + 1 : chunkBB->y1;
    int z1 = boundingBox->z1 + 1 < chunkBB->z1 ? boundingBox->z1 + 1 : chunkBB->z1;

    for (int x = x0; x <= x1; x++)
        for (int z = z0; z <= z1; z++) {
            if (level->getTile(x, y0, z) > 0 && level->isLiquid(x, y0, z)) return true;
            if (level->getTile(x, y1, z) > 0 && level->isLiquid(x, y1, z)) return true;
        }

    for (int x = x0; x <= x1; x++)
        for (int y = y0; y <= y1; y++) {
            if (level->getTile(x, y, z0) > 0 && level->isLiquid(x, y, z0)) return true;
            if (level->getTile(x, y, z1) > 0 && level->isLiquid(x, y, z1)) return true;
        }

    for (int z = z0; z <= z1; z++)
        for (int y = y0; y <= y1; y++) {
            if (level->getTile(x0, y, z) > 0 && level->isLiquid(x0, y, z)) return true;
            if (level->getTile(x1, y, z) > 0 && level->isLiquid(x1, y, z)) return true;
        }
    return false;
}

int StructurePiece::getWorldX(int x, int z) {
    switch (orientation) {
    case Direction::NORTH:
    case Direction::SOUTH: return boundingBox->x0 + x;
    case Direction::WEST:  return boundingBox->x1 - z;
    case Direction::EAST:  return boundingBox->x0 + z;
    default:               return x;
    }
}

int StructurePiece::getWorldY(int y) {
    if (orientation == Direction::UNDEFINED) return y;
    return y + boundingBox->y0;
}

int StructurePiece::getWorldZ(int x, int z) {
    switch (orientation) {
    case Direction::NORTH: return boundingBox->z1 - z;
    case Direction::SOUTH: return boundingBox->z0 + z;
    case Direction::WEST:
    case Direction::EAST:  return boundingBox->z0 + x;
    default:               return z;
    }
}

int StructurePiece::getOrientationData(int tile, int data) {
    if (tile == Tile::rail_Id) {
        if (orientation == Direction::WEST || orientation == Direction::EAST) {
            if (data == RAIL_DIR_FLAT_X) return RAIL_DIR_FLAT_Z;
            else return RAIL_DIR_FLAT_X;
        }
    } else if (tile == Tile::door_wood_Id || tile == Tile::door_iron_Id) {
        if (orientation == Direction::SOUTH) {
            if (data == 0) return 2;
            if (data == 2) return 0;
        } else if (orientation == Direction::WEST) {

            return (data + 1) & 3;
        } else if (orientation == Direction::EAST) {

            return (data + 3) & 3;
        }
    } else if (tile == Tile::stairs_stone_Id || tile == Tile::stairs_wood_Id || tile == Tile::stairs_netherBricks_Id ||
               tile == Tile::stairs_stoneBrickSmooth_Id || tile == Tile::stairs_sandstone_Id || tile == BLOCK_STAIRS_SPRUCE) {
        if (orientation == Direction::SOUTH) {
            if (data == 2) return 3;
            if (data == 3) return 2;
        } else if (orientation == Direction::WEST) {
            if (data == 0) return 2;
            if (data == 1) return 3;
            if (data == 2) return 0;
            if (data == 3) return 1;
        } else if (orientation == Direction::EAST) {
            if (data == 0) return 2;
            if (data == 1) return 3;
            if (data == 2) return 1;
            if (data == 3) return 0;
        }
    } else if (tile == Tile::ladder_Id) {
        if (orientation == Direction::SOUTH) {
            if (data == Facing::NORTH) return Facing::SOUTH;
            if (data == Facing::SOUTH) return Facing::NORTH;
        } else if (orientation == Direction::WEST) {
            if (data == Facing::NORTH) return Facing::WEST;
            if (data == Facing::SOUTH) return Facing::EAST;
            if (data == Facing::WEST) return Facing::NORTH;
            if (data == Facing::EAST) return Facing::SOUTH;
        } else if (orientation == Direction::EAST) {
            if (data == Facing::NORTH) return Facing::EAST;
            if (data == Facing::SOUTH) return Facing::WEST;
            if (data == Facing::WEST) return Facing::NORTH;
            if (data == Facing::EAST) return Facing::SOUTH;
        }
    } else if (tile == Tile::button_Id) {
        if (orientation == Direction::SOUTH) {
            if (data == 3) return 4;
            if (data == 4) return 3;
        } else if (orientation == Direction::WEST) {
            if (data == 3) return 1;
            if (data == 4) return 2;
            if (data == 2) return 3;
            if (data == 1) return 4;
        } else if (orientation == Direction::EAST) {
            if (data == 3) return 2;
            if (data == 4) return 1;
            if (data == 2) return 3;
            if (data == 1) return 4;
        }
    } else if (tile == Tile::tripWireSource_Id || isDirectionalTile(tile)) {
        if (orientation == Direction::SOUTH) {
            if (data == Direction::SOUTH || data == Direction::NORTH) return Direction::DIRECTION_OPPOSITE[data];
        } else if (orientation == Direction::WEST) {
            if (data == Direction::NORTH) return Direction::WEST;
            if (data == Direction::SOUTH) return Direction::EAST;
            if (data == Direction::WEST) return Direction::NORTH;
            if (data == Direction::EAST) return Direction::SOUTH;
        } else if (orientation == Direction::EAST) {
            if (data == Direction::NORTH) return Direction::EAST;
            if (data == Direction::SOUTH) return Direction::WEST;
            if (data == Direction::WEST) return Direction::NORTH;
            if (data == Direction::EAST) return Direction::SOUTH;
        }
    } else if (tile == Tile::pistonBase_Id || tile == Tile::pistonStickyBase_Id || tile == Tile::lever_Id ||
               tile == Tile::dispenser_Id) {
        if (orientation == Direction::SOUTH) {
            if (data == Facing::NORTH || data == Facing::SOUTH) return Facing::OPPOSITE_FACING[data];
        } else if (orientation == Direction::WEST) {
            if (data == Facing::NORTH) return Facing::WEST;
            if (data == Facing::SOUTH) return Facing::EAST;
            if (data == Facing::WEST) return Facing::NORTH;
            if (data == Facing::EAST) return Facing::SOUTH;
        } else if (orientation == Direction::EAST) {
            if (data == Facing::NORTH) return Facing::EAST;
            if (data == Facing::SOUTH) return Facing::WEST;
            if (data == Facing::WEST) return Facing::NORTH;
            if (data == Facing::EAST) return Facing::SOUTH;
        }
    }
    return data;
}

void StructurePiece::placeBlock(Level* level, int block, int data, int x, int y, int z, BoundingBox* chunkBB) {
    int worldX = getWorldX(x, z);
    int worldY = getWorldY(y);
    int worldZ = getWorldZ(x, z);
    if (!chunkBB->isInside(worldX, worldY, worldZ)) return;

    if (worldY == 0) return;
    level->setTileAndDataNoUpdate(worldX, worldY, worldZ, block, data);
}

int StructurePiece::getBlock(Level* level, int x, int y, int z, BoundingBox* chunkBB) {
    int worldX = getWorldX(x, z);
    int worldY = getWorldY(y);
    int worldZ = getWorldZ(x, z);
    if (!chunkBB->isInside(worldX, worldY, worldZ)) return 0;
    return level->getTile(worldX, worldY, worldZ);
}

void StructurePiece::generateAirBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            for (int z = z0; z <= z1; z++)
                placeBlock(level, 0, 0, x, y, z, chunkBB);
}

void StructurePiece::generateBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1,
                                 int edgeTile, int fillTile, bool skipAir) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            for (int z = z0; z <= z1; z++) {
                if (skipAir && getBlock(level, x, y, z, chunkBB) == 0) continue;
                if (y == y0 || y == y1 || x == x0 || x == x1 || z == z0 || z == z1)
                    placeBlock(level, edgeTile, 0, x, y, z, chunkBB);
                else
                    placeBlock(level, fillTile, 0, x, y, z, chunkBB);
            }
}

void StructurePiece::generateBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1,
                                 int edgeTile, int edgeData, int fillTile, int fillData, bool skipAir) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            for (int z = z0; z <= z1; z++) {
                if (skipAir && getBlock(level, x, y, z, chunkBB) == 0) continue;
                if (y == y0 || y == y1 || x == x0 || x == x1 || z == z0 || z == z1)
                    placeBlock(level, edgeTile, edgeData, x, y, z, chunkBB);
                else
                    placeBlock(level, fillTile, fillData, x, y, z, chunkBB);
            }
}

void StructurePiece::generateBox(Level* level, BoundingBox* chunkBB, BoundingBox* boxBB, int edgeTile, int fillTile,
                                 bool skipAir) {
    generateBox(level, chunkBB, boxBB->x0, boxBB->y0, boxBB->z0, boxBB->x1, boxBB->y1, boxBB->z1, edgeTile, fillTile, skipAir);
}

void StructurePiece::generateBox(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0, int x1, int y1, int z1,
                                 bool skipAir, Random* random, BlockSelector* selector) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            for (int z = z0; z <= z1; z++) {
                if (skipAir && getBlock(level, x, y, z, chunkBB) == 0) continue;
                selector->next(random, x, y, z, y == y0 || y == y1 || x == x0 || x == x1 || z == z0 || z == z1);
                placeBlock(level, selector->getNextId(), selector->getNextData(), x, y, z, chunkBB);
            }
}

void StructurePiece::generateBox(Level* level, BoundingBox* chunkBB, BoundingBox* boxBB, bool skipAir, Random* random,
                                 BlockSelector* selector) {
    generateBox(level, chunkBB, boxBB->x0, boxBB->y0, boxBB->z0, boxBB->x1, boxBB->y1, boxBB->z1, skipAir, random, selector);
}

void StructurePiece::generateMaybeBox(Level* level, BoundingBox* chunkBB, Random* random, float probability,
                                      int x0, int y0, int z0, int x1, int y1, int z1, int edgeTile, int fillTile, bool skipAir) {
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++)
            for (int z = z0; z <= z1; z++) {
                if (random->nextFloat() > probability) continue;
                if (skipAir && getBlock(level, x, y, z, chunkBB) == 0) continue;
                if (y == y0 || y == y1 || x == x0 || x == x1 || z == z0 || z == z1)
                    placeBlock(level, edgeTile, 0, x, y, z, chunkBB);
                else
                    placeBlock(level, fillTile, 0, x, y, z, chunkBB);
            }
}

void StructurePiece::maybeGenerateBlock(Level* level, BoundingBox* chunkBB, Random* random, float probability,
                                        int x, int y, int z, int tile, int data) {
    if (random->nextFloat() < probability) placeBlock(level, tile, data, x, y, z, chunkBB);
}

void StructurePiece::generateUpperHalfSphere(Level* level, BoundingBox* chunkBB, int x0, int y0, int z0,
                                             int x1, int y1, int z1, int fillTile, bool skipAir) {
    float diagX = (float)(x1 - x0 + 1);
    float diagY = (float)(y1 - y0 + 1);
    float diagZ = (float)(z1 - z0 + 1);
    float cx = x0 + diagX / 2;
    float cz = z0 + diagZ / 2;
    for (int y = y0; y <= y1; y++) {
        float normalizedYDistance = (float)(y - y0) / diagY;
        for (int x = x0; x <= x1; x++) {
            float normalizedXDistance = (float)(x - cx) / (diagX * 0.5f);
            for (int z = z0; z <= z1; z++) {
                float normalizedZDistance = (float)(z - cz) / (diagZ * 0.5f);
                if (skipAir && getBlock(level, x, y, z, chunkBB) == 0) continue;
                float dist = (normalizedXDistance * normalizedXDistance) + (normalizedYDistance * normalizedYDistance) +
                             (normalizedZDistance * normalizedZDistance);
                if (dist <= 1.05f) placeBlock(level, fillTile, 0, x, y, z, chunkBB);
            }
        }
    }
}

void StructurePiece::generateAirColumnUp(Level* level, int x, int startY, int z, BoundingBox* chunkBB) {
    int worldX = getWorldX(x, z);
    int worldY = getWorldY(startY);
    int worldZ = getWorldZ(x, z);
    if (!chunkBB->isInside(worldX, worldY, worldZ)) return;
    while (!level->isEmptyTile(worldX, worldY, worldZ) && worldY < WORLD_H - 1) {
        level->setTileAndDataNoUpdate(worldX, worldY, worldZ, 0, 0);
        worldY++;
    }
}

void StructurePiece::fillColumnDown(Level* level, int tile, int tileData, int x, int startY, int z, BoundingBox* chunkBB) {
    int worldX = getWorldX(x, z);
    int worldY = getWorldY(startY);
    int worldZ = getWorldZ(x, z);
    if (!chunkBB->isInside(worldX, worldY, worldZ)) return;
    while ((level->isEmptyTile(worldX, worldY, worldZ) || level->isLiquid(worldX, worldY, worldZ)) && worldY > 1) {
        level->setTileAndDataNoUpdate(worldX, worldY, worldZ, tile, tileData);
        worldY--;
    }
}

bool StructurePiece::createChest(Level* level, BoundingBox* chunkBB, Random* random, int x, int y, int z,
                                 const WeighedTreasureArray& treasure, int numRolls) {
    int worldX = getWorldX(x, z);
    int worldY = getWorldY(y);
    int worldZ = getWorldZ(x, z);
    if (chunkBB->isInside(worldX, worldY, worldZ)) {
        if (level->getTile(worldX, worldY, worldZ) != Tile::chest_Id) {
            level->setTile(worldX, worldY, worldZ, Tile::chest_Id);

            TileEntity* te = level->getTileEntity(worldX, worldY, worldZ);
            if (te != 0 && te->type == TE_CHEST)
                addChestItems(random, treasure, &static_cast<ChestTileEntity*>(te)->container, numRolls);
            return true;
        }
    }
    return false;
}

bool StructurePiece::createDispenser(Level* level, BoundingBox* chunkBB, Random* random, int x, int y, int z,
                                     int facing, const WeighedTreasureArray& items, int numRolls) {
    int worldX = getWorldX(x, z);
    int worldY = getWorldY(y);
    int worldZ = getWorldZ(x, z);
    if (chunkBB->isInside(worldX, worldY, worldZ)) {
        if (level->getTile(worldX, worldY, worldZ) != Tile::dispenser_Id) {
            level->setTileAndData(worldX, worldY, worldZ, Tile::dispenser_Id, getOrientationData(Tile::dispenser_Id, facing));

            TileEntity* te = level->getTileEntity(worldX, worldY, worldZ);
            if (te != 0 && te->type == TE_TRAP)
                addChestItems(random, items, static_cast<DispenserTileEntity*>(te), numRolls);
            return true;
        }
    }
    return false;
}

void StructurePiece::createDoor(Level* level, BoundingBox* chunkBB, Random*, int x, int y, int z, int orientation) {
    int worldX = getWorldX(x, z);
    int worldY = getWorldY(y);
    int worldZ = getWorldZ(x, z);
    if (chunkBB->isInside(worldX, worldY, worldZ)) {

        doorPlaceTiles(level->w, worldX, worldY, worldZ, orientation, Tile::door_wood_Id);
        worldNotifyNeighborsChanged(level->w, worldX, worldY, worldZ);
        worldNotifyNeighborsChanged(level->w, worldX, worldY + 1, worldZ);
    }
}

static WeighedTreasure* getRandomItem(Random* random, const WeighedTreasureArray& items) {
    int totalWeight = 0;
    for (size_t i = 0; i < items.size(); i++) totalWeight += items[i]->randomWeight;
    if (totalWeight <= 0) return 0;
    int selection = random->nextInt(totalWeight);
    for (size_t i = 0; i < items.size(); i++) {
        selection -= items[i]->randomWeight;
        if (selection < 0) return items[i];
    }
    return 0;
}

void addChestItems(Random* random, const WeighedTreasureArray& items, ::Container* dest, int numRolls) {
    for (int r = 0; r < numRolls; r++) {
        WeighedTreasure* treasure = getRandomItem(random, items);
        if (!treasure) return;
        int count = treasure->minCount + random->nextInt(treasure->maxCount - treasure->minCount + 1);
        const ItemInstance& item = treasure->item;
        if (item.getMaxStackSize() >= count) {
            ItemInstance copy = item;
            copy.count = (short)count;
            dest->setItem(random->nextInt(dest->getContainerSize()), &copy);
        } else {

            for (int c = 0; c < count; c++) {
                ItemInstance copy = item;
                copy.count = 1;
                dest->setItem(random->nextInt(dest->getContainerSize()), &copy);
            }
        }
    }
}

WeighedTreasureArray addToTreasure(const WeighedTreasureArray& items, WeighedTreasure* extra) {
    WeighedTreasureArray result(items);
    result.push_back(extra);
    return result;
}

WeighedTreasure* enchantedBookForRandomTreasure(Random* random, int minCount, int maxCount, int weight) {

    static WeighedTreasure book(Item::enchantedBook_Id, 0, 1, 1, 1);
    book = WeighedTreasure(EnchantedBookItem::createForRandomLoot(*random), minCount, maxCount, weight);
    return &book;
}

}
