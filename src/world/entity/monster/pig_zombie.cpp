#include "world/entity/monster/pig_zombie.h"
#include "world/entity/entity_types.h"
#include "world/entity/arrow.h"
#include "world/level/level.h"
#include "world/item/item.h"
#include "nbt/compound_tag.h"
#include <vector>

PigZombie::PigZombie(Level* level)
:   Zombie(level, ER_PIGZOMBIE_RENDERER),
    angerTime(0),
    playAngrySoundIn(0),
    stunedTime(TicksPerSecond * 3)
{
    runSpeed = 0.25f;
    attackDamage = 5;
    fireImmune = true;
    setGear(0, ItemInstance(ITEM_SWORD_GOLD, 1, 0));
    health = getMaxHealth();
}

int PigZombie::getEntityTypeId() const { return EntityTypes::IdPigZombie; }

void PigZombie::tick() {
    if (stunedTime > 0) stunedTime--;

    if (angerTime > 0 && --angerTime == 0) attackTargetId = 0;
    if (playAngrySoundIn > 0) {
        if (--playAngrySoundIn == 0)

            level->playSound(this, "mob.zombiepig.zpigangry",
                             getSoundVolume() * 2.0f, getVoicePitch() * 1.8f);
    }
    Zombie::tick();
}

Entity* PigZombie::findAttackTarget() {
    if (stunedTime != 0) return 0;
    Entity* t = Monster::findAttackTarget();
    if (angerTime == 0) {

        if (t && t->distanceTo(x, y, z) < 5.0f) return t;
        return 0;
    }
    return t;
}

void PigZombie::alert(Entity* target) {
    if (!target) return;
    attackTargetId = target->entityId;

    angerTime = 400 + sharedRandom.nextInt(400);
    playAngrySoundIn = sharedRandom.nextInt(40);
}

bool PigZombie::hurt(const DamageSource& source, int damage) {
    Entity* sourceEntity = source.getEntity();
    if (sourceEntity && sourceEntity->isPlayer()) {
        static std::vector<Entity*> nearby;
        level->getEntities(this, bb.grow(32.0f, 32.0f, 32.0f), nearby);
        for (size_t i = 0; i < nearby.size(); i++) {
            if (nearby[i]->isEntityType(EntityTypes::IdPigZombie))
                ((PigZombie*)nearby[i])->alert(sourceEntity);
        }
        alert(sourceEntity);
    }
    return Zombie::hurt(source, damage);
}

void PigZombie::dropDeathLoot(bool wasKilledByPlayer, int playerBonusLevel) {
    int count = sharedRandom.nextInt(2 + playerBonusLevel);
    for (int i = 0; i < count; i++) spawnAtLocation(ITEM_ROTTEN_FLESH, 1);
    count = sharedRandom.nextInt(2 + playerBonusLevel);
    for (int i = 0; i < count; i++) spawnAtLocation(ITEM_GOLD_NUGGET, 1);
}

void PigZombie::dropRareDeathLoot(int) { spawnAtLocation(ITEM_GOLD_INGOT, 1); }

void PigZombie::addAdditonalSaveData(CompoundTag* tag) {
    Mob::addAdditonalSaveData(tag);
    tag->putShort("Anger", (short)angerTime);
}

void PigZombie::readAdditionalSaveData(CompoundTag* tag) {
    Mob::readAdditionalSaveData(tag);
    angerTime = tag->getShort("Anger");
}

bool PigZombie::canSpawn() {
    return level->getDifficulty() > 0 && Mob::canSpawn();
}
