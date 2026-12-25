#ifndef MCPSP_WORLD_LEVEL_SAVEDDATA_MAP_ITEM_SAVED_DATA_H
#define MCPSP_WORLD_LEVEL_SAVEDDATA_MAP_ITEM_SAVED_DATA_H

#include "world/level/saveddata/saved_data.h"
#include <vector>

class Player;
struct ItemInstance;

class MapItemSavedData : public SavedData {
public:
    static const int MAP_SIZE  = 64;
    static const int MAX_SCALE = 4;

    struct MapDecoration {
        signed char img, x, y, rot;
        int  entityId;
        bool visible;
        MapDecoration(signed char img, signed char x, signed char y, signed char rot, int entityId, bool visible)
            : img(img), x(x), y(y), rot(rot), entityId(entityId), visible(visible) {}
    };

    struct HoldingPlayer {
        Player* const player;
        int rowsDirtyMin[128];
        int rowsDirtyMax[128];
        explicit HoldingPlayer(Player* player);
    };

    int x, z;
    signed char dimension;
    unsigned char scale;
    unsigned char colors[128 * 128];

    unsigned int colorsVersion = touchColorsStamp();
    static unsigned int touchColorsStamp() { static unsigned int s = 0; return ++s; }
    void touchColors() { colorsVersion = touchColorsStamp(); }
    int step;
    std::vector<HoldingPlayer*> carriedBy;
    std::vector<MapDecoration> decorations;

    explicit MapItemSavedData(const std::string& id);
    ~MapItemSavedData();

    void load(CompoundTag* tag);
    void save(CompoundTag* tag);

    void tickCarriedBy(Player* player, ItemInstance* item);

    using SavedData::setDirty;

    void setDirty(int x, int y0, int y1);

    void mergeInMapData(const MapItemSavedData* dataToAdd);

    void addItemFrameDecoration(int frameEntityId, int xTile, int zTile, int dir);

    void removeItemFrameDecoration(int frameEntityId);

    const std::vector<MapDecoration>& getNonPlayerDecorations() const { return nonPlayerDecorations; }

private:
    HoldingPlayer* findHolder(Player* p);

    std::vector<MapDecoration> nonPlayerDecorations;
};

#endif
