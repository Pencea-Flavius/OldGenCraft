
#include "world/item/boat_item.h"
#include "world/entity/boat.h"
#include "world/entity/entity_types.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "util/mth.h"
#include <cmath>
#include "client/gui/hud.h"

static const int MAX_XBOX_BOATS = 40;

static int countBoats() {
    int n = 0;
    for (size_t i = 0; i < g_level.entities.size(); i++) {
        Entity* e = g_level.entities[i];
        if (e && !e->removed && e->getEntityTypeId() == EntityTypes::IdBoat) n++;
    }
    return n;
}

void BoatItem::use(ItemInstance* itemInstance, Player* player, World* world) {

    float xRot = -player->xRot;
    float yRot = player->yRot;

    float x = player->x;
    float y = player->y;
    float z = player->z;

    const float RAD = Mth::PI / 180.0f;
    float yCos = cosf(-yRot * RAD - Mth::PI);
    float ySin = sinf(-yRot * RAD - Mth::PI);
    float xCos = -cosf(-xRot * RAD);
    float xSin = sinf(-xRot * RAD);

    float xa = ySin * xCos;
    float ya = xSin;
    float za = yCos * xCos;

    float range = 5;
    BlockHit hr = worldClip(world, x, y, z, x + xa * range, y + ya * range, z + za * range,
                             true);
    if (!hr.hit) return;

    bool hitEntity = false;
    float overlap = 1;
    static EntityList objects;
    g_level.getEntities(player, player->bb.expand(xa * range, ya * range, za * range)
                                          .grow(overlap, overlap, overlap), objects);
    for (size_t i = 0; i < objects.size(); i++) {
        Entity* e = objects[i];
        if (!e->isPickable()) continue;
        float rr = e->getPickRadius();
        AABB bb = e->bb.grow(rr, rr, rr);
        if (bb.contains(x, y, z)) hitEntity = true;
    }
    if (hitEntity) return;

    int xt = hr.x;
    int yt = hr.y;
    int zt = hr.z;

    if (worldBlock(world, xt, yt, zt) == BLOCK_TOPSNOW) yt--;
    if (countBoats() < MAX_XBOX_BOATS) {
        Boat* boat = new Boat(&g_level, xt + 0.5f, yt + 1.0f, zt + 0.5f);

        boat->yRot = boat->yRotO =
            (float)(((Mth::floor(player->yRot * 4.0f / 360.0f + 0.5f) & 3) - 1) * 90);
        g_level.addEntity(boat);

        player->inventory->consumeSelected();
    } else {
        hudChatMessage("The maximum number of Boats in a world has been reached.");
    }
    (void)itemInstance;
}
