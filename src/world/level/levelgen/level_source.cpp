#include "world/level/levelgen/level_source.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/levelgen/world_gen.h"
#include "world/level/levelgen/biome_colours.h"
#include "world/level/storage/level_storage.h"
#include "world/level/levelgen/hell_gen.h"
#include "world/level/levelgen/end_gen.h"
#include "world/level/dimension.h"

#include <cstring>

void LevelSource::edgeColumn(unsigned char* col, int* skyFromY) const {
    const int sea = 63;
    for (int y = 0; y < WORLD_H; y++)
        col[y] = (y <= sea - 10) ? BLOCK_STONE : (y < sea) ? BLOCK_CALM_WATER : BLOCK_AIR;
    *skyFromY = sea - 1;
}

void LevelSource::genInit(long long seed) { worldGenInit(seed); }
bool LevelSource::postProcessPhase(World* w, int cx, int cz, int phase) {
    return chunkPostProcessPhase(w, cx, cz, phase);
}
void LevelSource::afterLight(World* w) { worldGenAfterLight(w); }

namespace {

class RandomLevelSource : public LevelSource {
public:
    void buildTerrain(World* w, long long seed) {
        worldGenInit(seed);
        worldGenerateWindow(w);
    }
    void buildChunk(World* w, int cx, int cz) { chunkGenerateTerrain(w, cx, cz); }
    const char* label() const { return "Old"; }
};

class FlatLevelSource : public LevelSource {
public:

    void buildTerrain(World* w, long long seed) {
        flatGenInit(seed);
        worldGenerateWindow(w);
    }

    void buildChunk(World* w, int cx, int cz) {

        unsigned char col[WORLD_H];
        int sky;
        edgeColumn(col, &sky);

        for (int gz = cz * CHUNK_SZ; gz < cz * CHUNK_SZ + CHUNK_SZ; gz++)
            for (int gx = cx * CHUNK_SX; gx < cx * CHUNK_SX + CHUNK_SX; gx++) {
                blockColumnPut(w, gx, gz, col);

                worldBiomeSet(w, gx, gz, LCE_BIOME_PLAINS);
            }

        chunkGenerateFlatStructures(w, cx, cz);
    }

    void edgeColumn(unsigned char* col, int* skyFromY) const {
        std::memset(col, BLOCK_AIR, WORLD_H);
        col[0] = BLOCK_BEDROCK;
        col[1] = BLOCK_DIRT;
        col[2] = BLOCK_DIRT;
        col[3] = BLOCK_GRASS;
        *skyFromY = 3;
    }

    bool supportsGenFeatures() const { return false; }

    bool worldTypeHasBedrockFog() const { return false; }
    float clearColorScale() const { return 1.0f; }

    float horizonHeight() const { return 0.0f; }

    void genInit(long long seed) { flatGenInit(seed); }

    bool postProcessPhase(World* w, int cx, int cz, int phase) { return flatPostProcessPhase(w, cx, cz, phase); }
    const char* label() const { return "Flat"; }
};

class HellSource : public LevelSource {
public:
    void buildTerrain(World* w, long long seed) {
        hellGenInit(seed);
        worldGenerateWindow(w);
    }
    void buildChunk(World* w, int cx, int cz) { chunkGenerateHell(w, cx, cz); }
    void genInit(long long seed) { hellGenInit(seed); }
    bool postProcessPhase(World* w, int cx, int cz, int phase) { return hellPostProcessPhase(w, cx, cz, phase); }
    void afterLight(World* w) { hellAfterLight(w); }

    bool worldTypeHasBedrockFog() const { return false; }

    void edgeColumn(unsigned char* col, int* skyFromY) const {
        std::memset(col, BLOCK_BEDROCK, WORLD_H);
        *skyFromY = WORLD_H;
    }
    const char* label() const { return "Nether"; }
};

class HellFlatSource : public HellSource {
public:
    void buildTerrain(World* w, long long seed) {
        hellFlatGenInit(seed);
        worldGenerateWindow(w);
    }
    void buildChunk(World* w, int cx, int cz) { chunkGenerateHellFlat(w, cx, cz); }
    void genInit(long long seed) { hellFlatGenInit(seed); }
    bool postProcessPhase(World* w, int cx, int cz, int phase) { return hellFlatPostProcessPhase(w, cx, cz, phase); }

    float clearColorScale() const { return 1.0f; }
    const char* label() const { return "Flat Nether"; }
};

class EndSource : public LevelSource {
public:
    void buildTerrain(World* w, long long seed) {
        endGenInit(seed);
        worldGenerateWindow(w);
    }
    void buildChunk(World* w, int cx, int cz) { chunkGenerateEnd(w, cx, cz); }
    void genInit(long long seed) { endGenInit(seed); }
    bool postProcessPhase(World* w, int cx, int cz, int phase) { return endPostProcessPhase(w, cx, cz, phase); }
    void afterLight(World*) {}

    bool worldTypeHasBedrockFog() const { return false; }

    float cloudHeight() const { return 8.0f; }

    void edgeColumn(unsigned char* col, int* skyFromY) const {
        std::memset(col, BLOCK_AIR, WORLD_H);
        *skyFromY = WORLD_H;
    }
    const char* label() const { return "The End"; }
};

RandomLevelSource s_random;
FlatLevelSource   s_flat;
HellSource        s_hell;
HellFlatSource    s_hellFlat;
EndSource         s_end;

}

LevelSource& levelSourceFor(int worldType) {

    if (worldType == WORLD_TYPE_FLAT) return s_flat;
    return s_random;
}

void activeBorderColumn(unsigned char* col, int* skyFromY) {

    if (dimIsNether()) { s_hell.edgeColumn(col, skyFromY); return; }
    if (dimIsEnd())    { s_end.edgeColumn(col, skyFromY); return; }

    switch (LevelStorage::getActiveBorder()) {
        case LevelStorage::WORLD_BORDER_OCEAN:     levelSourceFor(WORLD_TYPE_OLD).edgeColumn(col, skyFromY);  return;
        case LevelStorage::WORLD_BORDER_SUPERFLAT: levelSourceFor(WORLD_TYPE_FLAT).edgeColumn(col, skyFromY); return;
        case LevelStorage::WORLD_BORDER_VOID:
            memset(col, BLOCK_AIR, WORLD_H);
            *skyFromY = 0;
            return;
    }
    activeLevelSource().edgeColumn(col, skyFromY);
}

LevelSource& activeLevelSource() {
    if (dimIsEnd()) return s_end;
    if (dimIsNether())
        return LevelStorage::getActiveWorldType() == WORLD_TYPE_FLAT ? (LevelSource&)s_hellFlat : (LevelSource&)s_hell;
    return levelSourceFor(LevelStorage::getActiveWorldType());
}
