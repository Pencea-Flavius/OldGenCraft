
#include "client/achievements.h"
#include "world/entity/item_frame.h"
#include "world/entity/entity_types.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/item_entity.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/item/item.h"
#include "world/item/map_item.h"
#include "world/level/level.h"
#include "world/level/saveddata/map_item_saved_data.h"
#include "client/gamemode/gamemode.h"
#include "nbt/compound_tag.h"

ItemFrame::ItemFrame(Level* level) : super(level), item(), rotation(0) {
    entityRendererId = ER_ITEM_FRAME_RENDERER;
}

ItemFrame::ItemFrame(Level* level, int xTile, int yTile, int zTile, int dir)
    : super(level, xTile, yTile, zTile, dir), item(), rotation(0) {
    setDir(dir);
    entityRendererId = ER_ITEM_FRAME_RENDERER;
}

int ItemFrame::getEntityTypeId() const { return EntityTypes::IdItemFrame; }

bool ItemFrame::shouldRenderAtSqrDistance(float distance) {
#if !defined(PLATFORM_PC) && !defined(PLATFORM_WII) && !defined(PLATFORM_PS2)
    extern float g_viewDist;
    if (g_viewDist > 24.0f && distance > 16.0f * 16.0f) return false;
#endif
    return super::shouldRenderAtSqrDistance(distance);
}

void ItemFrame::dropItem() {
    spawnAtLocation(ITEM_ITEM_FRAME, 1);
    if (item.isNull()) return;
    dropMapDecoration();
    ItemEntity* ie = new ItemEntity(level, x, y, z, item);
    ie->throwTime = 10;
    level->addEntity(ie);
}

void ItemFrame::setItem(const ItemInstance& it) {
    item = it;
    if (!item.isNull()) item.count = 1;
}

bool ItemFrame::interact() {
    if (removed) return false;
    if (item.isNull()) {
        Inventory* inv = level->player ? level->player->inventory : 0;
        ItemInstance* held = inv ? inv->getSelected() : 0;
        if (held && !held->isNull()) {
            setItem(*held);
            inv->consumeSelected();
            if (item.id == ITEM_MAP) achievementsOnFramedMap(this);
        }
    } else {
        setRotation(rotation + 1);
    }
    return true;
}

void ItemFrame::tick() {
    super::tick();
    if (!removed && item.id == ITEM_MAP)
        if (MapItemSavedData* d = MapItem::getSavedData(item.data, level))
            d->addItemFrameDecoration(entityId, xTile, zTile, dir);
}

void ItemFrame::remove() {
    dropMapDecoration();
    super::remove();
}

void ItemFrame::dropMapDecoration() {
    if (item.id != ITEM_MAP) return;
    if (MapItemSavedData* d = MapItem::getSavedData(item.data, level))
        d->removeItemFrameDecoration(entityId);
}

void ItemFrame::addAdditonalSaveData(CompoundTag* tag) {
    if (!item.isNull()) {
        CompoundTag* it = new CompoundTag();
        item.save(it);
        tag->put("Item", it);
        tag->putByte("ItemRotation", (char)rotation);
    }
    super::addAdditonalSaveData(tag);
}

void ItemFrame::readAdditionalSaveData(CompoundTag* tag) {
    CompoundTag* it = tag->getCompound("Item");
    if (it && it->contains("id")) {
        setItem(ItemInstance::fromTag(it));
        setRotation(tag->getByte("ItemRotation"));
    }
    super::readAdditionalSaveData(tag);
}
