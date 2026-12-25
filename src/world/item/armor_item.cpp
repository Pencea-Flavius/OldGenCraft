#include "world/item/armor_item.h"
#include "world/entity/player.h"
#include "world/inventory/inventory.h"
#include "world/item/item_instance.h"
#include "world/entity/animal/sheep.h"

const int ArmorItem::healthPerSlot[4] = { 11, 16, 15, 13 };

ArmorItem::ArmorMaterial::ArmorMaterial(int durabilityMultiplier, int p0, int p1, int p2, int p3,
                                        int enchantmentValue)
    : durabilityMultiplier(durabilityMultiplier), enchantmentValue(enchantmentValue) {
    slotProtections[0] = p0;
    slotProtections[1] = p1;
    slotProtections[2] = p2;
    slotProtections[3] = p3;
}

int ArmorItem::ArmorMaterial::getHealthForSlot(int slot) const {
    return healthPerSlot[slot] * durabilityMultiplier;
}

int ArmorItem::ArmorMaterial::getDefenseForSlot(int slot) const {
    return slotProtections[slot];
}

ArmorItem::ArmorItem(short id, const ArmorMaterial& material, int slot, int icon)
    : Item(id), material(&material), slot(slot), defense(material.getDefenseForSlot(slot)), icon(icon) {
    maxStackSize = 1;
    maxDamage    = (short)material.getHealthForSlot(slot);
}

const ArmorItem::ArmorMaterial ArmorItem::CLOTH  (5,  1, 3, 2, 1, 15);
const ArmorItem::ArmorMaterial ArmorItem::CHAIN  (15, 2, 5, 4, 1, 12);
const ArmorItem::ArmorMaterial ArmorItem::IRON   (15, 2, 6, 5, 2, 9);
const ArmorItem::ArmorMaterial ArmorItem::GOLD   (7,  2, 5, 3, 1, 25);
const ArmorItem::ArmorMaterial ArmorItem::DIAMOND(33, 3, 8, 6, 3, 10);

int ArmorItem::ArmorMaterial::getTierItemId() const {
    if (this == &CLOTH)   return ITEM_LEATHER;
    if (this == &CHAIN)   return ITEM_IRON_INGOT;
    if (this == &GOLD)    return ITEM_GOLD_INGOT;
    if (this == &IRON)    return ITEM_IRON_INGOT;
    if (this == &DIAMOND) return ITEM_DIAMOND;
    return -1;
}

void ArmorItem::use(ItemInstance* item, Player* player, World*) {
    if (player->getArmor(slot)) return;
    ItemInstance worn = *item;
    worn.count = 1;
    player->setArmor(slot, &worn);
    player->inventory->consumeSelected();
}

ArmorItem* ArmorItem::asArmor(const ItemInstance& item) {
    Item* it = item.getItem();
    return (it && it->isArmor()) ? (ArmorItem*)it : 0;
}

bool ArmorItem::hasCustomColor(const ItemInstance& item) {
    ArmorItem* a = asArmor(item);
    return a && a->isCloth() && item.customColor >= 0;
}

int ArmorItem::getColor(const ItemInstance& item) {
    ArmorItem* a = asArmor(item);
    if (!a || !a->isCloth()) return -1;
    return item.customColor >= 0 ? item.customColor : DEFAULT_LEATHER_COLOR;
}

void ArmorItem::clearColor(ItemInstance& item) {
    ArmorItem* a = asArmor(item);
    if (!a || !a->isCloth()) return;
    item.customColor = -1;
}

void ArmorItem::setColor(ItemInstance& item, int color) {
    item.customColor = color;
}

ItemInstance ArmorItem::assembleDyedArmor(const ItemInstance& dye, const ItemInstance& armorStack) {
    const ItemInstance* slots[2] = { &dye, &armorStack };
    ItemInstance target;
    bool haveTarget = false;
    int colorTotals[3] = { 0, 0, 0 };
    int intensityTotal = 0;
    int colourCounts = 0;
    ArmorItem* armor = 0;

    for (int slot = 0; slot < 2; slot++) {
        const ItemInstance& item = *slots[slot];
        if (item.isNull()) continue;
        ArmorItem* a = asArmor(item);
        if (a) {
            armor = a;
            if (a->isCloth() && !haveTarget) {
                target = item;
                haveTarget = true;
                if (hasCustomColor(item)) {
                    int color = getColor(target);
                    float red   = (float)((color >> 16) & 0xFF) / 0xFF;
                    float green = (float)((color >> 8) & 0xFF) / 0xFF;
                    float blue  = (float)(color & 0xFF) / 0xFF;
                    float m = red > green ? red : green; if (blue > m) m = blue;
                    intensityTotal = (int)((float)intensityTotal + m * 0xFF);
                    colorTotals[0] = (int)((float)colorTotals[0] + red * 0xFF);
                    colorTotals[1] = (int)((float)colorTotals[1] + green * 0xFF);
                    colorTotals[2] = (int)((float)colorTotals[2] + blue * 0xFF);
                    colourCounts++;
                }
            } else {
                return ItemInstance();
            }
        } else if (item.id == ITEM_DYE_POWDER) {

            int tileData = ~item.data & 0xf;
            int red   = (int)(Sheep::COLOR[tileData][0] * 0xFF);
            int green = (int)(Sheep::COLOR[tileData][1] * 0xFF);
            int blue  = (int)(Sheep::COLOR[tileData][2] * 0xFF);
            int m = red > green ? red : green; if (blue > m) m = blue;
            intensityTotal += m;
            colorTotals[0] += red;
            colorTotals[1] += green;
            colorTotals[2] += blue;
            colourCounts++;
        } else {
            return ItemInstance();
        }
    }
    if (!armor || !haveTarget || colourCounts == 0) return ItemInstance();

    int red   = colorTotals[0] / colourCounts;
    int green = colorTotals[1] / colourCounts;
    int blue  = colorTotals[2] / colourCounts;

    float averageIntensity = (float)intensityTotal / colourCounts;
    int mx = red > green ? red : green; if (blue > mx) mx = blue;
    float resultIntensity = (float)mx;

    red   = (int)((float)red * averageIntensity / resultIntensity);
    green = (int)((float)green * averageIntensity / resultIntensity);
    blue  = (int)((float)blue * averageIntensity / resultIntensity);

    int rgb = red;
    rgb = (rgb << 8) + green;
    rgb = (rgb << 8) + blue;

    setColor(target, rgb);
    return target;
}
