
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include <string.h>

static const int REQUIRED_WOOD_RANGE = 4;

#define W  11
#define WO 5
#define WW (W * W)

void leafFlagNeighbors(World* w, int x, int y, int z, int r) {
    for (int xo = -r; xo <= r; xo++)
    for (int yo = -r; yo <= r; yo++)
    for (int zo = -r; zo <= r; zo++) {
        int xx = x + xo, yy = y + yo, zz = z + zo;
        if (yy < 0 || yy >= WORLD_H || !worldReady(w, xx, zz)) continue;
        unsigned char id = worldBlock(w, xx, yy, zz);
        if (!isLeaf(id)) continue;
        unsigned char d = worldData(w, xx, yy, zz);
        if (d & LEAF_PERSISTENT_BIT) continue;
        worldSetDataNoUpdate(w, xx, yy, zz, (unsigned char)(d | LEAF_UPDATE_BIT));
    }
}

static bool leafReachesWood(World* w, int x, int y, int z) {
    const int r = REQUIRED_WOOD_RANGE;
    static unsigned char seen[W * W * W];
    static unsigned char gen = 0;
    if (++gen == 0) { memset(seen, 0, sizeof seen); gen = 1; }
    static short q[W * W * W];
    int head = 0, tail = 0;
    const int c0 = WO * WW + WO * W + WO;
    q[tail++] = (short)c0;
    seen[c0] = gen;
    static const int step[6] = { -WW, WW, -W, W, -1, 1 };
    for (int d = 1; d <= r && head < tail; d++) {
        const int end = tail;
        for (; head < end; head++) {
            const int c = q[head];
            const int cx = c / WW - WO, cy = (c / W) % W - WO, cz = c % W - WO;
            for (int k = 0; k < 6; k++) {
                const int n = c + step[k];
                if (seen[n] == gen) continue;
                seen[n] = gen;
                const int nx = cx + (k == 1) - (k == 0), ny = cy + (k == 3) - (k == 2), nz = cz + (k == 5) - (k == 4);
                const int xx = x + nx, yy = y + ny, zz = z + nz;
                if (yy < 0 || yy >= WORLD_H || !worldReady(w, xx, zz)) continue;
                const unsigned char t = worldBlock(w, xx, yy, zz);
                if (isLog(t)) return true;
                if (isLeaf(t) && d < r) q[tail++] = (short)n;
            }
        }
    }
    for (int xo = -r; xo <= r; xo++)
        for (int zo = -r; zo <= r; zo++)
            if (!worldReady(w, x + xo, z + zo)) return true;
    return false;
}

void leafDecayTick(World* w, int x, int y, int z) {
    int data = worldData(w, x, y, z);
    if ((data & LEAF_UPDATE_BIT) == 0 || (data & LEAF_PERSISTENT_BIT) != 0) return;

    if (leafReachesWood(w, x, y, z)) {
        worldSetDataNoUpdate(w, x, y, z, (unsigned char)(data & ~LEAF_UPDATE_BIT));
    } else {

        worldSpawnResources(w, x, y, z, worldBlock(w, x, y, z), data);
        worldSetTileUpdate(w, x, y, z, BLOCK_AIR, 0);
    }
}
