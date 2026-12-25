
#include "world/entity/animal/mushroom_cow.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/item_entity.h"
#include "world/entity/mob_factory.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/particle.h"
#include "util/mth.h"

MushroomCow::MushroomCow(Level* level) : Cow(level) {
    health = getMaxHealth();
    entityRendererId = ER_MUSHROOMCOW_RENDERER;
    setSize(0.9f, 1.3f);
}

int MushroomCow::getEntityTypeId() const { return EntityTypes::IdMushroomCow; }

bool MushroomCow::playerInteract() {
    Player* player = (Player*)g_level.player;
    if (!player) return false;
    ItemInstance* item = player->inventory->getSelected();
    const bool instabuild = player->inventory->isCreative();
    if (item && !item->isNull() && item->id == ITEM_BOWL && getAge() >= 0) {
        if (item->count == 1) {

            *item = ItemInstance(ITEM_MUSHROOM_STEW, 1, 0);
            return true;
        }
        ItemInstance stew(ITEM_MUSHROOM_STEW, 1, 0);
        if (player->inventory->add(stew) && !instabuild) {
            player->inventory->removeSelected(1);
            return true;
        }
    }
    if (item && !item->isNull() && item->id == ITEM_SHEARS && getAge() >= 0) {
        remove();
        particlesLargeExplode(x, y + bbHeight / 2, z);
        if (!level->isClientSide) {

            Mob* cow = MobFactory::createMob(EntityTypes::IdCow, level, 0);
            if (cow) {
                cow->moveTo(x, y, z, yRot, xRot);
                cow->health = health;
                cow->yBodyRot = yBodyRot;
                level->addEntity(cow);
            }
            for (int i = 0; i < 5; i++)
                level->addEntity(new ItemEntity(level, x, y + bbHeight, z, ItemInstance(BLOCK_MUSHROOM_RED, 1, 0)));
            return true;
        }
        return true;
    }
    return Cow::playerInteract();
}

bool MushroomCow::canSpawn() {
    int xt = Mth::floor(x);
    int yt = Mth::floor(bb.y0);
    int zt = Mth::floor(z);
    unsigned char below = worldBlock(level->w, xt, yt - 1, zt);
    return (below == BLOCK_GRASS || below == BLOCK_MYCELIUM) &&
           lightDaytimeRawAt(level->w, xt, yt, zt) > 8 && Mob::canSpawn();
}

AgableMob* MushroomCow::getBreedOffspring(AgableMob*) { return new MushroomCow(level); }
