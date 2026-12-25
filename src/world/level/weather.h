
#ifndef MCPSP_WORLD_LEVEL_WEATHER_H
#define MCPSP_WORLD_LEVEL_WEATHER_H

struct World;

void  weatherTick(World* w);
void  weatherPrepare(World* w);
void  weatherStop(World* w);
float weatherRainLevel(const World* w, float a);
float weatherThunderLevel(const World* w, float a);
bool  weatherIsRaining(const World* w);
bool  weatherIsThundering(const World* w);
int   worldTopRainBlock(World* w, int x, int z);
bool  weatherIsRainingAt(World* w, int x, int y, int z);
bool  weatherBiomeRains(const World* w, int x, int z);
bool  weatherBiomeSnows(const World* w, int x, int z);
float weatherBiomeTemperature(const World* w, int x, int z);

void  weatherTickChunk(World* w, int xo, int zo);

#endif
