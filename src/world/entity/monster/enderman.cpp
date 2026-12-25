
#include "world/level/game_options.h"
#include "world/entity/monster/enderman.h"
#include "world/entity/entity_types.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/armor_item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/tile/tile.h"
#include "world/level/tile/material.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include <cmath>

extern World g_world;

bool Enderman::MAY_TAKE[256];

void Enderman::staticCtor() {
    for (int i = 0; i < 256; i++) MAY_TAKE[i] = false;
    MAY_TAKE[BLOCK_GRASS] = true;
    MAY_TAKE[BLOCK_DIRT] = true;
    MAY_TAKE[BLOCK_SAND] = true;
    MAY_TAKE[BLOCK_GRAVEL] = true;
    MAY_TAKE[BLOCK_FLOWER] = true;
    MAY_TAKE[BLOCK_ROSE] = true;
    MAY_TAKE[BLOCK_MUSHROOM_BROWN] = true;
    MAY_TAKE[BLOCK_MUSHROOM_RED] = true;
    MAY_TAKE[BLOCK_TNT] = true;
    MAY_TAKE[BLOCK_CACTUS] = true;
    MAY_TAKE[BLOCK_CLAY] = true;
    MAY_TAKE[BLOCK_PUMPKIN] = true;
    MAY_TAKE[BLOCK_MELON] = true;
    MAY_TAKE[BLOCK_MYCELIUM] = true;
}

Enderman::Enderman(Level* level)
    : Monster(level), carryTile(0), carryData(0), creepy(false), teleportTime(0), aggroTime(0) {
    static bool s_tables = false;
    if (!s_tables) { staticCtor(); s_tables = true; }
    entityRendererId = ER_ENDERMAN_RENDERER;
    runSpeed = 0.2f;
    attackDamage = 7;
    setSize(0.6f, 2.9f);
    footSize = 1;
    health = getMaxHealth();
}

int Enderman::getEntityTypeId() const { return EntityTypes::IdEnderman; }

void Enderman::addAdditonalSaveData(CompoundTag* tag) {
    Monster::addAdditonalSaveData(tag);
    tag->putShort("carried", (short)carryTile);
    tag->putShort("carriedData", (short)carryData);
}

void Enderman::readAdditionalSaveData(CompoundTag* tag) {
    Monster::readAdditionalSaveData(tag);
    carryTile = tag->getShort("carried") & 0xff;
    carryData = tag->getShort("carriedData") & 0xff;
}

Entity* Enderman::findAttackTarget() {
    LocalPlayer* player = level->getNearestAttackablePlayer(this, 64);
    if (!player) return 0;
    if (isLookingAtMe(player)) {
        if (aggroTime++ == 5) {
            aggroTime = 0;

            if (!creepy) level->playSound(this, "mob.endermen.stare", 2.5f, 1.0f);
            creepy = true;
            return (Entity*)player;
        }
    } else {
        aggroTime = 0;
    }
    return 0;
}

bool Enderman::isLookingAtMe(Player* player) {
    ItemInstance* helmet = player->getArmor(ArmorItem::SLOT_HEAD);
    if (helmet && !helmet->isNull() && helmet->id == BLOCK_PUMPKIN) return false;

    const float yr = player->yRot * Mth::PI / 180.0f, xr = player->xRot * Mth::PI / 180.0f;
    float lx = -cosf(xr) * sinf(yr), ly = sinf(xr), lz = cosf(xr) * cosf(yr);
    float ll = sqrtf(lx * lx + ly * ly + lz * lz);
    if (ll > 1e-6f) { lx /= ll; ly /= ll; lz /= ll; }

    float dx = x - player->x;
    float dy = (y + getHeadHeight()) - (player->y + player->getHeadHeight());
    float dz = z - player->z;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    if (dist < 1e-6f) return false;
    dx /= dist; dy /= dist; dz /= dist;
    float dot = lx * dx + ly * dy + lz * dz;
    if (dot > 1 - 0.025f / dist) return player->canSee(this);
    return false;
}

static void endermanSetTile(int xt, int yt, int zt, int id, int data) {
    worldSetBlockAndData(&g_world, xt, yt, zt, (unsigned char)id, (unsigned char)data);
    worldNotifyNeighborsChanged(&g_world, xt, yt, zt);

    worldRebuildRegionNow(&g_world, xt, yt, zt, xt, yt, zt, false);
}

void Enderman::aiStep() {
    if (isInWaterOrRain()) hurt(DamageSource::drown, 1);

    runSpeed = getTarget() != 0 ? 6.5f : 0.3f;

    if (!level->isClientSide && gameRule(RULE_MOB_GRIEFING)) {
        if (carryTile == 0) {
            if (sharedRandom.nextInt(20) == 0) {
                int xt = Mth::floor(x - 2 + sharedRandom.nextFloat() * 4);
                int yt = Mth::floor(y + sharedRandom.nextFloat() * 3);
                int zt = Mth::floor(z - 2 + sharedRandom.nextFloat() * 4);
                int t = level->getTile(xt, yt, zt);
                if (MAY_TAKE[t & 0xff]) {
                    carryTile = t;
                    carryData = level->getData(xt, yt, zt);
                    endermanSetTile(xt, yt, zt, 0, 0);
                }
            }
        } else {
            if (sharedRandom.nextInt(2000) == 0) {
                int xt = Mth::floor(x - 1 + sharedRandom.nextFloat() * 2);
                int yt = Mth::floor(y + sharedRandom.nextFloat() * 2);
                int zt = Mth::floor(z - 1 + sharedRandom.nextFloat() * 2);
                int t = level->getTile(xt, yt, zt);
                int bt = level->getTile(xt, yt - 1, zt);
                if (t == 0 && bt > 0 && isCubeShaped((unsigned char)bt)) {
                    endermanSetTile(xt, yt, zt, carryTile, carryData);
                    carryTile = 0;
                }
            }
        }
    }

    for (int i = 0; i < 2; i++) {
        particlesEnder(x + (sharedRandom.nextFloat() - 0.5f) * bbWidth,
                       y + sharedRandom.nextFloat() * bbHeight - 0.25f,
                       z + (sharedRandom.nextFloat() - 0.5f) * bbWidth,
                       (sharedRandom.nextFloat() - 0.5f) * 2, -sharedRandom.nextFloat(),
                       (sharedRandom.nextFloat() - 0.5f) * 2);
    }

    if (worldIsDay() && !level->isClientSide) {
        float br = getBrightness(1);
        if (br > 0.5f) {
            if (worldCanSeeSky(level->w, Mth::floor(x), Mth::floor(y), Mth::floor(z)) &&
                sharedRandom.nextFloat() * 30 < (br - 0.4f) * 2) {

                setTarget(0);
                creepy = false;
                teleport();
            }
        }
    }

    if (isInWaterOrRain() || isOnFire()) {
        setTarget(0);
        creepy = false;
        teleport();
    }

    jumping = false;
    Entity* attackTarget = getTarget();
    if (attackTarget) lookAt(attackTarget, 100, 100);

    if (!level->isClientSide && isAlive()) {
        if (attackTarget) {
            if (attackTarget->isPlayer() && isLookingAtMe((Player*)attackTarget)) {
                xxa = yya = 0;
                runSpeed = 0;
                if (attackTarget->distanceToSqr(this) < 4 * 4) teleport();
                teleportTime = 0;
            } else if (attackTarget->distanceToSqr(this) > 16 * 16) {
                if (teleportTime++ >= 30) {
                    if (teleportTowards(attackTarget)) teleportTime = 0;
                }
            }
        } else {
            creepy = false;
            teleportTime = 0;
        }
    }

    Monster::aiStep();
}

bool Enderman::teleport() {
    float xx = x + (sharedRandom.nextFloat() - 0.5f) * 64;
    float yy = y + (sharedRandom.nextInt(64) - 32);
    float zz = z + (sharedRandom.nextFloat() - 0.5f) * 64;
    return teleport(xx, yy, zz);
}

bool Enderman::teleportTowards(Entity* e) {

    float dx = x - e->x;
    float dy = bb.y0 + bbHeight / 2 - e->y + e->getHeadHeight();
    float dz = z - e->z;
    float len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 1e-4f) return false;
    dx /= len; dy /= len; dz /= len;
    const float d = 16;
    float xx = x + (sharedRandom.nextFloat() - 0.5f) * 8 - dx * d;
    float yy = y + (sharedRandom.nextInt(16) - 8) - dy * d;
    float zz = z + (sharedRandom.nextFloat() - 0.5f) * 8 - dz * d;
    return teleport(xx, yy, zz);
}

bool Enderman::teleport(float xx, float yy, float zz) {
    float xo = x, yo = y, zo = z;
    x = xx; y = yy; z = zz;
    bool ok = false;
    int xt = Mth::floor(x), yt = Mth::floor(y), zt = Mth::floor(z);

    if (level->hasChunksAt(xt, yt, zt, xt, yt, zt)) {
        bool landed = false;
        while (!landed && yt > 0) {
            int t = level->getTile(xt, yt - 1, zt);
            if (t == 0 || !materialOf((unsigned char)t).blocksMotion()) {
                y--;
                yt--;
            } else {
                landed = true;
            }
        }
        if (landed) {
            setPos(x, y, z);
            if (level->getCubes(this, bb).empty() && !level->containsAnyLiquid(bb)) ok = true;
        }
    }

    if (!ok) {
        setPos(xo, yo, zo);
        return false;
    }

    const int count = 128;
    for (int i = 0; i < count; i++) {
        float d = i / (count - 1.0f);
        float xa = (sharedRandom.nextFloat() - 0.5f) * 0.2f;
        float ya = (sharedRandom.nextFloat() - 0.5f) * 0.2f;
        float za = (sharedRandom.nextFloat() - 0.5f) * 0.2f;
        float px = xo + (x - xo) * d + (sharedRandom.nextFloat() - 0.5f) * bbWidth * 2;
        float py = yo + (y - yo) * d + sharedRandom.nextFloat() * bbHeight;
        float pz = zo + (z - zo) * d + (sharedRandom.nextFloat() - 0.5f) * bbWidth * 2;
        particlesEnder(px, py, pz, xa, ya, za);
    }
    level->playSound(xo, yo, zo, "mob.endermen.portal", 1, 1);
    level->playSound(this, "mob.endermen.portal", 1, 1);

    xOld = this->xo = x; yOld = this->yo = y; zOld = this->zo = z;
    return true;
}

bool Enderman::hurt(const DamageSource& source, int damage) {
    if (source.indirect) {
        for (int i = 0; i < 64; i++) {
            if (teleport()) return true;
        }
        return false;
    }
    if (!Monster::hurt(source, damage)) return false;

    if (source.getEntity() && isAlive() && getTarget()) {
        if (!creepy) level->playSound(this, "mob.endermen.stare", 2.5f, 1.0f);
        creepy = true;
    }
    return true;
}

int Enderman::getDeathLoot() { return ITEM_ENDER_PEARL; }

void Enderman::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    int loot = getDeathLoot();
    if (loot > 0) {
        int count = sharedRandom.nextInt(2 + playerBonusLevel);
        for (int i = 0; i < count; i++) spawnAtLocation(loot, 1);
    }
}
