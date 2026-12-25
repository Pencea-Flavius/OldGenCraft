#include "world/level/tile/huge_mushroom_tile.h"
#include "world/level/chunk/chunk.h"
#include "world/level/levelgen/Random.h"

void HugeMushroomTile::getTexture(unsigned char data, int f, int* col, int* row, unsigned int* tint) {
    *tint = 0xFFFFFFFFu;
    const int face = (f == F_DOWN) ? 0 : (f == F_TOP) ? 1 : mcpeFromFace(f);
    enum { CAP, STEM, INSIDE } t = INSIDE;
    if (data == 10 && face > 1) t = STEM;
    else if (data >= 1 && data <= 9 && face == 1) t = CAP;
    else if (data >= 1 && data <= 3 && face == 2) t = CAP;
    else if (data >= 7 && data <= 9 && face == 3) t = CAP;
    else if ((data == 1 || data == 4 || data == 7) && face == 4) t = CAP;
    else if ((data == 3 || data == 6 || data == 9) && face == 5) t = CAP;
    else if (data == 14) t = CAP;
    else if (data == 15) t = STEM;

    switch (t) {
    case CAP:    *col = type ? 13 : 14; *row = 7; break;
    case STEM:   *col = 13; *row = 8; break;
    default:     *col = 14; *row = 8; break;
    }
}

Drop HugeMushroomTile::getResource(int) {
    Drop d = { (short)(type ? BLOCK_MUSHROOM_RED : BLOCK_MUSHROOM_BROWN), 1, 0 };
    return d;
}

int HugeMushroomTile::getResourceCount(int, Random& rng) {
    int count = rng.nextInt(10) - 7;
    return count < 0 ? 0 : count;
}
