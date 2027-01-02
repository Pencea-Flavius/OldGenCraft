
#include "platform/sys.h"
#include "world/level/game_options.h"
#include <cstring>
#include "world/level/dimension.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/weather.h"

extern Level g_level;
#include "world/level/tile/redstone_ore.h"
#include "world/level/tile/fire.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"
#include "client/renderer/particle.h"
#include "platform/audio/sound.h"

#include <stdlib.h>
#include <math.h>
bool g_worldSettling = false;
#include "util/prof.h"

bool liquidStopsWater(unsigned char id) {
    return id == BLOCK_REEDS || isSign(id) || isLadder(id) || isDoor(id);
}

static bool isWaterBlocking(const World* w, int x, int y, int z) {
    unsigned char id = worldBlock(w, x, y, z);
    if (id == BLOCK_AIR) return false;
    if (liquidStopsWater(id)) return true;

    const Material& m = materialOf(id);
    return &m == &Material::portal || m.blocksMotion();
}

static int getFlowDepth(const World* w, int x, int y, int z, unsigned char liquidId) {
    if (!sameLiquid(worldBlock(w, x, y, z), liquidId)) return -1;
    int d = worldData(w, x, y, z);
    if (d >= 8) d = 0;
    return d;
}

static inline bool blocksFlow(unsigned char id) {
    return materialOf(id).blocksMotion();
}

static bool liquidSolidFace(const World* w, int x, int y, int z, unsigned char liquidId) {
    unsigned char id = worldBlock(w, x, y, z);
    if (sameLiquid(id, liquidId)) return false;
    if (id == BLOCK_ICE) return false;
    return materialOf(id).isSolid();
}

void liquidFlow(const World* w, int x, int y, int z, unsigned char id,
                float* fx, float* fy, float* fz) {
    float flowX = 0.0f, flowY = 0.0f, flowZ = 0.0f;
    int mid = getFlowDepth(w, x, y, z, id);
    for (int d = 0; d < 4; d++) {
        int xt = x, yt = y, zt = z;
        if (d == 0) xt--;
        if (d == 1) zt--;
        if (d == 2) xt++;
        if (d == 3) zt++;

        int t = getFlowDepth(w, xt, yt, zt, id);
        if (t < 0) {
            if (!blocksFlow(worldBlock(w, xt, yt, zt))) {
                t = getFlowDepth(w, xt, yt - 1, zt, id);
                if (t >= 0) {
                    int dir = t - (mid - 8);
                    flowX += (float)((xt - x) * dir);
                    flowY += (float)((yt - y) * dir);
                    flowZ += (float)((zt - z) * dir);
                }
            }
        } else {
            int dir = t - mid;
            flowX += (float)((xt - x) * dir);
            flowY += (float)((yt - y) * dir);
            flowZ += (float)((zt - z) * dir);
        }
    }
    float len = sqrtf(flowX * flowX + flowY * flowY + flowZ * flowZ);
    if (len > 0.0f) { flowX /= len; flowY /= len; flowZ /= len; }
    if (worldData(w, x, y, z) >= 8) {
        if (liquidSolidFace(w, x, y, z - 1, id) || liquidSolidFace(w, x, y, z + 1, id) ||
            liquidSolidFace(w, x - 1, y, z, id) || liquidSolidFace(w, x + 1, y, z, id) ||
            liquidSolidFace(w, x, y + 1, z - 1, id) || liquidSolidFace(w, x, y + 1, z + 1, id) ||
            liquidSolidFace(w, x - 1, y + 1, z, id) || liquidSolidFace(w, x + 1, y + 1, z, id)) {
            flowY -= 6.0f;
            len = sqrtf(flowX * flowX + flowY * flowY + flowZ * flowZ);
            flowX /= len; flowY /= len; flowZ /= len;
        }
    }
    *fx = flowX; *fy = flowY; *fz = flowZ;
}

static int getDepth(const World* w, int x, int y, int z, unsigned char liquidId) {
    if (!sameLiquid(worldBlock(w, x, y, z), liquidId)) return -1;
    return worldData(w, x, y, z);
}

static int getHighest(const World* w, int x, int y, int z, int highest, int* maxCount, unsigned char liquidId) {
    int depth = getDepth(w, x, y, z, liquidId);
    if (depth < 0) return highest;
    if (depth == 0) (*maxCount)++;
    if (depth >= 8) depth = 0;

    if (highest < 0 || depth < highest) {
        return depth;
    }
    return highest;
}

namespace {
struct SpreadCache {
    const World* w;
    int x0, y, z0;
    unsigned char liquid;

    unsigned char st[11 * 11];
    unsigned char& slot(int x, int z) { return st[(x - x0 + 5) * 11 + (z - z0 + 5)]; }

    unsigned char at(int x, int z) {
        unsigned char& s = slot(x, z);
        if (!(s & 1)) {
            s |= 1;
            if (isWaterBlocking(w, x, y, z)) s |= 2;
            else if (sameLiquid(worldBlock(w, x, y, z), liquid) && worldData(w, x, y, z) == 0) s |= 4;
        }
        return s;
    }
    bool blockingBelow(int x, int z) {
        unsigned char& s = slot(x, z);
        if (!(s & 8)) { s |= 8; if (isWaterBlocking(w, x, y - 1, z)) s |= 16; }
        return (s & 16) != 0;
    }
};

unsigned short s_memoGen[11 * 11][4][5];
unsigned short s_memoVal[11 * 11][4][5];
unsigned short s_spreadGen = 0;
}

static int getSlopeDistance(SpreadCache& c, int x, int z, int pass, int from) {
    const int cell = (x - c.x0 + 5) * 11 + (z - c.z0 + 5);
    unsigned short& gen = s_memoGen[cell][from][pass];
    if (gen == s_spreadGen) return s_memoVal[cell][from][pass];
    int lowest = 1000;
    for (int d = 0; d < 4; d++) {
        if (d == 0 && from == 1) continue;
        if (d == 1 && from == 0) continue;
        if (d == 2 && from == 3) continue;
        if (d == 3 && from == 2) continue;

        int xx = x, zz = z;
        if (d == 0) xx--;
        if (d == 1) xx++;
        if (d == 2) zz--;
        if (d == 3) zz++;

        if (c.at(xx, zz) & 6) continue;
        if (!c.blockingBelow(xx, zz)) return pass;
        if (pass < 4) {
            int v = getSlopeDistance(c, xx, zz, pass + 1, d);
            if (v < lowest) lowest = v;
        }
    }
    gen = s_spreadGen;
    s_memoVal[cell][from][pass] = (unsigned short)lowest;
    return lowest;
}

static void getSpread(const World* w, int x, int y, int z, unsigned char liquidId, bool* result) {
    SpreadCache c;
    c.w = w; c.x0 = x; c.y = y; c.z0 = z; c.liquid = liquidId;
    memset(c.st, 0, sizeof(c.st));
    if (++s_spreadGen == 0) {
        memset(s_memoGen, 0, sizeof(s_memoGen));
        s_spreadGen = 1;
    }
    int dist[4];
    for (int d = 0; d < 4; d++) {
        dist[d] = 1000;
        int xx = x, zz = z;
        if (d == 0) xx--;
        if (d == 1) xx++;
        if (d == 2) zz--;
        if (d == 3) zz++;

        if (c.at(xx, zz) & 6) continue;
        dist[d] = c.blockingBelow(xx, zz) ? getSlopeDistance(c, xx, zz, 1, d) : 0;
    }

    int lowest = dist[0];
    for (int d = 1; d < 4; d++) {
        if (dist[d] < lowest) lowest = dist[d];
    }

    for (int d = 0; d < 4; d++) {
        result[d] = (dist[d] == lowest);
    }
}

void liquidGetSpread(const World* w, int x, int y, int z, unsigned char liquidId, bool* result) {
    getSpread(w, x, y, z, liquidId, result);
}

static bool canSpreadTo(const World* w, int x, int y, int z, unsigned char liquidId) {
    unsigned char id = worldBlock(w, x, y, z);
    if (sameLiquid(id, liquidId)) return false;
    if (isLavaId(id)) return false;
    return !isWaterBlocking(w, x, y, z);
}

static void setStatic(World* w, int x, int y, int z, unsigned char id) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return;
    blockPut(w, x, y, z, calmOf(id));
}

static void wakeLiquid(World* w, int x, int y, int z, unsigned char liquidId) {
    unsigned char nb = worldBlock(w, x, y, z);
    if (!sameLiquid(nb, liquidId)) return;
    unsigned char dyn = dynOf(nb);
    if (nb != dyn) blockPut(w, x, y, z, dyn);
    worldScheduleTick(w, x, y, z, dyn, liquidTickDelay(dyn));
}

extern bool g_worldBuilt;
static void fizz(int x, int y, int z) {

    if (g_worldBuilt) {
        float pitch = 2.6f + ((rand() % 1000) / 1000.0f - (rand() % 1000) / 1000.0f) * 0.8f;

        g_level.playSound((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f, "random.fizz", 0.5f, pitch);
    }
    for (int i = 0; i < 8; i++)
        particlesLargeSmoke((float)x + (rand() % 100) / 100.0f, (float)y + 1.2f, (float)z + (rand() % 100) / 100.0f);
}

static void hardenLava(World* w, int x, int y, int z) {
    unsigned char id = worldBlock(w, x, y, z);
    if (!isLavaId(id)) return;
    bool water = isWaterId(worldBlock(w, x - 1, y, z)) || isWaterId(worldBlock(w, x + 1, y, z))
              || isWaterId(worldBlock(w, x, y, z - 1)) || isWaterId(worldBlock(w, x, y, z + 1))
              || isWaterId(worldBlock(w, x, y + 1, z));
    if (!water) return;
    int d = worldData(w, x, y, z);
    bool hardened = true;
    if (d == 0)            worldSetBlockAndData(w, x, y, z, BLOCK_OBSIDIAN, 0);
    else if (d <= 4)       worldSetBlockAndData(w, x, y, z, BLOCK_COBBLESTONE, 0);
    else hardened = false;
    fizz(x, y, z);
    if (!hardened) return;

    static const signed char nb6[6][3] = {{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};
    for (int i = 0; i < 6; i++) {
        int nx = x + nb6[i][0], ny = y + nb6[i][1], nz = z + nb6[i][2];
        wakeLiquid(w, nx, ny, nz, BLOCK_LAVA);
        wakeLiquid(w, nx, ny, nz, BLOCK_WATER);
    }
}

static void checkHarden(World* w, int x, int y, int z) {
    static const signed char nb6[7][3] = {{0,0,0},{-1,0,0},{1,0,0},{0,-1,0},{0,1,0},{0,0,-1},{0,0,1}};
    for (int d = 0; d < 7; d++)
        hardenLava(w, x + nb6[d][0], y + nb6[d][1], z + nb6[d][2]);
}

static void neighborChanged(World* w, int x, int y, int z, int type) {
    unsigned char nb = worldBlock(w, x, y, z);
    if (isLiquidId(nb)) wakeLiquid(w, x, y, z, dynOf(nb));
    tileNeighborChanged(w, x, y, z, type);
}

void worldNeighborChanged(World* w, int x, int y, int z, int type) { neighborChanged(w, x, y, z, type); }

void worldUpdateNeighborsAt(World* w, int x, int y, int z, int type) {
    neighborChanged(w, x - 1, y, z, type);
    neighborChanged(w, x + 1, y, z, type);
    neighborChanged(w, x, y - 1, z, type);
    neighborChanged(w, x, y + 1, z, type);
    neighborChanged(w, x, y, z - 1, type);
    neighborChanged(w, x, y, z + 1, type);
}

bool worldGetDirectSignal(World* w, int x, int y, int z, int dir) {
    int t = worldBlock(w, x, y, z);
    if (t == 0) return false;
    return Tile::tiles[t]->getDirectSignal(w, x, y, z, dir);
}

bool worldHasDirectSignal(World* w, int x, int y, int z) {
    if (worldGetDirectSignal(w, x, y - 1, z, 0)) return true;
    if (worldGetDirectSignal(w, x, y + 1, z, 1)) return true;
    if (worldGetDirectSignal(w, x, y, z - 1, 2)) return true;
    if (worldGetDirectSignal(w, x, y, z + 1, 3)) return true;
    if (worldGetDirectSignal(w, x - 1, y, z, 4)) return true;
    if (worldGetDirectSignal(w, x + 1, y, z, 5)) return true;
    return false;
}

bool worldGetSignal(World* w, int x, int y, int z, int dir) {

    unsigned char t = worldBlock(w, x, y, z);
    if (t && Tile::tiles[t]->material->isSolidBlocking() && Tile::tiles[t]->cube && !Tile::tiles[t]->isSignalSource())
        return worldHasDirectSignal(w, x, y, z);
    if (t == 0) return false;
    return Tile::tiles[t]->getSignal(w, x, y, z, dir);
}

bool worldHasNeighborSignal(World* w, int x, int y, int z) {
    if (worldGetSignal(w, x, y - 1, z, 0)) return true;
    if (worldGetSignal(w, x, y + 1, z, 1)) return true;
    if (worldGetSignal(w, x, y, z - 1, 2)) return true;
    if (worldGetSignal(w, x, y, z + 1, 3)) return true;
    if (worldGetSignal(w, x - 1, y, z, 4)) return true;
    if (worldGetSignal(w, x + 1, y, z, 5)) return true;
    return false;
}

void worldUpdateNeighbors(World* w, int x, int y, int z, unsigned char liquidId) {
    (void)liquidId;
    worldUpdateNeighborsAt(w, x, y, z, worldBlock(w, x, y, z));
    checkHarden(w, x, y, z);
}

void worldNotifyNeighborsChanged(World* w, int x, int y, int z) {

    worldUpdateNeighborsAt(w, x, y, z, worldBlock(w, x, y, z));
    checkHarden(w, x, y, z);
}

bool worldSetTileUpdate(World* w, int x, int y, int z, unsigned char id, unsigned char data) {
    if (!worldSetBlockAndData(w, x, y, z, id, data)) return false;
    worldNotifyNeighborsChanged(w, x, y, z);
    return true;
}

static void trySpreadTo(World* w, int x, int y, int z, int neighbor, unsigned char liquidId) {
    if (canSpreadTo(w, x, y, z, liquidId)) {

        unsigned char flooded = worldBlock(w, x, y, z);
        if (flooded != BLOCK_AIR) {
            if (isLavaId(liquidId)) fizz(x, y, z);
            else if (flooded == BLOCK_FIRE) fireExtinguishFx(x, y, z);
            else if (!isLiquidId(flooded))
                worldSpawnResources(w, x, y, z, flooded, worldData(w, x, y, z));
        }
        worldSetBlockAndData(w, x, y, z, liquidId, neighbor);
        worldScheduleTick(w, x, y, z, liquidId, liquidTickDelay(liquidId));
        worldUpdateNeighbors(w, x, y, z, liquidId);
    }
}

static void tickLiquid(World* w, int x, int y, int z, unsigned char id) {
    int depth = getDepth(w, x, y, z, id);
    if (depth < 0) return;

    int dropOff = 1;
    if (isLavaId(id) && !dimUltraWarm()) dropOff = 2;

    if (depth > 0) {
        int highest = -100;
        int maxCount = 0;
        highest = getHighest(w, x - 1, y, z, highest, &maxCount, id);
        highest = getHighest(w, x + 1, y, z, highest, &maxCount, id);
        highest = getHighest(w, x, y, z - 1, highest, &maxCount, id);
        highest = getHighest(w, x, y, z + 1, highest, &maxCount, id);

        int newDepth = highest + dropOff;
        if (newDepth >= 8 || highest < 0) {
            newDepth = -1;
        }

        int above = getDepth(w, x, y + 1, z, id);
        if (above >= 0) {
            if (above >= 8) newDepth = above;
            else newDepth = above + 8;
        }

        if (maxCount >= 2 && isWaterId(id)) {
            unsigned char below = worldBlock(w, x, y - 1, z);
            if (materialOf(below).isSolid()) {
                newDepth = 0;
            } else if (sameLiquid(below, id) && worldData(w, x, y - 1, z) == 0) {
                newDepth = 0;
            }
        }

        int tickDelay = liquidTickDelay(id);
        if (isLavaId(id) && depth <= 7 && newDepth <= 7 && newDepth > depth) {
            if (rand() % 4 != 0) tickDelay *= 4;
        }

        if (newDepth != depth) {
            depth = newDepth;
            if (depth < 0) {

                worldSetBlockAndData(w, x, y, z, BLOCK_AIR, 0);
                worldUpdateNeighbors(w, x, y, z, id);
            } else {
                worldSetData(w, x, y, z, depth);
                worldScheduleTick(w, x, y, z, id, tickDelay);
                worldUpdateNeighbors(w, x, y, z, id);
            }
        } else {
            setStatic(w, x, y, z, id);
        }
    } else {
        setStatic(w, x, y, z, id);
    }

    if (depth < 0) return;

    if (canSpreadTo(w, x, y - 1, z, id)) {

        if (isLavaId(id) && isWaterId(worldBlock(w, x, y - 1, z))) {
            worldSetBlockAndData(w, x, y - 1, z, BLOCK_STONE, 0);
            fizz(x, y - 1, z);

            worldUpdateNeighbors(w, x, y - 1, z, BLOCK_WATER);
            return;
        }

        trySpreadTo(w, x, y - 1, z, depth >= 8 ? depth : depth + 8, id);
    } else if (depth >= 0 && (depth == 0 || isWaterBlocking(w, x, y - 1, z))) {
        bool spreads[4];
        getSpread(w, x, y, z, id, spreads);
        int neighbor = depth + dropOff;
        if (depth >= 8) {
            neighbor = 1;
        }
        if (neighbor >= 8) return;

        if (spreads[0]) trySpreadTo(w, x - 1, y, z, neighbor, id);
        if (spreads[1]) trySpreadTo(w, x + 1, y, z, neighbor, id);
        if (spreads[2]) trySpreadTo(w, x, y, z - 1, neighbor, id);
        if (spreads[3]) trySpreadTo(w, x, y, z + 1, neighbor, id);
    }
}

static void scheduleFire(World* w, int x, int y, int z) {
    worldScheduleTick(w, x, y, z, BLOCK_FIRE, FIRE_TICK_DELAY + rand() % 10);
}

void worldScheduleChunkTicks(World* w, int cx, int cz) {

    bool hasTick[N_SECTIONS];
    for (int si = 0; si < N_SECTIONS; si++) {
        unsigned char u;
        hasTick[si] = !blockSectionUniform(w, cx * 16, si * SECTION_SY, cz * 16, &u)
                      || isLiquidId(u) || u == BLOCK_FIRE
                      || u == BLOCK_ORE_REDSTONE_LIT;
    }
    bool any = false;
    for (int si = 0; si < N_SECTIONS; si++) any |= hasTick[si];
    if (!any) return;

    unsigned char col[WORLD_H];
    for (int lx = 0; lx < 16; lx++)
    for (int lz = 0; lz < 16; lz++) {
        int x = cx * 16 + lx, z = cz * 16 + lz;
        blockColumnGet(w, x, z, col);
        for (int y = 0; y < WORLD_H; y++) {
            if (!hasTick[y >> 4]) { y |= (SECTION_SY - 1); continue; }
            unsigned char id = col[y];
            if (id == BLOCK_FIRE) { scheduleFire(w, x, y, z); continue; }
            if (id == BLOCK_ORE_REDSTONE_LIT) { worldScheduleTick(w, x, y, z, id, REDSTONE_LIT_DELAY); continue; }

            if (id == BLOCK_REPEATER_OFF || id == BLOCK_REPEATER_ON || id == BLOCK_COMPARATOR) {
                Tile::tiles[id]->neighborChanged(w, x, y, z, 0);
                continue;
            }
            if (id == BLOCK_REDSTONE_TORCH_ON || id == BLOCK_REDSTONE_TORCH_OFF ||
                id == BLOCK_REDSTONE_LAMP_LIT || id == BLOCK_BUTTON_STONE || id == BLOCK_BUTTON_WOOD ||
                id == BLOCK_PRESSURE_PLATE_STONE || id == BLOCK_PRESSURE_PLATE_WOOD ||
                id == BLOCK_PRESSURE_PLATE_GOLD || id == BLOCK_PRESSURE_PLATE_IRON || id == BLOCK_DAYLIGHT_SENSOR ||
                id == BLOCK_DETECTOR_RAIL || id == BLOCK_TRIPWIRE || id == BLOCK_TRIPWIRE_HOOK) {
                worldScheduleTick(w, x, y, z, id, Tile::tiles[id]->getTickDelay());
                continue;
            }
            if (!isLiquidId(id)) continue;
            if (worldData(w, x, y, z) == 0) continue;

            if (id != dynOf(id)) continue;
            worldScheduleTick(w, x, y, z, id, liquidTickDelay(id));
        }
    }
}

static void tickPendingTicks(World* w);

void worldTickShown(World* w) {
    w->time++;
    if (gameRule(RULE_DAYLIGHT_CYCLE)) w->dayTime++;
    w->rainTime = w->thunderTime = 1 << 20;
    weatherTick(w);
    worldUpdateSkyDarken(w);
}

void worldTick(World* w) {
    DimScope dim;
    worldRunTileEvents(w);
    w->time++;

    if (gameRule(RULE_DAYLIGHT_CYCLE)) w->dayTime++;
    weatherTick(w);
    worldUpdateSkyDarken(w);

    profBegin(PROF_TRAND);
    tileRandomTick(w);
    profEnd(PROF_TRAND);

    tickPendingTicks(w);
    worldRunTileEvents(w);
}

static void tickPendingTicks(World* w) {
    profAdd(PROFC_PENDLIST, (int)w->tickNextTickList.size());
    if (w->tickNextTickList.empty()) return;

    const unsigned int TICK_BUDGET_US = g_worldSettling ? 25000 : 4000;

    profBegin(PROF_TPEND);
    unsigned int tStart = sysTimeUs();
    std::vector<TickNextTickData>& q = w->tickNextTickList;
    size_t count = q.size();
    for (size_t i = 0; i < count && !q.empty(); i++) {
        if (q.front().delay > w->time) break;
        std::pop_heap(q.begin(), q.end(), TickLater());
        TickNextTickData td = q.back();
        q.pop_back();

        w->tickSet.erase(tickKey(w, td.x, td.y, td.z, td.tileId));

        dimensionAt((float)td.x);
        unsigned char currentId = worldBlock(w, td.x, td.y, td.z);
        if (currentId == td.tileId) {
            if (isLeaf(currentId))         leafDecayTick(w, td.x, td.y, td.z);
            else if (currentId == BLOCK_ORE_REDSTONE_LIT) redstoneOreRevert(w, td.x, td.y, td.z);
            else if (currentId == BLOCK_FIRE) fireTileTick(w, td.x, td.y, td.z);

            else if (Tile::tiles[currentId]->scheduledTick) Tile::tiles[currentId]->tick(w, td.x, td.y, td.z);
            else                           tickLiquid(w, td.x, td.y, td.z, currentId);
        }
        if (sysTimeUs() - tStart >= TICK_BUDGET_US) break;
    }
    profEnd(PROF_TPEND);
}
