#ifndef MCPSP_WORLD_LEVEL_MATERIAL_MATERIAL_COLOR_H
#define MCPSP_WORLD_LEVEL_MATERIAL_MATERIAL_COLOR_H

namespace MaterialColor {
    enum {
        NONE = 0, GRASS = 1, SAND = 2, CLOTH = 3, FIRE = 4, ICE = 5, METAL = 6,
        PLANT = 7, SNOW = 8, CLAY = 9, DIRT = 10, STONE = 11, WATER = 12, WOOD = 13,
        COUNT = 14
    };

    extern const unsigned int col[COUNT];

    extern const unsigned int MAP_TEXT;
}

int mapColorOf(unsigned char id);

#endif
