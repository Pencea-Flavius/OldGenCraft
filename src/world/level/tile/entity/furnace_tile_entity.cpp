
#include "world/level/tile/entity/furnace_tile_entity.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/level/tile/material.h"
#include "world/item/item.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"
#include "world/entity/local_player.h"
#include "world/entity/experience_orb.h"
#include <cmath>

FurnaceTileEntity::FurnaceTileEntity()
    : super(TE_FURNACE), Container(ContainerType::FURNACE),
      keepOnRemove(false), litTime(0), litDuration(0), tickCount(0) {
    rendererId = TR_NO_RENDER;
}

ItemInstance* FurnaceTileEntity::getItem(int slot) {
    if (slot < 0 || slot >= NUM_ITEMS) return 0;
    return &items[slot];
}

void FurnaceTileEntity::setItem(int slot, ItemInstance* item) {
    if (slot < 0 || slot >= NUM_ITEMS) return;
    if (!item) { items[slot].setNull(); setChanged(); return; }
    items[slot] = *item;
    if (items[slot].count > getMaxStackSize()) items[slot].count = (short)getMaxStackSize();
    setChanged();
}

ItemInstance FurnaceTileEntity::removeItem(int slot, int count) {
    if (slot < 0 || slot >= NUM_ITEMS) return ItemInstance();
    if (items[slot].isNull()) return ItemInstance();
    if (items[slot].count <= count) {
        ItemInstance item = items[slot];
        items[slot].setNull();
        setChanged();
        return item;
    }
    ItemInstance i = items[slot].remove(count);
    if (items[slot].count == 0) items[slot].setNull();
    setChanged();
    return i;
}

int FurnaceTileEntity::getBurnDuration(const ItemInstance& fuel) {
    if (fuel.isNull()) return 0;
    short id = fuel.id;

    if (id == BLOCK_WOOD_SLAB) return BURN_INTERVAL * 3 / 4;
    if (id > 0 && id < 256 && &materialOf((unsigned char)id) == &Material::wood)
        return BURN_INTERVAL * 3 / 2;
    if (id == ITEM_STICK) return BURN_INTERVAL / 2;

    if (id == BLOCK_SAPLING) return BURN_INTERVAL / 2;
    if (id == ITEM_COAL)  return BURN_INTERVAL * 8;

    if (id == BLOCK_COAL_BLOCK) return BURN_INTERVAL * 80;

    if (id == ITEM_BUCKET && fuel.data == BLOCK_LAVA) return BURN_INTERVAL * 100;

    if (id == ITEM_SHOVEL_WOOD || id == ITEM_PICKAXE_WOOD || id == ITEM_HATCHET_WOOD ||
        id == ITEM_SWORD_WOOD || id == ITEM_HOE_WOOD)
        return BURN_INTERVAL;
    if (id == ITEM_BLAZE_ROD) return BURN_INTERVAL * 12;
    return 0;
}

bool FurnaceTileEntity::isFuel(const ItemInstance& item) {
    return getBurnDuration(item) > 0;
}

bool FurnaceTileEntity::isFurnaceItem(const ItemInstance& item) {
    return !item.isNull() && !furnaceResult(item.id).isNull();
}

bool FurnaceTileEntity::isSlotEmpty(int slot) const {
    return items[slot].isNull();
}

ItemInstance FurnaceTileEntity::furnaceResult(short ingredientId) {
    switch (ingredientId) {
        case BLOCK_ORE_IRON:      return ItemInstance(ITEM_IRON_INGOT, 1, 0);
        case BLOCK_ORE_GOLD:      return ItemInstance(ITEM_GOLD_INGOT, 1, 0);
        case BLOCK_ORE_DIAMOND:   return ItemInstance(ITEM_DIAMOND, 1, 0);
        case BLOCK_ORE_QUARTZ:    return ItemInstance(ITEM_NETHER_QUARTZ, 1, 0);
        case BLOCK_SAND:          return ItemInstance(BLOCK_GLASS, 1, 0);
        case ITEM_PORKCHOP_RAW:   return ItemInstance(ITEM_PORKCHOP_COOKED, 1, 0);
        case ITEM_BEEF_RAW:       return ItemInstance(ITEM_BEEF_COOKED, 1, 0);
        case ITEM_CHICKEN_RAW:    return ItemInstance(ITEM_CHICKEN_COOKED, 1, 0);
        case ITEM_FISH_RAW:       return ItemInstance(ITEM_FISH_COOKED, 1, 0);

        case ITEM_POTATO:         return ItemInstance(ITEM_POTATO_BAKED, 1, 0);
        case BLOCK_COBBLESTONE:   return ItemInstance(BLOCK_STONE, 1, 0);
        case ITEM_CLAY:           return ItemInstance(ITEM_BRICK, 1, 0);
        case BLOCK_CACTUS:        return ItemInstance(ITEM_DYE_POWDER, 1, 2);

        case BLOCK_LOG:           return ItemInstance(ITEM_COAL, 1, 1);
        case BLOCK_ORE_EMERALD:   return ItemInstance(ITEM_EMERALD, 1, 0);
        case BLOCK_NETHERRACK:    return ItemInstance(ITEM_NETHER_BRICK, 1, 0);

        case BLOCK_ORE_COAL:      return ItemInstance(ITEM_COAL, 1, 0);
        case BLOCK_ORE_REDSTONE:  return ItemInstance(ITEM_REDSTONE, 1, 0);
        case BLOCK_ORE_LAPIS:     return ItemInstance(ITEM_DYE_POWDER, 1, 4);
        default:                  return ItemInstance();
    }
}

float FurnaceTileEntity::recipeValue(short resultId) {
    switch (resultId) {
        case ITEM_IRON_INGOT:      return .7f;
        case ITEM_GOLD_INGOT:      return 1.0f;
        case ITEM_DIAMOND:         return 1.0f;
        case BLOCK_GLASS:          return .1f;
        case ITEM_PORKCHOP_COOKED: return .35f;
        case ITEM_BEEF_COOKED:     return .35f;
        case ITEM_CHICKEN_COOKED:  return .35f;
        case ITEM_FISH_COOKED:     return .35f;
        case BLOCK_STONE:          return .1f;
        case ITEM_BRICK:           return .3f;
        case ITEM_DYE_POWDER:      return .2f;
        case ITEM_COAL:            return .1f;
        case ITEM_EMERALD:         return 1.0f;
        case ITEM_POTATO_BAKED:    return .35f;
        case ITEM_NETHER_BRICK:    return .1f;
        case ITEM_REDSTONE:        return .7f;
        case ITEM_NETHER_QUARTZ:   return .2f;
        default:                   return 0.0f;
    }
}

void FurnaceTileEntity::awardTakeExperience(short resultId, int count) {
    LocalPlayer* p = g_level.player;
    if (!p || g_level.isClientSide || count <= 0) return;
    int amount = count;
    float value = recipeValue(resultId);
    if (value == 0) {
        amount = 0;
    } else if (value < 1) {
        int baseValue = (int)floorf((float)amount * value);
        if (baseValue < ceilf((float)amount * value) &&
            Entity::sharedRandom.nextFloat() < (((float)amount * value) - baseValue))
            baseValue++;
        amount = baseValue;
    }
    ExperienceOrb::spawnOrbs(&g_level, p->x, p->y + .5f, p->z + .5f, amount);
}

bool FurnaceTileEntity::canBurn() const {
    if (items[SLOT_INGREDIENT].isNull()) return false;
    ItemInstance result = furnaceResult(items[SLOT_INGREDIENT].id);
    if (result.isNull()) return false;
    const ItemInstance& out = items[SLOT_RESULT];
    if (out.isNull()) return true;
    if (out.id != result.id || out.data != result.data) return false;
    return out.count + result.count <= out.getMaxStackSize();
}

void FurnaceTileEntity::burn() {
    if (!canBurn()) return;
    ItemInstance result = furnaceResult(items[SLOT_INGREDIENT].id);
    if (items[SLOT_RESULT].isNull()) items[SLOT_RESULT] = result;
    else                             items[SLOT_RESULT].count += result.count;
    if (--items[SLOT_INGREDIENT].count <= 0) items[SLOT_INGREDIENT].setNull();
    setChanged();
}

void FurnaceTileEntity::tick() {
    bool wasLit = litTime > 0;
    if (litTime > 0) --litTime;

    if (litTime == 0 && canBurn()) {
        litDuration = litTime = getBurnDuration(items[SLOT_FUEL]);
        if (litTime > 0) {

            litFuel = items[SLOT_FUEL].id * 16 + (items[SLOT_FUEL].data & 15);
            items[SLOT_FUEL].useAsFuel();
            setChanged();
        }
    }
    if (isLit() && canBurn()) {
        if (++tickCount >= BURN_INTERVAL) { tickCount = 0; burn(); }
    } else {
        tickCount = 0;
    }
    if (wasLit != (litTime > 0))
        furnaceSetLitBlock(level, x, y, z, litTime > 0);
}

bool FurnaceTileEntity::shouldSave() {
    if (litTime > 0) return true;
    for (int i = 0; i < NUM_ITEMS; ++i)
        if (!items[i].isNull()) return true;
    return false;
}

bool FurnaceTileEntity::save(CompoundTag* tag) {
    if (!super::save(tag)) return false;
    ListTag* list = new ListTag("Items");
    for (int i = 0; i < NUM_ITEMS; i++) {
        if (items[i].isNull()) continue;
        CompoundTag* c = new CompoundTag();
        c->putByte("Slot", (char)i);
        items[i].save(c);
        list->add(c);
    }
    tag->put("Items", list);
    tag->putShort("BurnTime", (short)litTime);
    tag->putShort("CookTime", (short)tickCount);
    tag->putShort("LitFuel", (short)litFuel);
    return true;
}

void FurnaceTileEntity::load(CompoundTag* tag) {
    super::load(tag);
    for (int i = 0; i < NUM_ITEMS; i++) items[i].setNull();
    ListTag* list = tag->getList("Items");
    for (int i = 0; i < list->size(); i++) {
        CompoundTag* c = (CompoundTag*)list->get(i);
        if (!c) continue;
        int slot = (unsigned char)c->getByte("Slot");
        if (slot < 0 || slot >= NUM_ITEMS) continue;
        items[slot] = ItemInstance::fromTag(c);
    }
    litTime = tag->getShort("BurnTime");
    tickCount = tag->getShort("CookTime");
    litFuel = tag->getShort("LitFuel");
    litDuration = getBurnDuration(items[SLOT_FUEL]);
}
