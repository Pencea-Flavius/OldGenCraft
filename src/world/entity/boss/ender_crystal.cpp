#include "world/entity/boss/ender_crystal.h"
#include "world/entity/boss/ender_dragon.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/damagesource/damage_source.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "util/mth.h"

EnderCrystal::EnderCrystal(Level* level) : Entity(level), time(0), life(MAX_LIFE) {
    entityRendererId = ER_ENDER_CRYSTAL_RENDERER;
    blocksBuilding = true;
    makeStepSound = false;
    setSize(2.0f, 2.0f);
    heightOffset = bbHeight / 2.0f;
    time = sharedRandom.nextInt(100000);
}

EnderCrystal::EnderCrystal(Level* level, float x, float y, float z) : EnderCrystal(level) {
    setPos(x, y, z);
}

int EnderCrystal::getEntityTypeId() const { return EntityTypes::IdEnderCrystal; }

void EnderCrystal::tick() {
    xo = x; yo = y; zo = z;
    time++;

    const int xt = Mth::floor(x), yt = Mth::floor(y), zt = Mth::floor(z);
    if (worldReady(level->w, xt, zt) && worldBlock(level->w, xt, yt, zt) != BLOCK_FIRE) {
        worldSetTileUpdate(level->w, xt, yt, zt, BLOCK_FIRE, 0);
        worldUpdateLights(level->w);
    }
}

bool EnderCrystal::hurt(const DamageSource& source, int) {

    Entity* by = source.getEntity();
    if (by && by->getEntityTypeId() == EntityTypes::IdEnderDragon) return false;

    if (!removed) {
        life = 0;
        if (life <= 0) {
            remove();
            worldExplode(level->w, x, y, z, 6, false, true, 0);
            for (size_t i = 0; i < level->entities.size(); i++) {
                Entity* e = level->entities[i];
                if (e->getEntityTypeId() == EntityTypes::IdEnderDragon) {
                    ((EnderDragon*)e)->handleCrystalDestroyed(source);
                    break;
                }
            }
        }
    }
    return true;
}
