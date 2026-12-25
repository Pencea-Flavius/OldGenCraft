
#include "world/item/potion_item.h"
#include "world/item/alchemy/potion_brewing.h"
#include "world/item/item_instance.h"
#include "world/effect/mob_effect.h"
#include "world/entity/player.h"
#include "world/entity/throwable.h"
#include "world/entity/entity_types.h"
#include "world/inventory/inventory.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/gui/strings.h"
#include <cstdio>
#include <cstring>
#include <string>

extern Level g_level;

bool PotionItem::isThrowable(int auxValue) { return (auxValue & PotionBrewing::THROWABLE_MASK) != 0; }

int PotionItem::getMobEffects(int auxValue, MobEffectInstance* out) {
    return PotionBrewing::getEffects(auxValue, out);
}

int PotionItem::getColor(int auxValue) { return PotionBrewing::getColorValue(auxValue); }

bool PotionItem::hasInstantenousEffects(int auxValue) {
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    int n = getMobEffects(auxValue, fx);
    for (int i = 0; i < n; i++)
        if (MobEffect::get(fx[i].id)->instantenous) return true;
    return false;
}

void PotionItem::use(ItemInstance* item, Player* player, World*) {
    if (isThrowable(item->data)) {
        g_level.playSound(player, "random.bow", 0.5f, 0.4f / (Entity::sharedRandom.nextFloat() * 0.4f + 0.8f));
        Throwable* t = new Throwable(&g_level, player->x, player->y, player->z, player->yRot, player->xRot,
                                     EntityTypes::IdThrownPotion, item->data);
        g_level.addEntity(t);
        if (!player->inventory->isCreative()) player->inventory->consumeSelected();
        return;
    }
    player->startUsingItem(*item, getMaxUseDuration());
}

void PotionItem::useTimeDepleted(ItemInstance* item, Player* player) {
    const bool instabuild = player->inventory->isCreative();
    if (!instabuild) item->count--;
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    int n = getMobEffects(item->data, fx);
    for (int i = 0; i < n; i++) player->addEffect(fx[i]);
    if (!instabuild) {
        if (item->count <= 0) {
            *item = ItemInstance(ITEM_GLASS_BOTTLE, 1, 0);
        } else {
            ItemInstance bottle(ITEM_GLASS_BOTTLE, 1, 0);
            if (!player->inventory->add(bottle)) player->drop(new ItemInstance(bottle));
        }
    }
}

bool PotionItem::isFoil(const ItemInstance* item) const {
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    return item && getMobEffects(item->data, fx) > 0;
}

unsigned short PotionItem::getUseDescriptionId(const ItemInstance* item) const {
    int brew = item ? item->data : 0;
    if (brew == 0) return IDS_POTION_DESC_WATER_BOTTLE;
    switch (brew & 0x200F) {
        case 0x2001: return IDS_POTION_DESC_REGENERATION;
        case 0x2002: return IDS_POTION_DESC_MOVESPEED;
        case 0x2003: return IDS_POTION_DESC_FIRERESISTANCE;
        case 0x2005: return IDS_POTION_DESC_HEAL;
        case 0x2006: return IDS_POTION_DESC_NIGHTVISION;
        case 0x200E: return IDS_POTION_DESC_INVISIBILITY;
        case 0x2008: return IDS_POTION_DESC_WEAKNESS;
        case 0x2009: return IDS_POTION_DESC_DAMAGEBOOST;
        case 0x200A: return IDS_POTION_DESC_MOVESLOWDOWN;
        case 0x2004: return IDS_POTION_DESC_POISON;
        case 0x200C: return IDS_POTION_DESC_HARM;
        case 0x200B: return IDS_POTION_DESC_JUMP;
        case 0x2007: return IDS_POTION_DESC_WITHER;
    }
    return IDS_POTION_DESC_EMPTY;
}

static int postfixId(int effect) {
    switch (effect) {
        case MobEffect::MOVEMENT_SPEED:    return IDS_POTION_MOVESPEED_POSTFIX;
        case MobEffect::MOVEMENT_SLOWDOWN: return IDS_POTION_MOVESLOWDOWN_POSTFIX;
        case MobEffect::DIG_SPEED:         return IDS_POTION_DIGSPEED_POSTFIX;
        case MobEffect::DIG_SLOWDOWN:      return IDS_POTION_DIGSLOWDOWN_POSTFIX;
        case MobEffect::DAMAGE_BOOST:      return IDS_POTION_DAMAGEBOOST_POSTFIX;
        case MobEffect::HEAL:              return IDS_POTION_HEAL_POSTFIX;
        case MobEffect::HARM:              return IDS_POTION_HARM_POSTFIX;
        case MobEffect::JUMP:              return IDS_POTION_JUMP_POSTFIX;
        case MobEffect::CONFUSION:         return IDS_POTION_CONFUSION_POSTFIX;
        case MobEffect::REGENERATION:      return IDS_POTION_REGENERATION_POSTFIX;
        case MobEffect::DAMAGE_RESISTANCE: return IDS_POTION_RESISTANCE_POSTFIX;
        case MobEffect::FIRE_RESISTANCE:   return IDS_POTION_FIRERESISTANCE_POSTFIX;
        case MobEffect::WATER_BREATHING:   return IDS_POTION_WATERBREATHING_POSTFIX;
        case MobEffect::INVISIBILITY:      return IDS_POTION_INVISIBILITY_POSTFIX;
        case MobEffect::BLINDNESS:         return IDS_POTION_BLINDNESS_POSTFIX;
        case MobEffect::NIGHT_VISION:      return IDS_POTION_NIGHTVISION_POSTFIX;
        case MobEffect::HUNGER:            return IDS_POTION_HUNGER_POSTFIX;
        case MobEffect::WEAKNESS:          return IDS_POTION_WEAKNESS_POSTFIX;
        case MobEffect::POISON:            return IDS_POTION_POISON_POSTFIX;
        case MobEffect::WITHER:            return IDS_POTION_WITHER_POSTFIX;
    }
    return 0;
}

static void replaceAll(std::string& s, const char* key, const char* with) {
    const size_t kl = strlen(key);
    for (size_t p = s.find(key); p != std::string::npos; p = s.find(key, p)) {
        s.replace(p, kl, with);
        p += strlen(with);
    }
}

const char* PotionItem::hoverName(int auxValue) {
    if (auxValue == 0) return getString(IDS_ITEM_WATER_BOTTLE);
    static std::string elementName;
    elementName = getString(IDS_ITEM_POTION);
    replaceAll(elementName, "{*splash*}", isThrowable(auxValue) ? getString(IDS_POTION_PREFIX_GRENADE) : "");
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    if (getMobEffects(auxValue, fx) > 0) {
        replaceAll(elementName, "{*prefix*}", "");
        replaceAll(elementName, "{*postfix*}", getString(postfixId(fx[0].id)));
    } else {
        replaceAll(elementName, "{*prefix*}", getString(PotionBrewing::getAppearanceName(auxValue)));
        replaceAll(elementName, "{*postfix*}", "");
    }

    while (!elementName.empty() && elementName[elementName.size() - 1] == ' ') elementName.erase(elementName.size() - 1);
    return elementName.c_str();
}

int PotionItem::hoverText(int auxValue, char* out, int outSize) {
    out[0] = 0;
    if (auxValue == 0) return 0;
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    int n = getMobEffects(auxValue, fx);
    if (n == 0) { snprintf(out, outSize, "%s", getString(IDS_POTION_EMPTY)); return 0; }
    int harmful = 0;
    for (int i = 0; i < n; i++) {
        const MobEffectInstance& e = fx[i];
        std::string line = getString(MobEffect::get(e.id)->descriptionId);
        if (e.amplifier > 0) {
            switch (e.amplifier) {
                case 1: line += " "; line += getString(IDS_POTION_POTENCY_1); break;
                case 2: line += " "; line += getString(IDS_POTION_POTENCY_2); break;
                case 3: line += " "; line += getString(IDS_POTION_POTENCY_3); break;
                default: line += getString(IDS_POTION_POTENCY_0); break;
            }
        }
        if (e.duration > 20) {
            int seconds = e.duration / 20, minutes = seconds / 60;
            seconds %= 60;
            char d[24];
            snprintf(d, sizeof d, seconds < 10 ? " (%d:0%d)" : " (%d:%d)", minutes, seconds);
            line += d;
        }
        size_t used = strlen(out);
        snprintf(out + used, outSize - used, "%s%s", i ? "\n" : "", line.c_str());
        if (MobEffect::get(e.id)->harmful) harmful |= 1 << i;
    }
    return harmful;
}

bool BottleItem::useOn(ItemInstance* item, Player* player, World* world, int x, int y, int z, int,
                       float, float, float) {
    if (!isWaterId((unsigned char)worldBlock(world, x, y, z))) return false;
    ItemInstance potion(ITEM_POTION, 1, 0);
    if (item->count <= 1) {
        *item = potion;
    } else {
        item->count--;
        if (!player->inventory->add(potion)) player->drop(new ItemInstance(potion));
    }
    return true;
}
