
#ifndef MCPSP_WORLD_LEVEL_TILE_TILE_SHAPES_H
#define MCPSP_WORLD_LEVEL_TILE_TILE_SHAPES_H

#ifndef TILE_MAX_BOXES
#define TILE_MAX_BOXES 5
#endif

#include "client/player/physics.h"

int tileShapeBoxes(const World* w, int x, int y, int z, unsigned char id,
                   unsigned char data, float out[TILE_MAX_BOXES][6]);

void trapdoorShape(unsigned char data, float out[6]);

int  stairShapeBoxes(const World* w, int gx, int y, int gz, unsigned char data, float out[TILE_MAX_BOXES][6]);

void chestShapeBox(const World* w, int gx, int y, int gz, float out[6]);

#endif
