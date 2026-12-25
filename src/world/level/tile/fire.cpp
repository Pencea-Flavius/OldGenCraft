#include "world/level/dimension.h"
#include "world/level/levelgen/biome_colours.h"
#include "world/level/tile/portal_tile.h"
#include "world/level/weather.h"
#include "world/level/tile/fire.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "world/level/level.h"
#include "client/renderer/particle.h"
#include "world/level/game_options.h"
#include <stdlib.h>

extern Level g_level;

static inline float fr01() { return (rand() % 100) / 100.0f; }

static int flameOdds[256];
static int burnOdds[256];
static bool s_init = false;

static void setFlammable(int id, int flame, int burn) { flameOdds[id] = flame; burnOdds[id] = burn; }

void fireInitFlammables() {
    if (s_init) return;
    s_init = true;
    for (int i = 0; i < 256; i++) flameOdds[i] = burnOdds[i] = 0;

    setFlammable(BLOCK_PLANKS,   5,  20);

    setFlammable(BLOCK_STAIRS_PLANKS, 5, 20);
    setFlammable(BLOCK_STAIRS_SPRUCE, 5, 20);
    setFlammable(BLOCK_STAIRS_BIRCH,  5, 20);
    setFlammable(BLOCK_STAIRS_JUNGLE, 5, 20);
    setFlammable(BLOCK_WOOD_SLAB,        5, 20);
    setFlammable(BLOCK_WOOD_SLAB_DOUBLE, 5, 20);
    setFlammable(BLOCK_LOG,      5,   5);
    setFlammable(BLOCK_COAL_BLOCK, 5, 5);
    setFlammable(BLOCK_LEAVES,  30,  60);
    setFlammable(BLOCK_BOOKSHELF,30,  20);
    setFlammable(BLOCK_TNT,     15, 100);
    setFlammable(BLOCK_WOOL,    30,  60);
    setFlammable(BLOCK_CARPET,  30,  60);

    setFlammable(BLOCK_FENCE,      5,  20);
    setFlammable(BLOCK_FENCE_GATE, 5,  20);
    setFlammable(BLOCK_SIGN,       5,  20);
    setFlammable(BLOCK_WALL_SIGN,  5,  20);
    setFlammable(BLOCK_TALLGRASS, 60, 100);
    setFlammable(BLOCK_VINE, 15, 100);
    setFlammable(BLOCK_HAY_BLOCK, 60,  20);
    setFlammable(BLOCK_SPONGE,    30,  60);
}

bool fireCanBurn(const World* w, int x, int y, int z) {
    fireInitFlammables();
    return flameOdds[worldBlock(w, x, y, z)] > 0;
}

static int getFlammability(World* w, int x, int y, int z, int odds) {
    int f = flameOdds[worldBlock(w, x, y, z)];
    return f > odds ? f : odds;
}

static bool isValidFireLocation(World* w, int x, int y, int z) {
    return fireCanBurn(w, x + 1, y, z) || fireCanBurn(w, x - 1, y, z) ||
           fireCanBurn(w, x, y - 1, z) || fireCanBurn(w, x, y + 1, z) ||
           fireCanBurn(w, x, y, z - 1) || fireCanBurn(w, x, y, z + 1);
}

static int getFireOdds(World* w, int x, int y, int z) {
    if (worldBlock(w, x, y, z) != BLOCK_AIR) return 0;
    int odds = 0;
    odds = getFlammability(w, x + 1, y, z, odds);
    odds = getFlammability(w, x - 1, y, z, odds);
    odds = getFlammability(w, x, y - 1, z, odds);
    odds = getFlammability(w, x, y + 1, z, odds);
    odds = getFlammability(w, x, y, z - 1, odds);
    odds = getFlammability(w, x, y, z + 1, odds);
    return odds;
}

static void setTile(World* w, int x, int y, int z, unsigned char id) {
    if (y < 0 || y >= WORLD_H || !worldReady(w, x, z)) return;
    worldSetBlockAndData(w, x, y, z, id, 0);
    worldNotifyNeighborsChanged(w, x, y, z);
    worldUpdateLights(w);
}

void firePlace(World* w, int x, int y, int z, int age) {

    if (g_dimension <= 0 && worldBlock(w, x, y - 1, z) == BLOCK_OBSIDIAN &&
        PortalTile::trySpawnPortal(w, x, y, z, true)) return;
    setTile(w, x, y, z, BLOCK_FIRE);
    if (age) worldSetDataNoUpdate(w, x, y, z, (unsigned char)age);

    worldScheduleTick(w, x, y, z, BLOCK_FIRE, FIRE_TICK_DELAY + rand() % 10);
}

void fireExtinguishFx(int x, int y, int z) {

    for (int i = 0; i < 5; i++)
        particlesLargeSmoke((float)x + fr01(), (float)y + 0.3f + fr01() * 0.6f, (float)z + fr01());
    g_level.playSound((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f, "random.fizz", 0.6f, 1.0f);
}

static void extinguish(World* w, int x, int y, int z) {
    for (int i = 0; i < 3; i++)
        particlesLargeSmoke((float)x + fr01(), (float)y + 0.3f + fr01() * 0.6f, (float)z + fr01());
    setTile(w, x, y, z, BLOCK_AIR);
}

static int spreadAge(int age) {
    age += rand() % 5 / 4;
    return age > 15 ? 15 : age;
}

static bool humidAt(const World* w, int x, int z) {
    switch (worldBiomeAt(w, x, z)) {
        case LCE_BIOME_SWAMPLAND: case LCE_BIOME_JUNGLE: case LCE_BIOME_JUNGLE_HILLS:
        case LCE_BIOME_MUSHROOM_ISLAND: case LCE_BIOME_MUSHROOM_ISLAND_SHORE: return true;
    }
    return false;
}

static void checkBurn(World* w, int x, int y, int z, int chance, int age) {
    int odds = burnOdds[worldBlock(w, x, y, z)];
    if ((rand() % chance) < odds) {
        bool wasTnt = worldBlock(w, x, y, z) == BLOCK_TNT;

        if (rand() % (age + 10) < 5 && !weatherIsRainingAt(w, x, y, z) && gameOption(HOST_FIRE_SPREADS))
            firePlace(w, x, y, z, spreadAge(age));
        else                 setTile(w, x, y, z, BLOCK_AIR);

        if (wasTnt) tntSpawnPrimed(w, x, y, z, 80);
    }
}

void fireTileTick(World* w, int x, int y, int z) {
    fireInitFlammables();

    bool infiniBurn = worldBlock(w, x, y - 1, z) == BLOCK_NETHERRACK;

    if (dimIsEnd() && worldBlock(w, x, y - 1, z) == BLOCK_BEDROCK) infiniBurn = true;

    if (!infiniBurn && weatherIsRaining(w) &&
        (weatherIsRainingAt(w, x, y, z) || weatherIsRainingAt(w, x - 1, y, z) ||
         weatherIsRainingAt(w, x + 1, y, z) || weatherIsRainingAt(w, x, y, z - 1) ||
         weatherIsRainingAt(w, x, y, z + 1))) {
        setTile(w, x, y, z, BLOCK_AIR);
        return;
    }

    int age = worldData(w, x, y, z);

    if (age < 15) worldSetDataNoUpdate(w, x, y, z, (unsigned char)(age + rand() % 3 / 2));

    worldScheduleTick(w, x, y, z, BLOCK_FIRE, FIRE_TICK_DELAY + rand() % 10);

    if (!infiniBurn && !isValidFireLocation(w, x, y, z)) {
        if (!isSolidBlocking(worldBlock(w, x, y - 1, z)) || age > 3) extinguish(w, x, y, z);
        return;
    }

    if (!infiniBurn && !fireCanBurn(w, x, y - 1, z)) {
        if (age == 15 && rand() % 4 == 0) { extinguish(w, x, y, z); return; }
    }

    const bool humid = humidAt(w, x, z);
    const int  extra = humid ? -50 : 0;
    checkBurn(w, x + 1, y, z, 300 + extra, age);
    checkBurn(w, x - 1, y, z, 300 + extra, age);
    checkBurn(w, x, y - 1, z, 250 + extra, age);
    checkBurn(w, x, y + 1, z, 250 + extra, age);
    checkBurn(w, x, y, z - 1, 300 + extra, age);
    checkBurn(w, x, y, z + 1, 300 + extra, age);

    particlesLargeSmoke((float)x + fr01(), (float)y + 0.5f + fr01() * 0.5f, (float)z + fr01());
    if (rand() % 24 == 0)
        g_level.playSound((float)x + 0.5f, (float)y + 0.5f, (float)z + 0.5f, "fire.fire",
                          1.0f + fr01(), fr01() * 0.7f + 0.3f);

    if (!gameOption(HOST_FIRE_SPREADS)) return;
    for (int xx = x - 1; xx <= x + 1; xx++) {
        for (int zz = z - 1; zz <= z + 1; zz++) {
            for (int yy = y - 1; yy <= y + 4; yy++) {
                if (xx == x && yy == y && zz == z) continue;
                int rate = 100;
                if (yy > y + 1) rate += (yy - (y + 1)) * 100;
                const int fodds = getFireOdds(w, xx, yy, zz);
                if (fodds <= 0) continue;
                int odds = (fodds + 40) / (age + 30);
                if (humid) odds /= 2;

                if (odds > 0 && (rand() % rate) <= odds &&
                    !(weatherIsRainingAt(w, xx, yy, zz) || weatherIsRainingAt(w, xx - 1, yy, z) ||
                      weatherIsRainingAt(w, xx + 1, yy, zz) || weatherIsRainingAt(w, xx, yy, zz - 1) ||
                      weatherIsRainingAt(w, xx, yy, zz + 1)))
                    firePlace(w, xx, yy, zz, spreadAge(age));
            }
        }
    }
}

bool fireMayPlace(World* w, int x, int y, int z) {
    return isSolidBlocking(worldBlock(w, x, y - 1, z)) || isValidFireLocation(w, x, y, z);
}

bool fireExtinguishAt(World* w, int x, int y, int z, int face) {

    switch (face) {
        case F_LEFT:    x--; break;
        case F_RIGHT:   x++; break;
        case F_DOWN:    y--; break;
        case F_TOP:     y++; break;
        case F_BACK:    z--; break;
        case F_FORWARD: z++; break;
        default: return false;
    }
    if (worldBlock(w, x, y, z) != BLOCK_FIRE) return false;

    fireExtinguishFx(x, y, z);
    setTile(w, x, y, z, BLOCK_AIR);
    return true;
}

void fireNeighborChanged(World* w, int x, int y, int z) {
    if (!isSolidBlocking(worldBlock(w, x, y - 1, z)) && !isValidFireLocation(w, x, y, z))
        extinguish(w, x, y, z);
}
