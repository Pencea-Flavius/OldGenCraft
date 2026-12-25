#include "world/item/fireworks_item.h"
#include "client/gamemode/gamemode.h"
#include "world/entity/firework_rocket.h"
#include "world/level/level.h"
#include "world/level/tile/tile_gui_hooks.h"

bool FireworksItem::useOn(ItemInstance* item, Player*, World*, int x, int y, int z, int,
                          float clickX, float clickY, float clickZ) {
    if (!Entity::hasFreeSlot()) return false;
    g_level.addEntity(new FireworkRocket(&g_level, x + clickX, y + clickY, z + clickZ, *item));
    if (!(g_gameMode && g_gameMode->isCreative()) && --item->count <= 0) item->setNull();
    return true;
}

void WrittenBookItem::use(ItemInstance*, Player*, World*) { guiOpenBook(); }
