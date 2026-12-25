#include "world/level/levelgen/structure/structure_feature.h"

#include <cfloat>

namespace structure {

static inline long long mulWrap(long long a, long long b) {
    return (long long)((unsigned long long)a * (unsigned long long)b);
}

LargeFeature::LargeFeature() : radius(8), random(new Random()), level(0) {}

LargeFeature::~LargeFeature() { delete random; }

void LargeFeature::apply(Level* level, int xOffs, int zOffs) {
    int r = radius;
    this->level = level;
    random->setSeed(level->getSeed());
    long long xScale = random->nextLong();
    long long zScale = random->nextLong();
    for (int x = xOffs - r; x <= xOffs + r; x++) {
        for (int z = zOffs - r; z <= zOffs + r; z++) {
            long long xx = mulWrap(x, xScale);
            long long zz = mulWrap(z, zScale);
            random->setSeed(xx ^ zz ^ level->getSeed());
            addFeature(level, x, z, xOffs, zOffs);
        }
    }
}

StructureFeature::~StructureFeature() {
    for (std::map<long long, StructureStart*>::iterator it = cachedStructures.begin(); it != cachedStructures.end(); ++it)
        delete it->second;
}

void StructureFeature::addFeature(Level* level, int x, int z, int, int) {

    if (cachedStructures.find(chunkPosHash(x, z)) != cachedStructures.end()) return;

    random->nextInt();

    if (isFeatureChunk(x, z, level->flat)) {
        StructureStart* start = createStructureStart(x, z);
        cachedStructures[chunkPosHash(x, z)] = start;
    }
}

bool StructureFeature::postProcess(Level* level, Random* random, int chunkX, int chunkZ) {

    int cx = chunkX << 4;
    int cz = chunkZ << 4;
    bool intersection = false;
    for (std::map<long long, StructureStart*>::iterator it = cachedStructures.begin(); it != cachedStructures.end(); ++it) {
        StructureStart* structureStart = it->second;
        if (structureStart->isValid()) {
            if (structureStart->getBoundingBox()->intersects(cx, cz, cx + 15, cz + 15)) {
                BoundingBox bb(cx, cz, cx + 15, cz + 15);
                structureStart->postProcess(level, random, &bb);
                intersection = true;
            }
        }
    }
    return intersection;
}

bool StructureFeature::isIntersection(int cellX, int cellZ) {
    for (std::map<long long, StructureStart*>::iterator it = cachedStructures.begin(); it != cachedStructures.end(); ++it) {
        StructureStart* structureStart = it->second;
        if (structureStart->isValid() && structureStart->getBoundingBox()->intersects(cellX, cellZ, cellX, cellZ)) {
            std::list<StructurePiece*>* pieces = structureStart->getPieces();
            for (std::list<StructurePiece*>::iterator p = pieces->begin(); p != pieces->end(); ++p)
                if ((*p)->getBoundingBox()->intersects(cellX, cellZ, cellX, cellZ)) return true;
        }
    }
    return false;
}

bool StructureFeature::isInsideFeature(int cellX, int cellY, int cellZ) {
    for (std::map<long long, StructureStart*>::iterator it = cachedStructures.begin(); it != cachedStructures.end(); ++it) {
        StructureStart* structureStart = it->second;
        if (structureStart->isValid() && structureStart->getBoundingBox()->intersects(cellX, cellZ, cellX, cellZ)) {
            std::list<StructurePiece*>* pieces = structureStart->getPieces();
            for (std::list<StructurePiece*>::iterator p = pieces->begin(); p != pieces->end(); ++p)
                if ((*p)->getBoundingBox()->isInside(cellX, cellY, cellZ)) return true;
        }
    }
    return false;
}

bool StructureFeature::getNearestGeneratedFeature(Level* level, int cellX, int cellY, int cellZ,
                                                  int* outX, int* outY, int* outZ) {

    this->level = level;
    random->setSeed(level->getSeed());
    long long xScale = random->nextLong();
    long long zScale = random->nextLong();
    long long xx = mulWrap(cellX >> 4, xScale);
    long long zz = mulWrap(cellZ >> 4, zScale);
    random->setSeed(xx ^ zz ^ level->getSeed());
    addFeature(level, cellX >> 4, cellZ >> 4, 0, 0);

    double minDistance = DBL_MAX;
    bool found = false;
    for (std::map<long long, StructureStart*>::iterator it = cachedStructures.begin(); it != cachedStructures.end(); ++it) {
        StructureStart* structureStart = it->second;
        if (!structureStart->isValid() || structureStart->getPieces()->empty()) continue;
        int lx, ly, lz;
        structureStart->getPieces()->front()->getLocatorPosition(&lx, &ly, &lz);
        int dx = lx - cellX;
        int dy = ly - cellY;
        int dz = lz - cellZ;
        double dist = dx + dx * dy * dy + dz * dz;
        if (dist < minDistance) {
            minDistance = dist;
            *outX = lx; *outY = ly; *outZ = lz;
            found = true;
        }
    }
    if (found) return true;

    std::vector<int> guesses;
    if (getGuesstimatedFeaturePositions(&guesses)) {
        *outX = *outY = *outZ = 0;
        for (size_t i = 0; i + 2 < guesses.size(); i += 3) {
            int dx = guesses[i] - cellX;
            int dy = guesses[i + 1] - cellY;
            int dz = guesses[i + 2] - cellZ;
            double dist = dx + dx * dy * dy + dz * dz;
            if (dist < minDistance) {
                minDistance = dist;
                *outX = guesses[i]; *outY = guesses[i + 1]; *outZ = guesses[i + 2];
            }
        }
        return true;
    }
    return false;
}

}
