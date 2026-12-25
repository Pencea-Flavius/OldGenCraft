#include "world/level/material/material_color.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"

namespace MaterialColor {

const unsigned int col[COUNT] = {
    0x000000,
    0x7FB238,
    0xF7E9A3,
    0xA7A7A7,
    0xFF0000,
    0xA0A0FF,
    0xA7A7A7,
    0x007C00,
    0xFFFFFF,
    0xA4A8B8,
    0xB76A2F,
    0x707070,
    0x4040FF,
    0x685332,
};

const unsigned int MAP_TEXT = 0xFF000000;
}

int mapColorOf(unsigned char id) { return Tile::tiles[id]->material->color; }
