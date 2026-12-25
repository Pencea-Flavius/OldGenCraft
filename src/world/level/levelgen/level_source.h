
#ifndef MCPSP_WORLD_LEVEL_LEVELGEN_LEVEL_SOURCE_H
#define MCPSP_WORLD_LEVEL_LEVELGEN_LEVEL_SOURCE_H

struct World;

enum { WORLD_TYPE_OLD = 0, WORLD_TYPE_FLAT = 1, WORLD_TYPE_COUNT = 2 };

extern bool g_bedrockFog;

class LevelSource {
public:
    virtual ~LevelSource() {}

    virtual void buildTerrain(World* w, long long seed) = 0;

    virtual void buildChunk(World* w, int cx, int cz) = 0;

    virtual void genInit(long long seed);

    virtual bool postProcessPhase(World* w, int cx, int cz, int phase);
    virtual void afterLight(World* w);

    virtual bool supportsGenFeatures() const { return true; }

    bool hasBedrockFog() const { return g_bedrockFog && worldTypeHasBedrockFog(); }

    virtual bool worldTypeHasBedrockFog() const { return true; }
    virtual float clearColorScale() const { return 1.0f / 32.0f; }

    virtual float horizonHeight() const { return 63.0f; }

    virtual float cloudHeight() const { return 128.33f; }

    virtual void edgeColumn(unsigned char* col, int* skyFromY) const;

    virtual const char* label() const = 0;
};

LevelSource& levelSourceFor(int worldType);

LevelSource& activeLevelSource();

void activeBorderColumn(unsigned char* col, int* skyFromY);

#endif
