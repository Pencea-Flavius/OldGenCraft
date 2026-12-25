#include "world/entity/ai/goals/take_flower_goal.h"
#include "world/entity/ai/goals/offer_flower_goal.h"
#include "world/entity/ai/look_control.h"
#include "world/entity/npc/villager.h"
#include "world/entity/animal/villager_golem.h"
#include "world/entity/entity_types.h"
#include "world/level/level.h"
#include "world/level/pathfinder/path_navigation.h"

TakeFlowerGoal::TakeFlowerGoal(Villager* villager) : villager(villager) {
    setRequiredControlFlags(CONTROL_MOVE | CONTROL_LOOK);
}

VillagerGolem* TakeFlowerGoal::golem() const {
    Entity* e = golemId ? villager->level->getEntity(golemId) : 0;
    return e ? (VillagerGolem*)e : 0;
}

bool TakeFlowerGoal::canUse() {
    if (villager->getAge() >= 0) return false;
    if (!villager->level->isDay()) return false;
    static EntityList golems;
    if (villager->level->getEntitiesOfType(EntityTypes::IdVillagerGolem, villager->bb.grow(6, 2, 6), golems) == 0)
        return false;
    for (size_t i = 0; i < golems.size(); i++) {
        VillagerGolem* vg = (VillagerGolem*)golems[i];
        if (vg->getOfferFlowerTick() > 0) {
            golemId = vg->entityId;
            break;
        }
    }
    return golem() != 0;
}

bool TakeFlowerGoal::canContinueToUse() {
    VillagerGolem* g = golem();
    return g && g->getOfferFlowerTick() > 0;
}

void TakeFlowerGoal::start() {
    pickupTick = Entity::sharedRandom.nextInt((int)(OfferFlowerGoal::OFFER_TICKS * 0.8));
    takeFlower = false;
    golem()->getNavigation()->stop();
}

void TakeFlowerGoal::stop() {
    golemId = 0;
    villager->getNavigation()->stop();
}

void TakeFlowerGoal::tick() {
    VillagerGolem* g = golem();
    if (!g) return;
    villager->getLookControl()->setLookAt(g, 30, 30);
    if (g->getOfferFlowerTick() == pickupTick) {
        villager->getNavigation()->moveTo(g, 0.15f);
        takeFlower = true;
    }
    if (takeFlower) {
        if (villager->distanceToSqr(g) < 2 * 2) {
            g->offerFlower(false);
            villager->getNavigation()->stop();
        }
    }
}
