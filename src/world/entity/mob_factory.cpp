#include "world/entity/mob_factory.h"
#include "world/entity/entity_types.h"
#include "world/entity/mob.h"
#include "world/entity/entity.h"
#include "world/entity/animal/pig.h"
#include "world/entity/animal/cow.h"
#include "world/entity/animal/mushroom_cow.h"
#include "world/entity/animal/chicken.h"
#include "world/entity/animal/sheep.h"
#include "world/entity/animal/squid.h"
#include "world/entity/animal/snow_man.h"
#include "world/entity/animal/villager_golem.h"
#include "world/entity/npc/villager.h"
#include "world/entity/animal/wolf.h"
#include "world/entity/animal/ozelot.h"
#include "world/entity/monster/zombie.h"
#include "world/entity/monster/skeleton.h"
#include "world/entity/monster/creeper.h"
#include "world/entity/monster/spider.h"
#include "world/entity/monster/silverfish.h"
#include "world/entity/monster/slime.h"
#include "world/entity/monster/pig_zombie.h"
#include "world/entity/monster/ghast.h"
#include "world/entity/monster/blaze.h"
#include "world/entity/monster/lava_slime.h"
#include "world/entity/monster/enderman.h"
#include "world/entity/ambient/bat.h"
#include "world/entity/monster/witch.h"
#include "world/entity/monster/wither_skeleton.h"
#include "world/entity/boss/wither_boss.h"
#include <cstdlib>

namespace MobFactory {

static const int MOB_SLOT_RESERVE = 16;

Mob* createMob(int mobType, Level* level, int slotReserve) {
    if (slotReserve < 0) slotReserve = MOB_SLOT_RESERVE;

    if (!Entity::allocatingOnHeap() && Entity::freeSlots() <= slotReserve) return 0;
    Mob* r = 0;
    switch (mobType) {
        case EntityTypes::IdPig:      r = new Pig(level); break;
        case EntityTypes::IdCow:      r = new Cow(level); break;
        case EntityTypes::IdMushroomCow: r = new MushroomCow(level); break;
        case EntityTypes::IdChicken:  r = new Chicken(level); break;
        case EntityTypes::IdSheep:    r = new Sheep(level); break;
        case EntityTypes::IdSquid:    r = new Squid(level); break;
        case EntityTypes::IdWolf:     r = new Wolf(level); break;
        case EntityTypes::IdOcelot:   r = new Ozelot(level); break;
        case EntityTypes::IdSnowMan:  r = new SnowMan(level); break;
        case EntityTypes::IdVillagerGolem: r = new VillagerGolem(level); break;
        case EntityTypes::IdVillager: r = new Villager(level); break;
        case EntityTypes::IdZombie:   r = new Zombie(level); break;
        case EntityTypes::IdSkeleton: r = new Skeleton(level); break;
        case EntityTypes::IdCreeper:  r = new Creeper(level); break;
        case EntityTypes::IdSpider:   r = new Spider(level); break;
        case EntityTypes::IdCaveSpider: r = new CaveSpider(level); break;
        case EntityTypes::IdSilverfish: r = new Silverfish(level); break;
        case EntityTypes::IdSlime:    r = new Slime(level); break;
        case EntityTypes::IdPigZombie:r = new PigZombie(level); break;
        case EntityTypes::IdGhast:    r = new Ghast(level); break;
        case EntityTypes::IdBlaze:    r = new Blaze(level); break;
        case EntityTypes::IdLavaSlime:r = new LavaSlime(level); break;
        case EntityTypes::IdEnderman: r = new Enderman(level); break;
        case EntityTypes::IdBat:      r = new Bat(level); break;
        case EntityTypes::IdWitch:    r = new Witch(level); break;
        case EntityTypes::IdWitherSkeleton: r = new WitherSkeleton(level); break;
    }
    return r;
}

}
