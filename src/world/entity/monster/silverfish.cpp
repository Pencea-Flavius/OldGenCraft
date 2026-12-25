#include "world/level/game_options.h"
#include "world/entity/monster/silverfish.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/entity/local_player.h"
#include "world/level/world.h"
#include "world/level/tile/tile.h"
#include "world/direction.h"
#include "client/renderer/particle.h"
#include "util/mth.h"

Silverfish::Silverfish(Level* level) : Monster(level), lookForFriends(0) {
    setSize(0.3f, 0.7f);
    entityRendererId = ER_SILVERFISH_RENDERER;
    runSpeed = 0.6f;
    attackDamage = 1;
    makeStepSound = false;
    health = getMaxHealth();
}

int Silverfish::getEntityTypeId() const { return EntityTypes::IdSilverfish; }

Entity* Silverfish::findAttackTarget() {
    return level->getNearestAttackablePlayer(this, 8.0f);
}

bool Silverfish::hurt(const DamageSource& source, int damage) {
    if (lookForFriends <= 0 && (source.getDirectEntity() || source.is(DamageSource::Magic))) lookForFriends = 20;
    return Monster::hurt(source, damage);
}

void Silverfish::checkHurtTarget(Entity* target, float d) {
    if (attackTime <= 0 && d < 1.2f && target->bb.y1 > bb.y0 && target->bb.y0 < bb.y1) {
        attackTime = 20;
        target->hurt(DamageSource::mobAttack(this), attackDamage);
    }
}

void Silverfish::tick() {
    yBodyRot = yRot;
    Monster::tick();
}

void Silverfish::updateAi() {
    Monster::updateAi();
    World* w = level->w;

    if (lookForFriends > 0 && --lookForFriends == 0) {

        const int baseX = Mth::floor(x), baseY = Mth::floor(y), baseZ = Mth::floor(z);
        bool doBreak = false;
        for (int yOff = 0; !doBreak && yOff <= 5 && yOff >= -5; yOff = (yOff <= 0) ? 1 - yOff : 0 - yOff)
            for (int xOff = 0; !doBreak && xOff <= 10 && xOff >= -10; xOff = (xOff <= 0) ? 1 - xOff : 0 - xOff)
                for (int zOff = 0; !doBreak && zOff <= 10 && zOff >= -10; zOff = (zOff <= 0) ? 1 - zOff : 0 - zOff) {
                    const int tx = baseX + xOff, ty = baseY + yOff, tz = baseZ + zOff;
                    if (worldBlock(w, tx, ty, tz) != BLOCK_MONSTER_EGG) continue;
                    if (!gameRule(RULE_MOB_GRIEFING)) {

                        const int host = worldData(w, tx, ty, tz);
                        const unsigned char back = host == MONSTER_HOST_COBBLE ? BLOCK_COBBLESTONE :
                                                   host == MONSTER_HOST_STONEBRICK ? BLOCK_STONE_BRICKS : BLOCK_STONE;
                        worldSetTileUpdate(w, tx, ty, tz, back, 0);
                    } else {
                        particlesDestroyBlock(w, tx, ty, tz, BLOCK_MONSTER_EGG, worldData(w, tx, ty, tz));
                        worldSetTileUpdate(w, tx, ty, tz, BLOCK_AIR, 0);
                    }
                    Tile::tiles[BLOCK_MONSTER_EGG]->destroy(w, tx, ty, tz, 0);
                    if (sharedRandom.nextBoolean()) { doBreak = true; break; }
                }
    }

    if (attackTargetId == 0 && !isPathFinding()) {

        const int tileX = Mth::floor(x), tileY = Mth::floor(y + 0.5f), tileZ = Mth::floor(z);
        const int facing = sharedRandom.nextInt(6);
        const int hx = tileX + Facing::STEP_X[facing], hy = tileY + Facing::STEP_Y[facing], hz = tileZ + Facing::STEP_Z[facing];
        const unsigned char tile = worldBlock(w, hx, hy, hz);
        if (monsterEggIsHost(tile)) {
            worldSetTileUpdate(w, hx, hy, hz, BLOCK_MONSTER_EGG, (unsigned char)monsterEggDataForHost(tile));
            particlesMobDeath(x, y - heightOffset, z, bbWidth, bbHeight);
            remove();
        } else {
            findRandomStrollLocation();
        }
    } else if (attackTargetId != 0 && !isPathFinding()) {
        attackTargetId = 0;
    }
}

float Silverfish::getWalkTargetValue(int x, int y, int z) {
    if (worldBlock(level->w, x, y - 1, z) == BLOCK_STONE) return 10.0f;
    return Monster::getWalkTargetValue(x, y, z);
}
