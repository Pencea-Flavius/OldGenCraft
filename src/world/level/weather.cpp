
#include "world/level/dimension.h"
#include "world/level/weather.h"
#include "world/level/game_options.h"
#include "world/level/world.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"
#include "world/level/levelgen/gen_features.h"
#include "world/level/levelgen/gen_biome.h"
#include "world/level/levelgen/Random.h"
#include "world/entity/lightning_bolt.h"
#include <cstdlib>

static const int LCE_TICKS_PER_DAY = 24000;

static Random& rng() {

    static Random r((long)rand());
    return r;
}

static int s_randValue = 0x2545F491;
static const int ADDEND = 1013904223;

void weatherPrepare(World* w) {
    w->oRainLevel = w->rainLevel = 0.0f;
    w->oThunderLevel = w->thunderLevel = 0.0f;
    if (w->raining) {
        w->oRainLevel = w->rainLevel = 1.0f;
        if (w->thundering) w->oThunderLevel = w->thunderLevel = 1.0f;
    }
}

void weatherTick(World* w) {

    if (g_dimSplit ? !dimIsLive(DIM_OVERWORLD) : dimHasCeiling()) return;
    if (w->lightningTime > 0) w->lightningTime--;

    if (w->lightningBoltTime > 0) w->lightningBoltTime--;

    if (gameRule(RULE_WEATHER_FIXED)) {

    } else if (w->thunderTime <= 0) {
        w->thunderTime = w->thundering ? rng().nextInt(20 * 60 * 10) + 20 * 60 * 3
                                       : rng().nextInt(LCE_TICKS_PER_DAY * 7) + LCE_TICKS_PER_DAY / 2;
    } else if (--w->thunderTime <= 0) {
        w->thundering = !w->thundering;
    }

    if (gameRule(RULE_WEATHER_FIXED)) {
    } else if (w->rainTime <= 0) {
        w->rainTime = w->raining ? rng().nextInt(LCE_TICKS_PER_DAY / 2) + LCE_TICKS_PER_DAY / 2
                                 : rng().nextInt(LCE_TICKS_PER_DAY * 7) + LCE_TICKS_PER_DAY / 2;
    } else if (--w->rainTime <= 0) {
        w->raining = !w->raining;
    }

    w->oRainLevel = w->rainLevel;
    w->rainLevel += w->raining ? 0.01f : -0.01f;
    if (w->rainLevel < 0) w->rainLevel = 0;
    if (w->rainLevel > 1) w->rainLevel = 1;

    w->oThunderLevel = w->thunderLevel;
    w->thunderLevel += w->thundering ? 0.01f : -0.01f;
    if (w->thunderLevel < 0) w->thunderLevel = 0;
    if (w->thunderLevel > 1) w->thunderLevel = 1;
}

void weatherSet(World* w, bool rain, bool thunder) {
    w->rainTime = 0;
    w->raining = rain;
    w->thunderTime = 0;
    w->thundering = thunder;
}
void weatherStop(World* w) { weatherSet(w, false, false); }

float weatherRainLevel(const World* w, float a) {
    return w->oRainLevel + (w->rainLevel - w->oRainLevel) * a;
}
float weatherThunderLevel(const World* w, float a) {
    return (w->oThunderLevel + (w->thunderLevel - w->oThunderLevel) * a) * weatherRainLevel(w, a);
}
bool weatherIsRaining(const World* w)    { return weatherRainLevel(w, 1) > 0.2f; }
bool weatherIsThundering(const World* w) { return weatherThunderLevel(w, 1) > 0.9f; }

float weatherBiomeTemperature(const World* w, int x, int z) {
    return gen::biome(worldBiomeAt(w, x, z)).temperature;
}
bool weatherBiomeSnows(const World* w, int x, int z) {
    return gen::biome(worldBiomeAt(w, x, z)).hasSnow();
}
bool weatherBiomeRains(const World* w, int x, int z) {
    const gen::Biome& b = gen::biome(worldBiomeAt(w, x, z));
    return b.hasRain && !b.hasSnow();
}

int worldTopRainBlock(World* w, int x, int z) {
    if (!worldReady(w, x, z)) return -1;
    if (!w->rainHeight) return gen::genTopRainBlock(w, x, z);
    unsigned char& h = w->rainHeight[worldColumn(w, x, z)];
    if (h == 255) {
        int y = gen::genTopRainBlock(w, x, z);
        if (y < 0) y = 0;
        h = (unsigned char)(y > 254 ? 254 : y);
    }
    return h;
}

bool weatherIsRainingAt(World* w, int x, int y, int z) {
    if (!weatherIsRaining(w)) return false;
    if (!worldCanSeeSky(w, x, y, z)) return false;
    if (worldTopRainBlock(w, x, z) > y) return false;
    if (weatherBiomeSnows(w, x, z)) return false;
    return weatherBiomeRains(w, x, z);
}

static bool shouldFreeze(World* w, int x, int y, int z, float temp) {
    if (!gen::shouldFreeze(w, x, y, z, temp)) return false;
    return !(isWaterId(worldBlock(w, x - 1, y, z)) && isWaterId(worldBlock(w, x + 1, y, z)) &&
             isWaterId(worldBlock(w, x, y, z - 1)) && isWaterId(worldBlock(w, x, y, z + 1)));
}

void weatherTickChunk(World* w, int xo, int zo) {
    if (rng().nextInt(100000) == 0 && weatherIsRaining(w) && weatherIsThundering(w)) {
        s_randValue = (int)((unsigned)s_randValue * 3u + (unsigned)ADDEND);
        int val = s_randValue >> 2;
        int x = xo + (val & 15);
        int z = zo + ((val >> 8) & 15);
        int y = worldTopRainBlock(w, x, z);
        if (weatherIsRainingAt(w, x, y, z)) {
            lightningStrike(w, x, y, z);
            w->lightningTime = 2;
        }
    }

    if (rng().nextInt(16) == 0) {
        s_randValue = (int)((unsigned)s_randValue * 3u + (unsigned)ADDEND);
        int val = s_randValue >> 2;
        int x = xo + (val & 15);
        int z = zo + ((val >> 8) & 15);
        int yy = worldTopRainBlock(w, x, z);
        if (yy < 0) return;
        float temp = weatherBiomeTemperature(w, x, z);
        if (shouldFreeze(w, x, yy - 1, z, temp)) {
            worldSetBlockAndData(w, x, yy - 1, z, BLOCK_ICE, 0);
            worldNotifyNeighborsChanged(w, x, yy - 1, z);
        }

        if (weatherIsRaining(w) && gen::shouldSnow(w, x, yy, z, temp)) {
            worldSetBlockAndData(w, x, yy, z, BLOCK_TOPSNOW, 0);
            worldNotifyNeighborsChanged(w, x, yy, z);
        }
        if (weatherIsRaining(w) && weatherBiomeRains(w, x, z)) {
            int tile = worldBlock(w, x, yy - 1, z);
            if (tile != 0) Tile::tiles[tile]->handleRain(w, x, yy - 1, z);
        }
    }
}
