
#include "world/entity/monster/slime.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob_factory.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/levelgen/biome_colours.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/levelgen/level_source.h"
#include "world/level/storage/level_storage.h"
#include "world/difficulty.h"
#include "world/item/item.h"
#include "client/gui/hud.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "util/mth.h"
#include <cmath>

static const float PIF = 3.14159265f;

Slime::Slime(Level* level) : Mob(level) {

    jumpDelay = 0;
    targetSquish = 0;
    squish = 0;
    oSquish = 0;
    size = 1;

    entityRendererId = ER_SLIME_RENDERER;
    int sz = 1 << (sharedRandom.nextInt(3));
    heightOffset = 0;
    jumpDelay = sharedRandom.nextInt(20) + 10;
    setSize(sz);
}

int Slime::getEntityTypeId() const { return EntityTypes::IdSlime; }
int Slime::getCreatureBaseType() const { return EntityTypes::BaseEnemy; }

void Slime::setSize(int sz) {
    size = sz;
    xpReward = sz;
    Mob::setSize(0.6f * sz, 0.6f * sz);
    setPos(x, y, z);
    health = getMaxHealth();
}

void Slime::addAdditonalSaveData(CompoundTag* tag) {
    Mob::addAdditonalSaveData(tag);
    tag->putInt("Size", getSize() - 1);
}

void Slime::readAdditionalSaveData(CompoundTag* tag) {
    Mob::readAdditionalSaveData(tag);
    setSize(tag->getInt("Size") + 1);
}

void Slime::tick() {
    if (!level->isClientSide && level->getDifficulty() == Difficulty::PEACEFUL && getSize() > 0) {
        removed = true;
    }

    squish = squish + (targetSquish - squish) * .5f;

    oSquish = squish;
    bool wasOnGround = onGround;
    Mob::tick();
    if (onGround && !wasOnGround) {

        int sz = getSize();
        for (int i = 0; i < sz * 8; i++) {
            float dir = sharedRandom.nextFloat() * PIF * 2;
            float d = sharedRandom.nextFloat() * 0.5f + 0.5f;
            float xd = sinf(dir) * sz * 0.5f * d;
            float zd = cosf(dir) * sz * 0.5f * d;
            spawnSquishParticle(x + xd, bb.y0, z + zd);
        }

        if (doPlayLandSound()) {
            level->playSound(this, getSquishSound(), getSoundVolume(),
                             ((sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f) / 0.8f);
        }
        targetSquish = -0.5f;
    }

    else if (!onGround && wasOnGround) {
        targetSquish = 1;
    }
    decreaseSquish();
}

void Slime::spawnSquishParticle(float px, float py, float pz) {
    particlesBreakingItem(px, py, pz, itemFlatIcon(ITEM_SLIMEBALL, 0), 0, 0, 0);
}

Slime* Slime::createChild(int reserve) {
    return (Slime*)MobFactory::createMob(EntityTypes::IdSlime, level, reserve);
}

void Slime::updateAi() {
    checkDespawn();
    if (removed) return;
    LocalPlayer* player = level->getNearestAttackablePlayer(this, 16);
    if (player) lookAt(player, 10, 20);
    if (onGround && jumpDelay-- <= 0) {
        jumpDelay = getJumpDelay();
        if (player) jumpDelay /= 3;
        jumping = true;
        if (doPlayJumpSound()) {
            level->playSound(this, getSquishSound(), getSoundVolume(),
                             ((sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f) * 0.8f);
        }
        xxa = 1 - sharedRandom.nextFloat() * 2;
        yya = (float)1 * getSize();
    } else {
        jumping = false;
        if (onGround) xxa = yya = 0;
    }
}

int Slime::getJumpDelay() { return sharedRandom.nextInt(20) + 10; }

void Slime::remove() {
    int sz = getSize();
    if (!level->isClientSide && sz > 1 && health <= 0) {
        int count = 2 + sharedRandom.nextInt(3);
        for (int i = 0; i < count; i++) {

            if (i == 0 || level->countInstanceOfType(EntityTypes::IdSlime) < 35) {
                float xd = (i % 2 - 0.5f) * sz / 4.0f;
                float zd = (i / 2 - 0.5f) * sz / 4.0f;

                Slime* slime = createChild(i == 0 ? 0 : -1);
                if (!slime) continue;
                slime->setSize(sz / 2);
                slime->moveTo(x + xd, y + 0.5f, z + zd, sharedRandom.nextFloat() * 360, 0);
                level->addEntity(slime);
            }
        }
    }
    Mob::remove();
}

void Slime::playerTouch(Player* player) {
    if (isDealsDamage()) {
        int sz = getSize();
        if (canSee((Entity*)player) && distanceToSqr((Entity*)player) < (0.6f * sz) * (0.6f * sz)) {
            if (((Entity*)player)->hurt(DamageSource::mobAttack(this), getAttackDamage())) {
                level->playSound(this, "mob.slimeattack", 1,
                                 (sharedRandom.nextFloat() - sharedRandom.nextFloat()) * 0.2f + 1.0f);
            }
        }
    }
}

int Slime::getDeathLoot() {
    if (getSize() == 1) return ITEM_SLIMEBALL;
    return 0;
}

bool Slime::canSpawn() {
    if (LevelStorage::getActiveWorldType() == WORLD_TYPE_FLAT && sharedRandom.nextInt(4) != 1)
        return false;

    if ((getSize() == 1 || level->getDifficulty() > Difficulty::PEACEFUL) && y > 50 && y < 70 &&
        worldBiomeAt(level->w, Mth::floor(x), Mth::floor(z)) == LCE_BIOME_SWAMPLAND) {
        static const float MOON[8] = { 1.0f, 0.75f, 0.5f, 0.25f, 0.0f, 0.25f, 0.5f, 0.75f };
        if (sharedRandom.nextFloat() < 0.5f && sharedRandom.nextFloat() < MOON[(level->w->dayTime / TICKS_PER_DAY) % 8] &&
            lightRawAt(level->w, Mth::floor(x), Mth::floor(y), Mth::floor(z)) <= sharedRandom.nextInt(8))
            return Mob::canSpawn();
    }

    const int cx = Mth::floor(x) >> 4, cz = Mth::floor(z) >> 4;
    const int a = (int)((unsigned)cx * (unsigned)cx * 4987142u);
    const int b = (int)((unsigned)cx * 5947611u);
    const int zz = (int)((unsigned)cz * (unsigned)cz);
    const int d = (int)((unsigned)cz * 389711u);
    long long chunkSeed = (LevelStorage::getActiveSeed() + a + b + (long long)zz * 4392871LL + d) ^ 987234911LL;
    gen::Random lcr(chunkSeed);

    if ((getSize() == 1 || level->getDifficulty() > Difficulty::PEACEFUL) &&
        sharedRandom.nextInt(10) == 0 && lcr.nextInt(10) == 0 && y < 40) {
        return Mob::canSpawn();
    }
    return false;
}
