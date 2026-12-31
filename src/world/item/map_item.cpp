#include "world/item/map_item.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "world/level/saveddata/saved_data_storage.h"
#include "world/level/material/material_color.h"
#include "world/level/tile/material.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "util/mth.h"
#include "world/level/dimension.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

static int  levelDimensionId(const Level*)  { return g_dimension; }
static bool levelHasCeiling(const Level*)   { return dimHasCeiling(); }

#if !WORLD_SIZE_CHUNKS

static int mathRound(double v) { return (int)floor(v + 0.5); }
#endif

static std::string mapId(int aux) {
    char buf[32];
    snprintf(buf, sizeof(buf), "map_%d", aux);
    return buf;
}

MapItem::MapItem(short id) : Item(id) {
    maxStackSize = 1;
}

int MapItem::getIcon(short) const { return 12 + 3 * 16; }

int MapItem::placementScale() {
#if WORLD_SIZE_CHUNKS
    const int span = WORLD_SIZE_CHUNKS * 16;
    int s = 0;
    while (s < MapItemSavedData::MAX_SCALE && (IMAGE_WIDTH << s) < span) s++;
    return s;
#else
    return 3;
#endif
}

void MapItem::placementCentre(double px, double pz, int scale, int* cx, int* cz) {
#if WORLD_SIZE_CHUNKS
    (void)px; (void)pz; (void)scale;
    *cx = 0;
    *cz = 0;
#else
    int cell = MapItemSavedData::MAP_SIZE * 2 * (1 << scale);
    *cx = mathRound(px / cell) * cell;
    *cz = mathRound(pz / cell) * cell;
#endif
}

MapItemSavedData* MapItem::getSavedData(short idNum, Level* level) {
    std::string id = mapId(idNum);
    MapItemSavedData* data = level->getSavedData(id);
    if (!data) {

        data = new MapItemSavedData(id);
        level->setSavedData(id, data);
    }
    return data;
}

MapItemSavedData* MapItem::getSavedData(ItemInstance* item, Level* level) const {
    std::string id = mapId(item->data);
    MapItemSavedData* data = level->getSavedData(id);
    bool newData = false;
    if (!data) {
        data = new MapItemSavedData(id);
        newData = true;
    }

#if WORLD_SIZE_CHUNKS

    int sx, sz;
    const unsigned char sc = (unsigned char)placementScale();
    placementCentre(0, 0, sc, &sx, &sz);
    if (!newData && (data->scale != sc || data->x != sx || data->z != sz)) {
        memset(data->colors, 0, sizeof(data->colors));
        data->touchColors();
        data->setDirty();
    }
    data->scale = sc; data->x = sx; data->z = sz;
#else
    data->scale = (unsigned char)placementScale();
#endif

    if (newData) {
#if !WORLD_SIZE_CHUNKS
        placementCentre(level->spawnX, level->spawnZ, data->scale, &data->x, &data->z);
#endif
        data->dimension = (signed char)levelDimensionId(level);
        data->setDirty();
        level->setSavedData(id, data);
    }
    return data;
}

int MapItem::dominantTile(const int* samples, int n) {
    if (n <= 16) {
        int tBest = 0, best = 0;
        for (int i = 0; i < n; i++) {
            int c = 0;
            for (int k = 0; k < n; k++) c += samples[k] == samples[i];
            if (c > best || (c == best && samples[i] < tBest)) { best = c; tBest = samples[i]; }
        }
        return tBest;
    }
    int count[256];
    memset(count, 0, sizeof(count));
    for (int i = 0; i < n; i++) count[samples[i]]++;
    int best = 0, tBest = 0;
    for (int j = 0; j < 256; j++)
        if (count[j] > best) { tBest = j; best = count[j]; }
    return tBest;
}

void MapItem::update(Level* level, Entity* player, MapItemSavedData* data) const {
    if (levelDimensionId(level) != data->dimension) return;
    scan(level->w, player->x - dimShiftX(data->dimension), player->z, levelHasCeiling(level), data);
}

void MapItem::scan(const World* w, float playerX, float playerZ, bool hasCeiling, MapItemSavedData* data) {
    const int wd = IMAGE_WIDTH;
    const int ht = IMAGE_HEIGHT;

    const int shift = dimShiftX(data->dimension);
    int scale = 1 << data->scale;

    int xo = data->x;
    int zo = data->z;

    int xp = Mth::floor(playerX - xo) / scale + wd / 2;
    int zp = Mth::floor(playerZ - zo) / scale + ht / 2;

    int rad = 128 / scale;
    if (hasCeiling) rad /= 2;
    data->step++;

    for (int x = xp - rad + 1; x < xp + rad; x++) {
        if ((x & 15) != (data->step & 15)) continue;

        int yd0 = 255;
        int yd1 = 0;

        double ho = 0;

        bool haveHo = false;
        for (int z = zp - rad - 1; z < zp + rad; z++) {
            if (x < 0 || z < -1 || x >= wd || z >= ht) continue;

            int xd = x - xp;
            int zd = z - zp;

            bool ditherBlack = xd * xd + zd * zd > (rad - 2) * (rad - 2);

            int xx = (xo / scale + x - wd / 2) * scale;
            int zz = (zo / scale + z - ht / 2) * scale;

            int samples[16 * 16];
            int nSamples = 0;

            {
                const LevelChunk* c = worldSlot(w, (xx + shift) >> 4, zz >> 4);
                if (!c->isAt((xx + shift) >> 4, zz >> 4) || worldSlotBusy(c) || !c->terrainPopulated) {
                    haveHo = false;
                    continue;
                }
            }
            int liquidDepth = 0;

            double hh = 0;
            if (hasCeiling) {
                int ss = xx + zz * 231871;
                ss = ss * ss * 31287121 + ss * 11;

                samples[nSamples++] = (((ss >> 20) & 1) == 0) ? BLOCK_DIRT : BLOCK_STONE;
                hh = 100;
            } else {

                int yySum = 0;
                for (int xs = 0; xs < scale; xs++) {
                    for (int zs = 0; zs < scale; zs++) {
                        const int gx = xx + shift + xs, gz = zz + zs;
                        int yy = w->heightmap[worldColumn(w, gx, gz)] + 1;
                        int t = 0;
                        if (yy > 1) {
                            bool ok = false;
                            do {
                                ok = true;
                                t = worldBlock(w, gx, yy - 1, gz);
                                if (t == 0) ok = false;
                                else if (yy > 0 && t > 0 && mapColorOf((unsigned char)t) == MaterialColor::NONE)
                                    ok = false;

                                if (!ok) {
                                    yy--;
                                    if (yy <= 0) break;
                                    t = worldBlock(w, gx, yy - 1, gz);
                                }
                            } while (yy > 0 && !ok);

                            if (yy > 0 && t != 0 && materialOf((unsigned char)t).isLiquid()) {
                                int y = yy - 1;
                                int below = 0;
                                do {
                                    below = worldBlock(w, gx, y--, gz);
                                    liquidDepth++;
                                } while (y > 0 && below != 0 && materialOf((unsigned char)below).isLiquid());
                            }
                        }
                        yySum += yy;

                        samples[nSamples++] = t;
                    }
                }
                hh = yySum / (double)(scale * scale);
            }
            liquidDepth /= scale * scale;

            int tBest = dominantTile(samples, nSamples);

            double diff = ((hh - ho) * 4 / (scale + 4)) + (((x + z) & 1) - 0.5) * 0.4;
            int br = 1;
            if (diff > +0.6) br = 2;
            if (diff < -0.6) br = 0;

            int col = 0;
            if (tBest > 0) {
                int mc = mapColorOf((unsigned char)tBest);
                if (mc == MaterialColor::WATER) {
                    diff = (liquidDepth * 0.1) + ((x + z) & 1) * 0.2;
                    br = 1;
                    if (diff < 0.5) br = 2;
                    if (diff > 0.9) br = 0;
                }
                col = mc;
            }

            ho = hh;
            const bool shadeKnown = haveHo;
            haveHo = true;

            if (z < 0) continue;
            if (!shadeKnown) continue;
            if (xd * xd + zd * zd >= rad * rad) continue;
            if (ditherBlack && ((x + z) & 1) == 0) continue;
            unsigned char oldColor = data->colors[x + z * wd];
            unsigned char newColor = (unsigned char)(col * 4 + br);
            if (oldColor != newColor) {
                if (yd0 > z) yd0 = z;
                if (yd1 < z) yd1 = z;
                data->colors[x + z * wd] = newColor;
            }
        }
        if (yd0 <= yd1) data->setDirty(x, yd0, yd1);
    }
}

void MapItem::inventoryTick(ItemInstance* item, Level* level, Entity* owner, int, bool selected) {
    if (level->isClientSide) return;

    MapItemSavedData* data = getSavedData(item, level);
    if (owner && owner->isPlayer()) {
        Player* player = (Player*)owner;

        int ownersAuxValue = level->getAuxValueForMap(player->getXuid(), data->dimension,
                                                      data->x, data->z, data->scale);
        if (ownersAuxValue != item->data) {
            MapItemSavedData* ownersData = getSavedData((short)ownersAuxValue, level);

            ownersData->x = data->x;
            ownersData->z = data->z;
            ownersData->scale = data->scale;
            ownersData->dimension = data->dimension;

            item->data = (short)ownersAuxValue;
            ownersData->tickCarriedBy(player, item);
            ownersData->mergeInMapData(data);

            data = ownersData;
        } else {
            data->tickCarriedBy(player, item);
        }
    }

    if (selected) update(level, owner, data);
}

void MapItem::onCraftedBy(ItemInstance* item, Level* level, Player* player) {
    int mapScale = placementScale();
    int centreXC, centreZC;
    placementCentre(player->x - dimShiftX(g_dimension), player->z, mapScale, &centreXC, &centreZC);

    item->data = (short)level->getAuxValueForMap(player->getXuid(), levelDimensionId(level),
                                                 centreXC, centreZC, mapScale);

    std::string id = mapId(item->data);

    MapItemSavedData* data = getSavedData(item->data, level);
    level->setSavedData(id, data);

    data->scale = (unsigned char)mapScale;
    data->x = centreXC;
    data->z = centreZC;
    data->dimension = (signed char)levelDimensionId(level);
    data->setDirty();
}

void MapItem::giveNewPlayerMap(Level* level, Player* player) {
    int mapScale = placementScale();
    int centreXC, centreZC;
    placementCentre(player->x - dimShiftX(g_dimension), player->z, mapScale, &centreXC, &centreZC);
    ItemInstance map(ITEM_MAP, 1,
                     (short)level->getAuxValueForMap(player->getXuid(), 0, centreXC, centreZC, mapScale));

    Inventory* inv = player->inventory;
    inv->setItem(inv->firstGridSlot() + Inventory::HOTBAR, &map);
}
