#include "world/level/levelgen/structure/bounding_box.h"
#include "world/level/levelgen/structure/structure_level.h"

#include <climits>

namespace structure {

BoundingBox::BoundingBox() : x0(0), y0(0), z0(0), x1(0), y1(0), z1(0) {}

BoundingBox* BoundingBox::getUnknownBox() {
    return new BoundingBox(INT_MAX, INT_MAX, INT_MAX, INT_MIN, INT_MIN, INT_MIN);
}

BoundingBox* BoundingBox::orientBox(int footX, int footY, int footZ, int offX, int offY, int offZ,
                                    int width, int height, int depth, int orientation) {
    switch (orientation) {
    default:
        return new BoundingBox(footX + offX, footY + offY, footZ + offZ,
                               footX + width - 1 + offX, footY + height - 1 + offY, footZ + depth - 1 + offZ);
    case Direction::NORTH:

        return new BoundingBox(footX + offX, footY + offY, footZ - depth + 1 + offZ,
                               footX + width - 1 + offX, footY + height - 1 + offY, footZ + offZ);
    case Direction::SOUTH:

        return new BoundingBox(footX + offX, footY + offY, footZ + offZ,
                               footX + width - 1 + offX, footY + height - 1 + offY, footZ + depth - 1 + offZ);
    case Direction::WEST:

        return new BoundingBox(footX - depth + 1 + offZ, footY + offY, footZ + offX,
                               footX + offZ, footY + height - 1 + offY, footZ + width - 1 + offX);
    case Direction::EAST:

        return new BoundingBox(footX + offZ, footY + offY, footZ + offX,
                               footX + depth - 1 + offZ, footY + height - 1 + offY, footZ + width - 1 + offX);
    }
}

BoundingBox::BoundingBox(BoundingBox* o) : x0(o->x0), y0(o->y0), z0(o->z0), x1(o->x1), y1(o->y1), z1(o->z1) {}

BoundingBox::BoundingBox(int x0, int y0, int z0, int x1, int y1, int z1)
    : x0(x0), y0(y0), z0(z0), x1(x1), y1(y1), z1(z1) {}

BoundingBox::BoundingBox(int x0, int z0, int x1, int z1)
    : x0(x0), y0(1), z0(z0), x1(x1), y1(512), z1(z1) {}

bool BoundingBox::intersects(BoundingBox* o) {
    return !(x1 < o->x0 || x0 > o->x1 || z1 < o->z0 || z0 > o->z1 || y1 < o->y0 || y0 > o->y1);
}

bool BoundingBox::intersects(int ax0, int ay0, int az0, int ax1, int ay1, int az1) {
    return !(x1 < ax0 || x0 > ax1 || z1 < az0 || z0 > az1 || y1 < ay0 || y0 > ay1);
}

bool BoundingBox::intersects(int ax0, int az0, int ax1, int az1) {
    return !(x1 < ax0 || x0 > ax1 || z1 < az0 || z0 > az1);
}

void BoundingBox::expand(BoundingBox* o) {
    if (o->x0 < x0) x0 = o->x0;
    if (o->y0 < y0) y0 = o->y0;
    if (o->z0 < z0) z0 = o->z0;
    if (o->x1 > x1) x1 = o->x1;
    if (o->y1 > y1) y1 = o->y1;
    if (o->z1 > z1) z1 = o->z1;
}

BoundingBox* BoundingBox::getIntersection(BoundingBox* o) {
    if (!intersects(o)) return 0;
    BoundingBox* r = new BoundingBox();
    r->x0 = x0 > o->x0 ? x0 : o->x0;
    r->y0 = y0 > o->y0 ? y0 : o->y0;
    r->z0 = z0 > o->z0 ? z0 : o->z0;
    r->x1 = x1 < o->x1 ? x1 : o->x1;
    r->y1 = y1 < o->y1 ? y1 : o->y1;
    r->z1 = z1 < o->z1 ? z1 : o->z1;
    return r;
}

void BoundingBox::move(int dx, int dy, int dz) {
    x0 += dx; y0 += dy; z0 += dz;
    x1 += dx; y1 += dy; z1 += dz;
}

bool BoundingBox::isInside(int x, int y, int z) {
    return x >= x0 && x <= x1 && z >= z0 && z <= z1 && y >= y0 && y <= y1;
}

int BoundingBox::getXSpan() { return x1 - x0 + 1; }
int BoundingBox::getYSpan() { return y1 - y0 + 1; }
int BoundingBox::getZSpan() { return z1 - z0 + 1; }
int BoundingBox::getXCenter() { return x0 + (x1 - x0 + 1) / 2; }
int BoundingBox::getYCenter() { return y0 + (y1 - y0 + 1) / 2; }
int BoundingBox::getZCenter() { return z0 + (z1 - z0 + 1) / 2; }

}
