
#include "world/entity/lightning_bolt.h"
#include "net/net_game.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/tile/fire.h"
#include "platform/audio/sound.h"
#include <cmath>

extern Level g_level;

LightningBolt::LightningBolt(Level* level, float x, float y, float z)
    : super(level), life(START_LIFE), seed(0), flashes(1) {
    entityRendererId = ER_LIGHTNING_RENDERER;
    setSize(0.0f, 0.0f);
    makeStepSound = false;
    moveTo(x, y, z, 0, 0);
    xo = xOld = x; yo = yOld = y; zo = zOld = z;
    seed = sharedRandom.nextLong();

    int xt = (int)floorf(x), yt = (int)floorf(y), zt = (int)floorf(z);
    if (level->getDifficulty() >= 2 && worldReady(level->w, xt, zt)) {
        placeFire(xt, yt, zt);
        for (int i = 0; i < 4; i++)
            placeFire(xt + sharedRandom.nextInt(3) - 1,
                      yt + sharedRandom.nextInt(3) - 1,
                      zt + sharedRandom.nextInt(3) - 1);
    }
}

void LightningBolt::placeFire(int xt, int yt, int zt) {
    World* w = level->w;
    if (g_netClient) return;
    if (worldBlock(w, xt, yt, zt) == 0 && fireMayPlace(w, xt, yt, zt)) firePlace(w, xt, yt, zt);
}

void LightningBolt::tick() {
    xOld = x; yOld = y; zOld = z;
    xo = x; yo = y; zo = z;
    if (life == START_LIFE) {

        soundPlay("ambient.weather.thunder", 1.0f, 0.8f + sharedRandom.nextFloat() * 0.2f);
        level->playSound(x, y, z, "random.explode", 2.0f, 0.5f + sharedRandom.nextFloat() * 0.2f);
    }
    life--;
    if (life < 0) {
        if (flashes == 0) {
            remove();
        } else if (life < -sharedRandom.nextInt(10)) {
            flashes--;
            life = 1;
            seed = sharedRandom.nextLong();
            int xt = (int)floorf(x), yt = (int)floorf(y), zt = (int)floorf(z);
            if (worldReady(level->w, xt, zt)) placeFire(xt, yt, zt);
        }
    }
    if (life >= 0) {
        const float r = 3.0f;
        EntityList hit;
        level->getEntities(this, AABB(x - r, y - r, z - r, x + r, y + 6 + r, z + r), hit);
        for (size_t i = 0; i < hit.size() && !g_netClient; i++) hit[i]->thunderHit();
        level->w->lightningBoltTime = 2;
    }
}

void lightningStrike(World* w, int x, int y, int z) {
    (void)w;
    if (!Entity::hasFreeSlot()) return;
    g_level.addEntity(new LightningBolt(&g_level, (float)x, (float)y, (float)z));
    netBolt(x, y, z);
}
