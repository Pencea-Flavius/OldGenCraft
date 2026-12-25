#include "world/effect/mob_effect.h"
#include "world/entity/mob.h"
#include "world/entity/player.h"
#include "client/gui/strings.h"

static const float EXHAUSTION_MINE = 0.025f;

#define FX(id, harm, mod, col, inst, desc) { id, harm, mod, col, inst, desc }
static const MobEffect kEffects[] = {
    FX(MobEffect::MOVEMENT_SPEED,    false, 1.0,  0x7cafc6, false, IDS_POTION_MOVESPEED),
    FX(MobEffect::MOVEMENT_SLOWDOWN, true,  0.5,  0x5a6c81, false, IDS_POTION_MOVESLOWDOWN),
    FX(MobEffect::DIG_SPEED,         false, 1.5,  0xd9c043, false, IDS_POTION_DIGSPEED),
    FX(MobEffect::DIG_SLOWDOWN,      true,  0.5,  0x4a4217, false, IDS_POTION_DIGSLOWDOWN),
    FX(MobEffect::DAMAGE_BOOST,      false, 1.0,  0x932423, false, IDS_POTION_DAMAGEBOOST),
    FX(MobEffect::HEAL,              false, 1.0,  0xf82423, true, IDS_POTION_HEAL),
    FX(MobEffect::HARM,              true,  0.5,  0x430a09, true, IDS_POTION_HARM),
    FX(MobEffect::JUMP,              false, 1.0,  0x786297, false, IDS_POTION_JUMP),
    FX(MobEffect::CONFUSION,         true,  0.25, 0x551d4a, false, IDS_POTION_CONFUSION),
    FX(MobEffect::REGENERATION,      false, 0.25, 0xcd5cab, false, IDS_POTION_REGENERATION),
    FX(MobEffect::DAMAGE_RESISTANCE, false, 1.0,  0x99453a, false, IDS_POTION_RESISTANCE),
    FX(MobEffect::FIRE_RESISTANCE,   false, 1.0,  0xe49a3a, false, IDS_POTION_FIRERESISTANCE),
    FX(MobEffect::WATER_BREATHING,   false, 1.0,  0x2e5299, false, IDS_POTION_WATERBREATHING),
    FX(MobEffect::INVISIBILITY,      false, 1.0,  0x7f8392, false, IDS_POTION_INVISIBILITY),
    FX(MobEffect::BLINDNESS,         true,  0.25, 0x1f1f23, false, IDS_POTION_BLINDNESS),
    FX(MobEffect::NIGHT_VISION,      false, 1.0,  0x1f1fa1, false, IDS_POTION_NIGHTVISION),
    FX(MobEffect::HUNGER,            true,  0.5,  0x587653, false, IDS_POTION_HUNGER),
    FX(MobEffect::WEAKNESS,          true,  0.5,  0x484d48, false, IDS_POTION_WEAKNESS),
    FX(MobEffect::POISON,            true,  0.25, 0x4e9331, false, IDS_POTION_POISON),
    FX(MobEffect::WITHER,            true,  0.25, 0x352a27, false, IDS_POTION_WITHER),
};
#undef FX

const MobEffect* MobEffect::get(int id) {
    if (id < MOVEMENT_SPEED || id > WITHER) return 0;
    return &kEffects[id - MOVEMENT_SPEED];
}

void MobEffect::applyInstantenousEffect(Entity* source, Mob* mob, int amplification, double scale) const {
    const bool inverted = mob->isInvertedHealAndHarm();
    int amount = (int)(scale * (double)(6 << amplification) + .5);
    if ((id == HEAL && !inverted) || (id == HARM && inverted)) {
        mob->heal(amount);
    } else if ((id == HARM && !inverted) || (id == HEAL && inverted)) {
        if (source == 0) mob->hurt(DamageSource::magic, amount);
        else             mob->hurt(DamageSource::indirectMagic(mob, source), amount);
    }
}

void MobEffect::applyEffectTick(Mob* mob, int amplification) const {
    const bool inverted = mob->isInvertedHealAndHarm();
    if (id == REGENERATION) {
        if (mob->health < mob->getMaxHealth()) mob->heal(1);
    } else if (id == POISON) {
        if (mob->health > 1) mob->hurt(DamageSource::magic, 1);
    } else if (id == WITHER) {
        mob->hurt(DamageSource::wither, 1);
    } else if (id == HUNGER && mob->isPlayer()) {

        ((Player*)mob)->causeFoodExhaustion(EXHAUSTION_MINE * (amplification + 1));
    } else if ((id == HEAL && !inverted) || (id == HARM && inverted)) {
        mob->heal(6 << amplification);
    } else if ((id == HARM && !inverted) || (id == HEAL && inverted)) {
        mob->hurt(DamageSource::magic, 6 << amplification);
    }
}

bool MobEffect::isDurationEffectTick(int remainingDuration, int amplification) const {
    if (id == REGENERATION || id == POISON) {
        int interval = 25 >> amplification;
        if (interval > 0) return (remainingDuration % interval) == 0;
        return true;
    }
    if (id == WITHER) {
        const int interval = 40 >> amplification;
        return interval <= 0 || (remainingDuration % interval) == 0;
    }
    if (id == HUNGER) return true;
    return false;
}

void MobEffectInstance::update(const MobEffectInstance& takeOver) {
    if (takeOver.amplifier > amplifier) {
        amplifier = takeOver.amplifier;
        duration = takeOver.duration;
    } else if (takeOver.amplifier == amplifier && duration < takeOver.duration) {
        duration = takeOver.duration;
    } else if (!takeOver.ambient) {
        ambient = false;
    }
}

bool MobEffectInstance::tick(Mob* target) {
    if (duration > 0) {
        const MobEffect* e = MobEffect::get(id);

        bool fire = e && (e->instantenous ? duration >= 1
                                          : e->isDurationEffectTick(duration, amplifier));
        if (fire) e->applyEffectTick(target, amplifier);
        --duration;
    }
    return duration > 0;
}

unsigned int mobEffectsColor(const MobEffectInstance* const* effects, int n) {
    if (n <= 0) return 0x385dc6;
    float red = 0, green = 0, blue = 0, count = 0;
    for (int i = 0; i < n; i++) {
        const MobEffect* e = MobEffect::get(effects[i]->id);
        unsigned int c = e ? e->color : 0;
        for (int potency = 0; potency <= effects[i]->amplifier; potency++) {
            red   += (float)((c >> 16) & 0xff) / 255.0f;
            green += (float)((c >> 8) & 0xff) / 255.0f;
            blue  += (float)(c & 0xff) / 255.0f;
            count++;
        }
    }
    red = (red / count) * 255.0f;
    green = (green / count) * 255.0f;
    blue = (blue / count) * 255.0f;
    return ((int)red) << 16 | ((int)green) << 8 | ((int)blue);
}
