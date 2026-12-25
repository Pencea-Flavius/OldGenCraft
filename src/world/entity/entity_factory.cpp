#include "world/entity/entity_factory.h"
#include "world/entity/entity.h"
#include "world/entity/entity_types.h"
#include "world/entity/painting.h"
#include "world/entity/item_frame.h"
#include "world/entity/arrow.h"
#include "world/entity/falling_tile.h"
#include "world/entity/primed_tnt.h"
#include "world/entity/item_entity.h"
#include "world/entity/throwable.h"
#include "world/entity/fireball.h"
#include "world/entity/minecart.h"
#include "world/entity/boat.h"
#include "world/entity/tripod_camera.h"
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
#include "world/entity/boss/wither_skull.h"
#include "world/entity/local_player.h"
#include "world/entity/experience_orb.h"
#include "world/entity/eye_of_ender_signal.h"
#include "world/entity/firework_rocket.h"
#include "world/entity/boss/ender_dragon.h"
#include "world/entity/boss/ender_crystal.h"
#include "world/entity/boss/dragon_fireball.h"
#include "nbt/compound_tag.h"

namespace EntityFactory {

Entity* createEntity(int typeId, Level* level) {
    switch (typeId) {
        case EntityTypes::IdPig:      return new Pig(level);
        case EntityTypes::IdCow:      return new Cow(level);
        case EntityTypes::IdMushroomCow: return new MushroomCow(level);
        case EntityTypes::IdChicken:  return new Chicken(level);
        case EntityTypes::IdSheep:    return new Sheep(level);
        case EntityTypes::IdSquid:    return new Squid(level);
        case EntityTypes::IdWolf:     return new Wolf(level);
        case EntityTypes::IdOcelot:   return new Ozelot(level);
        case EntityTypes::IdSnowMan:  return new SnowMan(level);
        case EntityTypes::IdVillagerGolem: return new VillagerGolem(level);
        case EntityTypes::IdVillager: return new Villager(level);
        case EntityTypes::IdZombie:   return new Zombie(level);
        case EntityTypes::IdSkeleton: return new Skeleton(level);
        case EntityTypes::IdCreeper:  return new Creeper(level);
        case EntityTypes::IdSpider:   return new Spider(level);
        case EntityTypes::IdCaveSpider: return new CaveSpider(level);
        case EntityTypes::IdSilverfish: return new Silverfish(level);
        case EntityTypes::IdSlime:    return new Slime(level);
        case EntityTypes::IdPigZombie:return new PigZombie(level);
        case EntityTypes::IdGhast:    return new Ghast(level);
        case EntityTypes::IdBlaze:    return new Blaze(level);
        case EntityTypes::IdLavaSlime:return new LavaSlime(level);
        case EntityTypes::IdEnderman: return new Enderman(level);
        case EntityTypes::IdBat:      return new Bat(level);
        case EntityTypes::IdWitch:    return new Witch(level);
        case EntityTypes::IdWitherSkeleton: return new WitherSkeleton(level);
        case EntityTypes::IdWitherBoss: return new WitherBoss(level);
        case EntityTypes::IdWitherSkull: return new WitherSkull(level);
        case EntityTypes::IdFireball:      return new Fireball(level);
        case EntityTypes::IdSmallFireball: return new SmallFireball(level);
        case EntityTypes::IdDragonFireball: return new DragonFireball(level);
        case EntityTypes::IdEnderDragon: return new EnderDragon(level);
        case EntityTypes::IdEnderCrystal: return new EnderCrystal(level);
        case EntityTypes::IdPainting: return new Painting(level);
        case EntityTypes::IdItemFrame: return new ItemFrame(level);
        case EntityTypes::IdArrow:    return new Arrow(level);
        case EntityTypes::IdFallingTile: return new FallingTile(level);
        case EntityTypes::IdPrimedTnt: return new PrimedTnt(level);
        case EntityTypes::IdItemEntity:  return new ItemEntity(level);
        case EntityTypes::IdExperienceOrb: return new ExperienceOrb(level);
        case EntityTypes::IdEyeOfEnderSignal: return new EyeOfEnderSignal(level);
        case EntityTypes::IdFireworkRocket: return new FireworkRocket(level);
        case EntityTypes::IdMinecart:    return new Minecart(level);
        case EntityTypes::IdBoat:        return new Boat(level);
        case EntityTypes::IdTripodCamera: return new TripodCamera(level);
        case EntityTypes::IdSnowball:    return new Throwable(level, EntityTypes::IdSnowball);
        case EntityTypes::IdThrownEgg:   return new Throwable(level, EntityTypes::IdThrownEgg);
        case EntityTypes::IdThrownEnderpearl: return new Throwable(level, EntityTypes::IdThrownEnderpearl);
        case EntityTypes::IdThrownExpBottle:  return new Throwable(level, EntityTypes::IdThrownExpBottle);
        case EntityTypes::IdThrownPotion:     return new Throwable(level, EntityTypes::IdThrownPotion);
    }
    return 0;
}

Entity* loadEntity(CompoundTag* tag, Level* level) {
    if (!tag || !tag->contains("id")) return 0;
    int id = tag->getInt("id");
    Entity* e = createEntity(id, level);
    if (!e) return 0;

    if (!e->load(tag)) { delete e; return 0; }
    return e;
}

}

#if defined(__psp__)
#define FITS(T) static_assert(sizeof(T) <= Entity::ENTITY_SLOT, #T " outgrew ENTITY_SLOT")

FITS(Chicken); FITS(Cow); FITS(Pig); FITS(Sheep); FITS(Squid); FITS(Wolf); FITS(Ozelot); FITS(SnowMan); FITS(VillagerGolem); FITS(Villager);
FITS(Zombie); FITS(Skeleton); FITS(Creeper); FITS(Spider); FITS(CaveSpider); FITS(Silverfish); FITS(PigZombie); FITS(Slime);
FITS(Arrow); FITS(Minecart); FITS(PrimedTnt);
FITS(Painting); FITS(ItemFrame); FITS(FallingTile); FITS(TripodCamera); FITS(Boat);
FITS(MushroomCow); FITS(Ghast); FITS(Blaze); FITS(LavaSlime); FITS(Fireball); FITS(SmallFireball); FITS(Enderman);
FITS(FireworkRocket);
FITS(Bat); FITS(Witch); FITS(WitherSkeleton); FITS(WitherBoss); FITS(WitherSkull);
#undef FITS
#endif
static_assert(sizeof(ItemEntity) <= Entity::DROP_SLOT && sizeof(ExperienceOrb) <= Entity::DROP_SLOT, "a drop outgrew DROP_SLOT");
