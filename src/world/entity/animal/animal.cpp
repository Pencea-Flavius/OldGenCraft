#include "world/entity/animal/animal.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/entity_types.h"
#include "nbt/compound_tag.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item_instance.h"
#include "world/item/item.h"
#include "client/renderer/particle.h"
#include <cmath>

Animal::Animal(Level* level) : AgableMob(level) { setDespawnProtected(); }

void Animal::setDespawnProtected() {
    int xt = (int)floorf(x), zt = (int)floorf(z);
    minWanderX = maxWanderX = xt;
    minWanderZ = maxWanderZ = zt;
    despawnProtected = true;
}

void Animal::updateDespawnProtectedState() {
    if (!despawnProtected) return;
    int xt = (int)floorf(x), zt = (int)floorf(z);
    if (xt > maxWanderX) maxWanderX = xt;
    if (xt < minWanderX) minWanderX = xt;
    if (zt > maxWanderZ) maxWanderZ = zt;
    if (zt < minWanderZ) minWanderZ = zt;
    if ((maxWanderX - minWanderX) > MAX_WANDER_DISTANCE ||
        (maxWanderZ - minWanderZ) > MAX_WANDER_DISTANCE)
        despawnProtected = false;
}

void Animal::aiStep() {
    updateDespawnProtectedState();
    AgableMob::aiStep();

    if (getAge() != 0) inLove = 0;
    if (inLove > 0) {
        if ((--inLove & 0xF) == 0) {
            float px = x + (sharedRandom.nextFloat() * bbWidth * 2.0f) - bbWidth;
            float py = (y - heightOffset) + 0.5f + sharedRandom.nextFloat() * bbHeight;
            float pz = z + (sharedRandom.nextFloat() * bbWidth * 2.0f) - bbWidth;
            particlesHeart(px, py, pz,
                           sharedRandom.nextGaussian() * 0.02f,
                           sharedRandom.nextGaussian() * 0.02f,
                           sharedRandom.nextGaussian() * 0.02f);
        }
    }
}

bool Animal::canMate(Animal* other) {
    if (other == this) return false;
    if (other->getEntityTypeId() != getEntityTypeId()) return false;
    return isInLove() && other->isInLove();
}

bool Animal::isFood(ItemInstance* ) { return false; }

bool Animal::playerInteract() {
    Player* p = (Player*)g_level.player;
    if (!p) return false;
    ItemInstance* sel = p->inventory->getSelected();
    if (!sel || sel->isNull()) return false;
    if (isFood(sel) && !isBaby() && getAge() == 0) {
        p->inventory->consumeSelected();
        inLove = 600;
        loveCause = g_level.player ? g_level.player->entityId : 0;
        attackTargetId = 0;
        setDespawnProtected();
        particlesHeartBurst(x, y - heightOffset, z, bbWidth, bbHeight);
        return true;
    }

    return AgableMob::playerInteract();
}

void Animal::addAdditonalSaveData(CompoundTag* tag) {
    AgableMob::addAdditonalSaveData(tag);
    tag->putInt("InLove", inLove);
}

void Animal::readAdditionalSaveData(CompoundTag* tag) {
    AgableMob::readAdditionalSaveData(tag);
    inLove = tag->getInt("InLove");

    setDespawnProtected();
}

bool Animal::hurt(const DamageSource& source, int damage) {
    Entity* by = source.getEntity();
    if (by && by->getEntityTypeId() == EntityTypes::IdLocalPlayer && !((Player*)by)->isAllowedToAttackAnimals()) return false;
    fleeTime = 3 * TicksPerSecond;
    attackTargetId = 0;
    inLove = 0;
    return Mob::hurt(source, damage);
}

bool Animal::canSpawn() {
    const int xt = (int)floorf(x), yt = (int)floorf(bb.y0), zt = (int)floorf(z);
    return worldBlock(level->w, xt, yt - 1, zt) == BLOCK_GRASS &&
           lightDaytimeRawAt(level->w, xt, yt, zt) > 8 && AgableMob::canSpawn();
}

float Animal::getWalkTargetValue(int x, int y, int z) {
    if (level->getTile(x, y - 1, z) == BLOCK_GRASS) return 10.0f;
    return level->getBrightness(x, y, z) - 0.5f;
}

int Animal::getCreatureBaseType() const { return EntityTypes::BaseCreature; }
