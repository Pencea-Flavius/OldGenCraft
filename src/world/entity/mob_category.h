
#ifndef MCPSP_WORLD_ENTITY_MOB_CATEGORY_H
#define MCPSP_WORLD_ENTITY_MOB_CATEGORY_H

#include "world/entity/entity_types.h"

namespace MobCategory {
    struct Category { int baseType; int maxPerLevel; bool friendly; bool water; };

    static const int WORLD_ANIMALS     = 50;
    static const int WORLD_CHICKENS    = 8;
    static const int WORLD_WOLVES      = 8;
    static const int WORLD_MUSHROOMCOWS = 2;
    static const int WORLD_SQUID       = 5;

    static const Category monster  = { EntityTypes::BaseEnemy,         16, false, false };
    static const Category creature = { EntityTypes::BaseCreature,      16, true,  false };
    static const Category water    = { EntityTypes::BaseWaterCreature,  4, true,  true  };

    static const int MAX_BATS     = 5;
    static const int MAX_BATS_EGG = 13;

    static const int MAX_MONSTERS_EGG   = 32;
    static const int MAX_ANIMALS_BREED  = 23;
    static const int MAX_ANIMALS_EGG    = 27;

    static const int MAX_SQUIDS_EGG     = 13;

    static const int MAX_CHICKENS       = 4;
    static const int MAX_CHICKENS_BREED = 8;
    static const int MAX_CHICKENS_EGG   = 12;

    static const int MAX_MUSHROOMCOWS       = 2;
    static const int MAX_MUSHROOMCOWS_BREED = MAX_MUSHROOMCOWS + 20;
    static const int MAX_MUSHROOMCOWS_EGG   = MAX_MUSHROOMCOWS_BREED + 8;

    static const int MAX_WOLVES       = 4;
    static const int MAX_WOLVES_BREED = 16;
    static const int MAX_WOLVES_EGG   = 26;

    static const int MAX_SNOWMEN   = 16;
    static const int MAX_IRONGOLEM = 16;

    static const int MAX_VILLAGERS_BREED = 35;
    static const int MAX_VILLAGERS_EGG   = MAX_VILLAGERS_BREED + 15;

    static const int MAX_SPAWNER_MOBS   = 12;

    inline int baseTypeOf(int mobType) {
        switch (mobType) {
            case EntityTypes::IdChicken:
            case EntityTypes::IdCow:
            case EntityTypes::IdPig:
            case EntityTypes::IdSheep:
            case EntityTypes::IdMushroomCow:
            case EntityTypes::IdOcelot:    return EntityTypes::BaseCreature;
            case EntityTypes::IdWolf:      return EntityTypes::BaseWolf;
            case EntityTypes::IdSquid:     return EntityTypes::BaseWaterCreature;
            case EntityTypes::IdBat:       return EntityTypes::BaseAmbient;
            case EntityTypes::IdWitch:
            case EntityTypes::IdWitherSkeleton:
            case EntityTypes::IdWitherBoss:
            case EntityTypes::IdZombie:
            case EntityTypes::IdCreeper:
            case EntityTypes::IdSkeleton:
            case EntityTypes::IdSpider:
            case EntityTypes::IdCaveSpider:
            case EntityTypes::IdPigZombie:
            case EntityTypes::IdGhast:
            case EntityTypes::IdBlaze:
            case EntityTypes::IdLavaSlime:
            case EntityTypes::IdEnderman:
            case EntityTypes::IdSilverfish:
            case EntityTypes::IdSlime:     return EntityTypes::BaseEnemy;
        }
        return 0;
    }
}

namespace MobCap {
    const int OK              = 0;
    const int TOO_MANY_ANIMALS = 1;
    const int TOO_MANY_CHICKENS = 2;
    const int TOO_MANY_ENEMIES  = 3;
    const int PEACEFUL          = 4;
    const int NO_ROOM           = 5;
    const int TOO_MANY_SPAWNED  = 6;
    const int TOO_MANY_SQUID    = 7;
    const int TOO_MANY_MOOSHROOMS = 8;
    const int TOO_MANY_WOLVES   = 9;
    const int TOO_MANY_BATS     = 11;
    const int TOO_MANY_VILLAGERS = 10;
}

#endif
