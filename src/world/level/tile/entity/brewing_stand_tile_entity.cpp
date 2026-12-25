
#include "world/level/tile/entity/brewing_stand_tile_entity.h"
#include "world/item/alchemy/potion_brewing.h"
#include "world/item/potion_item.h"
#include "world/item/item.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/effect/mob_effect.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"

BrewingStandTileEntity::BrewingStandTileEntity() : super(TE_BREWING_STAND), Container(ContainerType::BREWING_STAND) {
    rendererId = TR_NO_RENDER;
}

void BrewingStandTileEntity::tick() {
    if (brewTime > 0) {
        brewTime--;
        if (brewTime == 0) {
            doBrew();
        } else if (!isBrewable()) {
            brewTime = 0;
        } else if (ingredientId != items[INGREDIENT_SLOT].id) {
            brewTime = 0;
        }
    } else if (isBrewable()) {
        brewTime = 20 * PotionBrewing::BREWING_TIME_SECONDS;
        ingredientId = items[INGREDIENT_SLOT].id;
    }
    int newCount = getPotionBits();
    if (newCount != lastPotionCount) {
        lastPotionCount = newCount;
        if (level) worldSetData(level->w, x, y, z, (unsigned char)newCount);
    }
}

bool BrewingStandTileEntity::keepsBrew(int currentBrew, int newBrew) {
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    const bool curNone = PotionItem::getMobEffects(currentBrew, fx) == 0;
    const bool newNone = PotionItem::getMobEffects(newBrew, fx) == 0;
    const bool sameVector = (curNone && newNone) || (!curNone && !newNone && currentBrew == newBrew);
    const bool equals = !curNone && !newNone && sameVector;
    return (currentBrew > 0 && sameVector) || (!curNone && (equals || newNone));
}

bool BrewingStandTileEntity::isBrewable() const {
    const ItemInstance& ingredient = items[INGREDIENT_SLOT];
    if (ingredient.isNull() || ingredient.count <= 0) return false;
    Item* it = ingredient.getItem();
    if (!it || !it->hasPotionBrewingFormula()) return false;
    for (int dest = 0; dest < 3; dest++) {
        if (items[dest].isNull() || items[dest].id != ITEM_POTION) continue;
        int currentBrew = items[dest].data;
        int newBrew = NORMALISE_POTION_AUXVAL(applyIngredient(currentBrew, ingredient));
        if (!PotionItem::isThrowable(currentBrew) && PotionItem::isThrowable(newBrew)) return true;
        if (keepsBrew(currentBrew, newBrew)) {}
        else if (currentBrew != newBrew) return true;
    }
    return false;
}

void BrewingStandTileEntity::doBrew() {
    if (!isBrewable()) return;
    ItemInstance& ingredient = items[INGREDIENT_SLOT];
    for (int dest = 0; dest < 3; dest++) {
        if (items[dest].isNull() || items[dest].id != ITEM_POTION) continue;
        int currentBrew = items[dest].data;
        int newBrew = NORMALISE_POTION_AUXVAL(applyIngredient(currentBrew, ingredient));
        if (keepsBrew(currentBrew, newBrew)) {
            if (!PotionItem::isThrowable(currentBrew) && PotionItem::isThrowable(newBrew))
                items[dest].data = (short)newBrew;
        } else if (currentBrew != newBrew) {
            items[dest].data = (short)newBrew;
        }
    }

    ingredient.count--;
    if (ingredient.count <= 0) ingredient.setNull();
    setChanged();
}

int BrewingStandTileEntity::applyIngredient(int currentBrew, const ItemInstance& ingredient) {
    if (ingredient.isNull()) return currentBrew;
    Item* it = ingredient.getItem();
    if (it && it->hasPotionBrewingFormula())
        return PotionBrewing::applyBrew(currentBrew, it->potionBrewingFormula);
    return currentBrew;
}

int BrewingStandTileEntity::getPotionBits() const {
    int newCount = 0;
    for (int potion = 0; potion < 3; potion++)
        if (!items[potion].isNull()) newCount |= (1 << potion);
    return newCount;
}

ItemInstance* BrewingStandTileEntity::getItem(int slot) {
    if (slot < 0 || slot >= NUM_ITEMS) return 0;
    return &items[slot];
}

void BrewingStandTileEntity::setItem(int slot, ItemInstance* item) {
    if (slot < 0 || slot >= NUM_ITEMS) return;
    if (!item) { items[slot].setNull(); setChanged(); return; }
    items[slot] = *item;
    setChanged();
}

ItemInstance BrewingStandTileEntity::removeItem(int slot, int count) {
    if (slot < 0 || slot >= NUM_ITEMS || items[slot].isNull()) return ItemInstance();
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

bool BrewingStandTileEntity::save(CompoundTag* tag) {
    if (!super::save(tag)) return false;
    tag->putShort("BrewTime", (short)brewTime);
    ListTag* list = new ListTag("Items");
    for (int i = 0; i < NUM_ITEMS; i++) {
        if (items[i].isNull()) continue;
        CompoundTag* c = new CompoundTag();
        c->putByte("Slot", (char)i);
        items[i].save(c);
        list->add(c);
    }
    tag->put("Items", list);
    return true;
}

void BrewingStandTileEntity::load(CompoundTag* tag) {
    super::load(tag);
    for (int i = 0; i < NUM_ITEMS; i++) items[i].setNull();
    ListTag* list = tag->getList("Items");
    for (int i = 0; i < list->size(); i++) {
        CompoundTag* c = (CompoundTag*)list->get(i);
        if (!c) continue;
        int slot = c->getByte("Slot");
        if (slot >= 0 && slot < NUM_ITEMS)
            items[slot] = ItemInstance::fromTag(c);
    }
    brewTime = tag->getShort("BrewTime");
}
