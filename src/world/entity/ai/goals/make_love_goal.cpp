#include "world/entity/ai/goals/make_love_goal.h"
#include "world/entity/ai/village/villages.h"
#include "world/entity/ai/look_control.h"
#include "world/entity/npc/villager.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob_factory.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"
#include "util/mth.h"

MakeLoveGoal::MakeLoveGoal(Villager* villager) : villager(villager) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

Villager* MakeLoveGoal::partner() const {
    Entity* e = partnerId ? villager->level->getEntity(partnerId) : 0;
    return e ? (Villager*)e : 0;
}

bool MakeLoveGoal::canUse() {
    if (villager->getAge() != 0) return false;
    if (Entity::sharedRandom.nextInt(500) != 0) return false;
    village = villager->level->getVillages()->getClosestVillage(Mth::floor(villager->x), Mth::floor(villager->y), Mth::floor(villager->z), 0);
    if (!village.lock()) return false;
    if (!villageNeedsMoreVillagers()) return false;
    Entity* mate = villager->level->getClosestEntityOfClass(EntityTypes::IdVillager, villager->bb.grow(8, 3, 8), villager);
    if (!mate) return false;
    partnerId = mate->entityId;
    if (partner()->getAge() != 0) return false;
    return true;
}

void MakeLoveGoal::start() {
    loveMakingTime = 300;
    villager->setInLove(true);
}

void MakeLoveGoal::stop() {
    village.reset();
    partnerId = 0;
    villager->setInLove(false);
}

bool MakeLoveGoal::canContinueToUse() {
    return partner() != 0 && loveMakingTime >= 0 && villageNeedsMoreVillagers() && villager->getAge() == 0;
}

void MakeLoveGoal::tick() {
    Villager* p = partner();
    if (!p) return;
    --loveMakingTime;
    villager->getLookControl()->setLookAt(p, 10, 30);
    if (villager->distanceToSqr(p) > 1.5 * 1.5) {
        villager->getNavigation()->moveTo(p, 0.25f);
    } else {
        if (loveMakingTime == 0 && p->isInLove()) breed();
    }
    if (Entity::sharedRandom.nextInt(35) == 0) villager->addParticlesAroundSelf(Villager::PARTICLE_HEART);
}

bool MakeLoveGoal::villageNeedsMoreVillagers() {
    std::shared_ptr<Village> _village = village.lock();
    if (!_village) return false;
    int idealSize = (int)((float)_village->getDoorCount() * 0.35);
    return _village->getPopulationSize() < idealSize;
}

void MakeLoveGoal::breed() {

    partner()->setAge(5 * 60 * 20);
    villager->setAge(5 * 60 * 20);

    if (villager->level->canCreateMore(EntityTypes::IdVillager, Level::SPAWN_BREED)) {
        Villager* child = (Villager*)MobFactory::createMob(EntityTypes::IdVillager, villager->level);
        if (!child) return;
        child->setAge(-20 * 60 * 20);
        child->setProfession(Entity::sharedRandom.nextInt(Villager::PROFESSION_MAX));
        child->moveTo(villager->x, villager->y, villager->z, 0, 0);
        villager->level->addEntity(child);
        child->addParticlesAroundSelf(Villager::PARTICLE_HEART);
    }
}
