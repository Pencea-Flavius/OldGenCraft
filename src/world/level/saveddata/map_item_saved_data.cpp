#include <cmath>
#include "world/level/saveddata/map_item_saved_data.h"
#include "world/item/map_item.h"
#include "world/item/item_instance.h"
#include "world/entity/player.h"
#include "world/level/level.h"
#include "world/level/dimension.h"
#include "world/entity/local_player.h"
#include "nbt/compound_tag.h"

#include <algorithm>
#include <cstring>

MapItemSavedData::HoldingPlayer::HoldingPlayer(Player* player) : player(player) {
    for (int i = 0; i < MapItem::IMAGE_WIDTH; i++) {
        rowsDirtyMin[i] = 0;
        rowsDirtyMax[i] = MapItem::IMAGE_HEIGHT - 1;
    }
}

MapItemSavedData::MapItemSavedData(const std::string& id)
    : SavedData(id), x(0), z(0), dimension(0), scale(0), step(0) {
    memset(colors, 0, sizeof(colors));
}

MapItemSavedData::~MapItemSavedData() {
    for (size_t i = 0; i < carriedBy.size(); i++) delete carriedBy[i];
}

void MapItemSavedData::load(CompoundTag* tag) {
    touchColors();
    dimension = tag->getByte("dimension");
    x = tag->getInt("xCenter");
    z = tag->getInt("zCenter");
    int s = (signed char)tag->getByte("scale");
    if (s < 0) s = 0;
    if (s > MAX_SCALE) s = MAX_SCALE;
    scale = (unsigned char)s;

    int width = tag->getShort("width");
    int height = tag->getShort("height");
    TagMemoryChunk newColors = tag->getByteArray("colors");
    const unsigned char* src = (const unsigned char*)newColors.data;
    if (width == MapItem::IMAGE_WIDTH && height == MapItem::IMAGE_HEIGHT) {
        memset(colors, 0, sizeof(colors));
        if (src) memcpy(colors, src, std::min(newColors.len, (int)sizeof(colors)));
    } else {

        memset(colors, 0, sizeof(colors));
        int xo = (MapItem::IMAGE_WIDTH - width) / 2;
        int yo = (MapItem::IMAGE_HEIGHT - height) / 2;
        for (int y = 0; y < height; y++) {
            int yt = y + yo;
            if (yt < 0 || yt >= MapItem::IMAGE_HEIGHT) continue;
            for (int xx = 0; xx < width; xx++) {
                int xt = xx + xo;
                if (xt < 0 || xt >= MapItem::IMAGE_WIDTH) continue;
                int si = xx + y * width;
                if (src && si < newColors.len) colors[xt + yt * MapItem::IMAGE_WIDTH] = src[si];
            }
        }
    }
}

void MapItemSavedData::save(CompoundTag* tag) {
    tag->putByte("dimension", dimension);
    tag->putInt("xCenter", x);
    tag->putInt("zCenter", z);
    tag->putByte("scale", (char)scale);
    tag->putShort("width", (short)MapItem::IMAGE_WIDTH);
    tag->putShort("height", (short)MapItem::IMAGE_HEIGHT);
    tag->putByteArray("colors", colors, (int)sizeof(colors));
}

MapItemSavedData::HoldingPlayer* MapItemSavedData::findHolder(Player* p) {
    for (size_t i = 0; i < carriedBy.size(); i++)
        if (carriedBy[i]->player == p) return carriedBy[i];
    return 0;
}

static int levelPlayers(Player** out, int cap) {
    int n = 0;
    for (int i = 0; i < g_level.playerCount && n < cap; i++) out[n++] = g_level.players[i];
    return n;
}

static int dimensionOf(const Player* p) { return dimAtX((int)p->x); }

void MapItemSavedData::tickCarriedBy(Player* player, ItemInstance* item) {
    if (!findHolder(player)) carriedBy.push_back(new HoldingPlayer(player));

    decorations.clear();

    bool addedPlayers = false;
    for (size_t i = 0; i < carriedBy.size(); ) {
        HoldingPlayer* hp = carriedBy[i];

        if (hp->player->removed) {
            delete hp;
            carriedBy.erase(carriedBy.begin() + i);
            continue;
        }
        ++i;

        (void)item;

        if (dimensionOf(hp->player) == dimension && !addedPlayers) {
            addedPlayers = true;
            Player* players[8];
            int n = levelPlayers(players, 8);
            for (int k = 0; k < n; k++) {
                Player* decorationPlayer = players[k];
                if (!decorationPlayer || dimensionOf(decorationPlayer) != dimension) continue;
                float xd = (float)(decorationPlayer->x - dimShiftX(dimension) - x) / (1 << scale);
                float yd = (float)(decorationPlayer->z - z) / (1 << scale);

                signed char dx = (signed char)(int)(xd * 2);
                signed char dy = (signed char)(int)(yd * 2);

                signed char rot = (signed char)((int)floorf(decorationPlayer->yRot * 16 / 360 + 0.5f) & 15);
                if (dimension < 0) {
                    int s = step / 10;
                    rot = (signed char)((s * s * 34187121 + s * 121) >> 15 & 15);
                }

                int imgIndex = decorationPlayer->getPlayerIndex();
                if (imgIndex > 3) imgIndex += 4;
                decorations.push_back(MapDecoration((signed char)imgIndex, dx, dy, rot, decorationPlayer->entityId,
                                                    decorationPlayer == hp->player || decorationPlayer->canShowOnMaps()));
            }
        }
    }
}

void MapItemSavedData::addItemFrameDecoration(int frameEntityId, int xTile, int zTile, int dir) {
    for (size_t i = 0; i < nonPlayerDecorations.size(); i++)
        if (nonPlayerDecorations[i].entityId == frameEntityId) return;
    float xd = (float)(xTile - dimShiftX(dimension) - x) / (1 << scale);
    float yd = (float)(zTile - z) / (1 << scale);
    signed char dx = (signed char)(int)(xd * 2 + 0.5f);
    signed char dy = (signed char)(int)(yd * 2 + 0.5f);
    signed char rot = (signed char)((dir * 90) * 16 / 360);
    if (dimension < 0) {
        int s = step / 10;
        rot = (signed char)((s * s * 34187121 + s * 121) >> 15 & 15);
    }
    nonPlayerDecorations.push_back(MapDecoration(12, dx, dy, rot, frameEntityId, true));
}

void MapItemSavedData::removeItemFrameDecoration(int frameEntityId) {
    for (size_t i = 0; i < nonPlayerDecorations.size(); i++) {
        if (nonPlayerDecorations[i].entityId == frameEntityId) {
            nonPlayerDecorations.erase(nonPlayerDecorations.begin() + i);
            return;
        }
    }
}

void MapItemSavedData::setDirty(int col, int y0, int y1) {
    SavedData::setDirty();
    touchColors();
    for (size_t i = 0; i < carriedBy.size(); i++) {
        HoldingPlayer* hp = carriedBy[i];
        if (hp->rowsDirtyMin[col] < 0 || hp->rowsDirtyMin[col] > y0) hp->rowsDirtyMin[col] = y0;
        if (hp->rowsDirtyMax[col] < 0 || hp->rowsDirtyMax[col] < y1) hp->rowsDirtyMax[col] = y1;
    }
}

void MapItemSavedData::mergeInMapData(const MapItemSavedData* dataToAdd) {
    const int w = MapItem::IMAGE_WIDTH;
    const int h = MapItem::IMAGE_HEIGHT;
    for (int xx = 0; xx < w; xx++) {
        int yd0 = 255;
        int yd1 = 0;
        for (int zz = 0; zz < h; zz++) {
            unsigned char oldColor = colors[xx + zz * w];
            unsigned char newColor = dataToAdd->colors[xx + zz * w];
            if (oldColor == 0 && oldColor != newColor) {
                if (yd0 > zz) yd0 = zz;
                if (yd1 < zz) yd1 = zz;
                colors[xx + zz * w] = newColor;
            }
        }
        if (yd0 <= yd1) setDirty(xx, yd0, yd1);
    }
}
