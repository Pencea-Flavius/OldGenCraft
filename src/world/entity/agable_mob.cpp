#include "world/entity/agable_mob.h"
#include "world/level/level.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/item/item_instance.h"
#include "world/item/item.h"
#include "nbt/compound_tag.h"

AgableMob::AgableMob(Level* level) : PathfinderMob(level) {}

void AgableMob::setAge(int a) {
    age = a;
    updateSize(isBaby());
}

void AgableMob::setSize(float w, float h) {
    bool inited = registeredBBWidth > 0;
    registeredBBWidth = w;
    registeredBBHeight = h;
    if (!inited) internalSetSize(1.0f);
}

void AgableMob::internalSetSize(float scale) {
    float w = registeredBBWidth * scale, h = registeredBBHeight * scale;
    if (w == bbWidth && h == bbHeight) return;
    PathfinderMob::setSize(w, h);
    setPos(x, y, z);
}

void AgableMob::baseTick() {
    if      (age < 0) setAge(age + 1);
    else if (age > 0) setAge(age - 1);
    PathfinderMob::baseTick();
}

bool AgableMob::playerInteract() {
    Player* p = (Player*)g_level.player;
    if (!p) return false;
    ItemInstance* sel = p->inventory->getSelected();
    if (!sel || sel->isNull() || sel->id != ITEM_SPAWN_EGG) return false;

    if (sel->data == getEntityTypeId() &&
        level->canCreateMore(getEntityTypeId(), Level::SPAWN_BREED)) {
        AgableMob* offspring = getBreedOffspring(this);
        if (offspring) {
            offspring->setAge(-20 * 60 * 20);
            offspring->moveTo(x, y, z, 0, 0);
            level->addEntity(offspring);
            p->inventory->consumeSelected();
        }
    }

    return true;
}

void AgableMob::addAdditonalSaveData(CompoundTag* tag) {
    PathfinderMob::addAdditonalSaveData(tag);
    tag->putInt("Age", age);
}

void AgableMob::readAdditionalSaveData(CompoundTag* tag) {
    PathfinderMob::readAdditionalSaveData(tag);
    setAge(tag->getInt("Age"));
}
