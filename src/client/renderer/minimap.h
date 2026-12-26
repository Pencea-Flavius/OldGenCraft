#ifndef MCPSP_CLIENT_RENDERER_MINIMAP_H
#define MCPSP_CLIENT_RENDERER_MINIMAP_H

#include "world/level/material/material_color.h"

class Player;
class MapItemSavedData;

inline unsigned int minimapLutEntry(int i) {
    const int w = 128;
    if (i / 4 == 0) {
        unsigned int a = (unsigned int)(((i + i / w) & 1) * 8 + 16);
        return a << 24;
    }
    if (i / 4 >= MaterialColor::COUNT) return 0;
    unsigned int color = MaterialColor::col[i / 4];
    int brightness = i & 3;
    int br = 220;
    if (brightness == 2) br = 255;
    if (brightness == 0) br = 180;
    unsigned int r = ((color >> 16) & 0xff) * br / 255;
    unsigned int g = ((color >> 8) & 0xff) * br / 255;
    unsigned int b = ((color) & 0xff) * br / 255;
    return 255u << 24 | b << 16 | g << 8 | r;
}

class Minimap {
public:
    explicit Minimap(bool optimised = true);
    ~Minimap();
    Minimap(const Minimap&) = delete;
    Minimap& operator=(const Minimap&) = delete;

    static void reloadColours();

    static void loadAssets();

    void render(Player* player, MapItemSavedData* data, int entityId, unsigned int color);

private:
    unsigned char* pixels;
    int  renderCount;
    bool m_optimised;

    const MapItemSavedData* m_copiedData = 0;
    unsigned int m_copiedVersion = 0;
};

#endif
