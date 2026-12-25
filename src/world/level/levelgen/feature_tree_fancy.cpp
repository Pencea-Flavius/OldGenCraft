
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/world.h"
#include <cmath>
#include <cstdlib>

namespace {

const unsigned char axisConversionArray[] = { 2, 0, 0, 1, 2, 1 };

template <typename Real>
struct BasicTree {
    gen::Random rnd;
    World* thisLevel;
    int origin[3];
    int height = 0;
    int trunkHeight = 0;
    Real trunkHeightScale = (Real)0.618;
    Real branchSlope = (Real)0.381;
    Real widthScale = 1;
    Real foliageDensity = 1;
    int heightVariance = 12;
    int foliageHeight = 4;

    enum { MAX_CLUSTERS = 3 * 17 };
    int foliageCoords[MAX_CLUSTERS][4];
    int foliageCoordsLength = 0;

    static int mthFloor(Real v) { int i = (int)v; return v < i ? i - 1 : i; }

    void init(Real heightInit, Real widthInit, Real foliageDensityInit) {
        heightVariance = (int)(heightInit * 12);
        if (heightInit > (Real)0.5) foliageHeight = 5;
        widthScale = widthInit;
        foliageDensity = foliageDensityInit;
    }

    void prepare() {
        trunkHeight = (int)(height * trunkHeightScale);
        if (trunkHeight >= height) trunkHeight = height - 1;
        Real f = foliageDensity * height / (Real)13.0;
        int clustersPerY = (int)((Real)1.382 + f * f);
        if (clustersPerY < 1) clustersPerY = 1;
        int y = origin[1] + height - foliageHeight;
        int clusterCount = 1;
        int trunkTop = origin[1] + trunkHeight;
        int relativeY = y - origin[1];
        foliageCoords[0][0] = origin[0];
        foliageCoords[0][1] = y;
        foliageCoords[0][2] = origin[2];
        foliageCoords[0][3] = trunkTop;
        y--;
        while (relativeY >= 0) {
            int num = 0;
            float shapefac = treeShape(relativeY);
            if (shapefac < 0) {
                y--;
                relativeY--;
                continue;
            }
            Real originOffset = (Real)0.5;
            while (num < clustersPerY) {
                Real radius = widthScale * (shapefac * (rnd.nextFloat() + (Real)0.328));
                Real angle = rnd.nextFloat() * (Real)2.0 * (Real)3.14159;
                int x = mthFloor(radius * std::sin(angle) + origin[0] + originOffset);
                int z = mthFloor(radius * std::cos(angle) + origin[2] + originOffset);
                int checkStart[] = { x, y, z };
                int checkEnd[] = { x, y + foliageHeight, z };
                if (checkLine(checkStart, checkEnd) == -1) {
                    int checkBranchBase[] = { origin[0], origin[1], origin[2] };
                    int ddx = std::abs(origin[0] - checkStart[0]), ddz = std::abs(origin[2] - checkStart[2]);
                    Real distance = std::sqrt((Real)ddx * ddx + (Real)ddz * ddz);
                    Real branchHeight = distance * branchSlope;
                    if ((checkStart[1] - branchHeight) > trunkTop) checkBranchBase[1] = trunkTop;
                    else checkBranchBase[1] = (int)(checkStart[1] - branchHeight);
                    if (checkLine(checkBranchBase, checkStart) == -1 && clusterCount < MAX_CLUSTERS) {
                        foliageCoords[clusterCount][0] = x;
                        foliageCoords[clusterCount][1] = y;
                        foliageCoords[clusterCount][2] = z;
                        foliageCoords[clusterCount][3] = checkBranchBase[1];
                        clusterCount++;
                    }
                }
                num++;
            }
            y--;
            relativeY--;
        }
        foliageCoordsLength = clusterCount;
    }

    void crossection(int x, int y, int z, float radius, unsigned char direction, unsigned char material) {
        int rad = (int)(radius + (Real)0.618);
        unsigned char secidx1 = axisConversionArray[direction];
        unsigned char secidx2 = axisConversionArray[direction + 3];
        int center[] = { x, y, z };
        int position[] = { 0, 0, 0 };
        position[direction] = center[direction];
        for (int offset1 = -rad; offset1 <= rad; offset1++) {
            position[secidx1] = center[secidx1] + offset1;
            for (int offset2 = -rad; offset2 <= rad; offset2++) {
                Real a = std::abs(offset1) + (Real)0.5, b = std::abs(offset2) + (Real)0.5;
                Real thisdistance = a * a + b * b;
                if (thisdistance > (Real)radius * radius) continue;
                position[secidx2] = center[secidx2] + offset2;
                unsigned char thismat = worldBlock(thisLevel, position[0], position[1], position[2]);
                if (!(thismat == BLOCK_AIR || thismat == BLOCK_LEAVES)) continue;
                gen::genSet(thisLevel, position[0], position[1], position[2], material, LEAF_OAK);
            }
        }
    }

    float treeShape(int y) {
        if (y < (((float)height) * 0.3)) return -1.618f;
        float radius = ((float)height) / 2.0f;
        float adjacent = (((float)height) / 2.0f) - y;
        float distance;
        if (adjacent == 0) distance = radius;
        else if (std::fabs(adjacent) >= radius) distance = 0.0f;
        else distance = (float)std::sqrt((Real)radius * radius - (Real)adjacent * adjacent);
        distance *= 0.5f;
        return distance;
    }

    float foliageShape(int y) {
        if (y < 0 || y >= foliageHeight) return -1;
        else if (y == 0 || y == foliageHeight - 1) return 2;
        else return 3;
    }

    void foliageCluster(int x, int y, int z) {
        int topy = y + foliageHeight;
        for (int cury = topy - 1; cury >= y; cury--)
            crossection(x, cury, z, foliageShape(cury - y), 1, BLOCK_LEAVES);
    }

    static int primaryAxis(const int* start, const int* end, int* delta) {
        int primidx = 0;
        for (int idx = 0; idx < 3; idx++) {
            delta[idx] = end[idx] - start[idx];
            if (std::abs(delta[idx]) > std::abs(delta[primidx])) primidx = idx;
        }
        return primidx;
    }

    void limb(const int* start, const int* end) {
        int delta[3];
        int primidx = primaryAxis(start, end, delta);
        if (delta[primidx] == 0) return;
        unsigned char secidx1 = axisConversionArray[primidx];
        unsigned char secidx2 = axisConversionArray[primidx + 3];
        int primsign = delta[primidx] > 0 ? 1 : -1;
        Real secfac1 = ((Real)delta[secidx1]) / ((Real)delta[primidx]);
        Real secfac2 = ((Real)delta[secidx2]) / ((Real)delta[primidx]);
        int coordinate[] = { 0, 0, 0 };
        int endoffset = delta[primidx] + primsign;
        for (int primoffset = 0; primoffset != endoffset; primoffset += primsign) {
            coordinate[primidx] = mthFloor(start[primidx] + primoffset + (Real)0.5);
            coordinate[secidx1] = mthFloor(start[secidx1] + (primoffset * secfac1) + (Real)0.5);
            coordinate[secidx2] = mthFloor(start[secidx2] + (primoffset * secfac2) + (Real)0.5);
            int dir = LOG_AXIS_Y;
            int xdiff = std::abs(coordinate[0] - start[0]);
            int zdiff = std::abs(coordinate[2] - start[2]);
            int maxdiff = xdiff > zdiff ? xdiff : zdiff;
            if (maxdiff > 0) {
                if (xdiff == maxdiff) dir = LOG_AXIS_X;
                else if (zdiff == maxdiff) dir = LOG_AXIS_Z;
            }
            gen::genSet(thisLevel, coordinate[0], coordinate[1], coordinate[2], BLOCK_LOG,
                     (unsigned char)(LOG_OAK | dir));
        }
    }

    void makeFoliage() {
        for (int idx = 0; idx < foliageCoordsLength; idx++)
            foliageCluster(foliageCoords[idx][0], foliageCoords[idx][1], foliageCoords[idx][2]);
    }

    bool trimBranches(int localY) { return !(localY < (height * 0.2)); }

    void makeTrunk() {
        int startCoord[] = { origin[0], origin[1], origin[2] };
        int endCoord[] = { origin[0], origin[1] + trunkHeight, origin[2] };
        limb(startCoord, endCoord);
    }

    void makeBranches() {
        int baseCoord[] = { origin[0], origin[1], origin[2] };
        for (int idx = 0; idx < foliageCoordsLength; idx++) {
            const int* coordValues = foliageCoords[idx];
            int endCoord[] = { coordValues[0], coordValues[1], coordValues[2] };
            baseCoord[1] = coordValues[3];
            int localY = baseCoord[1] - origin[1];
            if (trimBranches(localY)) limb(baseCoord, endCoord);
        }
    }

    int checkLine(const int* start, const int* end) {
        int delta[3];
        int primidx = primaryAxis(start, end, delta);
        if (delta[primidx] == 0) return -1;
        unsigned char secidx1 = axisConversionArray[primidx];
        unsigned char secidx2 = axisConversionArray[primidx + 3];
        int primsign = delta[primidx] > 0 ? 1 : -1;
        Real secfac1 = ((Real)delta[secidx1]) / ((Real)delta[primidx]);
        Real secfac2 = ((Real)delta[secidx2]) / ((Real)delta[primidx]);
        int coordinate[] = { 0, 0, 0 };
        int primoffset = 0;
        int endoffset = delta[primidx] + primsign;
        while (primoffset != endoffset) {
            coordinate[primidx] = start[primidx] + primoffset;
            coordinate[secidx1] = mthFloor(start[secidx1] + (primoffset * secfac1));
            coordinate[secidx2] = mthFloor(start[secidx2] + (primoffset * secfac2));
            unsigned char thismat = worldBlock(thisLevel, coordinate[0], coordinate[1], coordinate[2]);
            if (!(thismat == BLOCK_AIR || thismat == BLOCK_LEAVES)) break;
            primoffset += primsign;
        }
        return primoffset == endoffset ? -1 : std::abs(primoffset);
    }

    bool checkLocation() {
        int startPosition[] = { origin[0], origin[1], origin[2] };
        int endPosition[] = { origin[0], origin[1] + height - 1, origin[2] };
        unsigned char baseMaterial = worldBlock(thisLevel, origin[0], origin[1] - 1, origin[2]);
        if (!(baseMaterial == BLOCK_GRASS || baseMaterial == BLOCK_DIRT)) return false;
        int allowedHeight = checkLine(startPosition, endPosition);
        if (allowedHeight == -1) return true;
        else if (allowedHeight < 6) return false;
        height = allowedHeight;
        return true;
    }

    bool place(World* level, gen::Random& random, int x, int y, int z) {
        thisLevel = level;
        rnd.setSeed(random.nextLong());
        origin[0] = x; origin[1] = y; origin[2] = z;
        if (height == 0) height = 5 + rnd.nextInt(heightVariance);
        if (!checkLocation()) return false;
        prepare();
        makeFoliage();
        makeTrunk();
        makeBranches();
        return true;
    }
};

template <typename Real>
bool placeFancy(World* w, gen::Random& random, int x, int y, int z, bool fromGen) {
    BasicTree<Real> t;

    if (fromGen) t.init(1, 1, 1);
    return t.place(w, random, x, y, z);
}

}

bool treeFancyOak(World* w, gen::Random& random, int x, int y, int z, bool fromGen) {
    return placeFancy<float>(w, random, x, y, z, fromGen);
}

bool treeFancyOakReference(World* w, gen::Random& random, int x, int y, int z, bool fromGen) {
    return placeFancy<double>(w, random, x, y, z, fromGen);
}
