
#include "world/item/alchemy/potion_brewing.h"
#include "client/gui/strings.h"
#include <cmath>
#include <cstring>
#include <map>

namespace PotionBrewing {

static const int DEFAULT_APPEARANCES[] = {
    IDS_POTION_PREFIX_MUNDANE, IDS_POTION_PREFIX_UNINTERESTING, IDS_POTION_PREFIX_BLAND,
    IDS_POTION_PREFIX_CLEAR, IDS_POTION_PREFIX_MILKY, IDS_POTION_PREFIX_DIFFUSE,
    IDS_POTION_PREFIX_ARTLESS, IDS_POTION_PREFIX_THIN, IDS_POTION_PREFIX_AWKWARD,
    IDS_POTION_PREFIX_FLAT, IDS_POTION_PREFIX_BULKY, IDS_POTION_PREFIX_BUNGLING,
    IDS_POTION_PREFIX_BUTTERED, IDS_POTION_PREFIX_SMOOTH, IDS_POTION_PREFIX_SUAVE,
    IDS_POTION_PREFIX_DEBONAIR, IDS_POTION_PREFIX_THICK, IDS_POTION_PREFIX_ELEGANT,
    IDS_POTION_PREFIX_FANCY, IDS_POTION_PREFIX_CHARMING, IDS_POTION_PREFIX_DASHING,
    IDS_POTION_PREFIX_REFINED, IDS_POTION_PREFIX_CORDIAL, IDS_POTION_PREFIX_SPARKLING,
    IDS_POTION_PREFIX_POTENT, IDS_POTION_PREFIX_FOUL, IDS_POTION_PREFIX_ODORLESS,
    IDS_POTION_PREFIX_RANK, IDS_POTION_PREFIX_HARSH, IDS_POTION_PREFIX_ACRID,
    IDS_POTION_PREFIX_GROSS, IDS_POTION_PREFIX_STINKY,
};

const char* const MOD_NETHERWART = "+4&!13";
const char* const MOD_WATER = "";
const char* const MOD_SUGAR = "-0+1-2-3&4-4+13";
const char* const MOD_GHASTTEARS = "+0-1-2-3&4-4+13";
const char* const MOD_SPIDEREYE = "-0-1+2-3&4-4+13";
const char* const MOD_FERMENTEDEYE = "-0+3-4+13";
const char* const MOD_SPECKLEDMELON = "+0-1+2-3&4-4+13";
const char* const MOD_BLAZEPOWDER = "+0-1-2+3&4-4+13";
const char* const MOD_GOLDENCARROT = "-0+1+2-3+13&4-4";
const char* const MOD_MAGMACREAM = "+0+1-2-3&4-4+13";
const char* const MOD_REDSTONE = "-5+6-7";
const char* const MOD_GLOWSTONE = "+5-6-7";

const char* const MOD_GUNPOWDER = "+14";

struct Formula { int effect; const char* f; };
static const Formula kDuration[] = {
    { MobEffect::REGENERATION,      "0 & !1 & !2 & !3 & 0+6" },
    { MobEffect::MOVEMENT_SPEED,    "!0 & 1 & !2 & !3 & 1+6" },
    { MobEffect::FIRE_RESISTANCE,   "0 & 1 & !2 & !3 & 0+6" },
    { MobEffect::HEAL,              "0 & !1 & 2 & !3" },
    { MobEffect::POISON,            "!0 & !1 & 2 & !3 & 2+6" },
    { MobEffect::WEAKNESS,          "!0 & !1 & !2 & 3 & 3+6" },
    { MobEffect::HARM,              "!0 & !1 & 2 & 3" },
    { MobEffect::MOVEMENT_SLOWDOWN, "!0 & 1 & !2 & 3 & 3+6" },
    { MobEffect::DAMAGE_BOOST,      "0 & !1 & !2 & 3 & 3+6" },
    { MobEffect::NIGHT_VISION,      "!0 & 1 & 2 & !3 & 2+6" },
    { MobEffect::INVISIBILITY,      "!0 & 1 & 2 & 3 & 2+6" },

    { MobEffect::JUMP,              "0 & 1 & !2 & 3 & 3+6" },
    { MobEffect::WITHER,            "0 & 1 & 2 & !3 & 0+6" },
};

static const Formula kAmplifier[] = {
    { MobEffect::MOVEMENT_SPEED, "5" }, { MobEffect::DIG_SPEED, "5" }, { MobEffect::DAMAGE_BOOST, "5" },
    { MobEffect::REGENERATION, "5" }, { MobEffect::HARM, "5" }, { MobEffect::HEAL, "5" },
    { MobEffect::DAMAGE_RESISTANCE, "5" }, { MobEffect::POISON, "5" },
    { MobEffect::JUMP, "5" }, { MobEffect::WITHER, "5" },
};
static const char* lookup(const Formula* t, int n, int effect) {
    for (int i = 0; i < n; i++) if (t[i].effect == effect) return t[i].f;
    return 0;
}

bool isLit(int brew, int position) { return (brew & (1 << position)) != 0; }
static int isBit(int brew, int position) { return isLit(brew, position) ? 1 : 0; }
static int isNotBit(int brew, int position) { return isLit(brew, position) ? 0 : 1; }

int getAppearanceValue(int brew) { return valueOf(brew, 5, 4, 3, 2, 1); }
int getAppearanceName(int brew) { return DEFAULT_APPEARANCES[getAppearanceValue(brew)]; }

static int constructParsedValue(bool isNot, bool isNeg, int valuePart, int brew) {
    int value = isNot ? isNotBit(brew, valuePart) : isBit(brew, valuePart);
    if (isNeg) value *= -1;
    return value;
}

static int parseEffectFormulaValue(const char* def, int start, int end, int brew) {
    const int len = (int)strlen(def);
    if (start >= len || end < 0 || start >= end) return 0;

    const char* amp = strchr(def + start, '&');
    int andIndex = amp ? (int)(amp - def) : -1;
    if (andIndex >= 0 && andIndex < end) {
        int leftSide = parseEffectFormulaValue(def, start, andIndex - 1, brew);
        if (leftSide <= 0) return 0;
        int rightSide = parseEffectFormulaValue(def, andIndex + 1, end, brew);
        if (rightSide <= 0) return 0;
        return leftSide > rightSide ? leftSide : rightSide;
    }
    bool hasValue = false, isNot = false, isNeg = false;
    int valuePart = 0, result = 0;
    for (int i = start; i < end; i++) {
        char current = def[i];
        if (current >= '0' && current <= '9') {
            valuePart = valuePart * 10 + (current - '0');
            hasValue = true;
        } else if (current == '!' || current == '-' || current == '+') {
            if (hasValue) {
                result += constructParsedValue(isNot, isNeg, valuePart, brew);
                hasValue = isNeg = isNot = false;
                valuePart = 0;
            }
            if (current == '!') isNot = true;
            else if (current == '-') isNeg = true;
        }
    }
    if (hasValue) result += constructParsedValue(isNot, isNeg, valuePart, brew);
    return result;
}

int getEffects(int brew, MobEffectInstance* out) {
    int n = 0;
    for (int id = 0; id < MobEffect::NUM_EFFECTS; ++id) {
        const MobEffect* effect = MobEffect::get(id);
        if (!effect) continue;
        const char* durationString = lookup(kDuration, sizeof(kDuration) / sizeof(kDuration[0]), id);
        if (!durationString) continue;
        int duration = parseEffectFormulaValue(durationString, 0, (int)strlen(durationString), brew);
        if (duration <= 0) continue;
        int amplifier = 0;
        if (const char* amplifierString = lookup(kAmplifier, sizeof(kAmplifier) / sizeof(kAmplifier[0]), id)) {
            amplifier = parseEffectFormulaValue(amplifierString, 0, (int)strlen(amplifierString), brew);
            if (amplifier < 0) amplifier = 0;
        }
        if (effect->instantenous) {
            duration = 1;
        } else {

            duration = (20 * 60) * (duration * 3 + (duration - 1) * 2);
            duration >>= amplifier;
            duration = (int)floor((double)duration * effect->durationModifier + 0.5);
            if ((brew & THROWABLE_MASK) != 0) duration = (int)floor((double)duration * .75 + .5 + 0.5);
        }
        out[n++] = MobEffectInstance(id, duration, amplifier);
    }
    return n;
}

int getColorValue(int brew) {
    static std::map<int, int> cachedColors;
    std::map<int, int>::iterator it = cachedColors.find(brew);
    if (it != cachedColors.end()) return it->second;
    MobEffectInstance fx[MobEffect::NUM_EFFECTS];
    int n = getEffects(brew, fx);
    const MobEffectInstance* p[MobEffect::NUM_EFFECTS];
    for (int i = 0; i < n; i++) p[i] = &fx[i];
    int color = (int)mobEffectsColor(p, n);
    cachedColors[brew] = color;
    return color;
}

static int applyBrewBit(int currentBrew, int bit, bool isNeg, bool isNot, bool isRequired) {
    if (isRequired) {

        if (isLit(currentBrew, bit) == isNot) return 0;
    } else if (isNeg) {
        currentBrew &= ~(1 << bit);
    } else if (isNot) {
        currentBrew ^= (1 << bit);
    } else {
        currentBrew |= (1 << bit);
    }
    return currentBrew;
}

int applyBrew(int currentBrew, const char* formula) {
    const int end = (int)strlen(formula);
    bool hasValue = false, isNot = false, isNeg = false, isRequired = false;
    int valuePart = 0;
    for (int i = 0; i < end; i++) {
        char current = formula[i];
        if (current >= '0' && current <= '9') {
            valuePart = valuePart * 10 + (current - '0');
            hasValue = true;
            continue;
        }
        if (current != '!' && current != '-' && current != '+' && current != '&') continue;
        if (hasValue) {
            currentBrew = applyBrewBit(currentBrew, valuePart, isNeg, isNot, isRequired);
            hasValue = isNeg = isNot = isRequired = false;
            valuePart = 0;
        }
        if (current == '!') isNot = true;
        else if (current == '-') isNeg = true;
        else if (current == '&') isRequired = true;
    }
    if (hasValue) currentBrew = applyBrewBit(currentBrew, valuePart, isNeg, isNot, isRequired);
    return currentBrew & BREW_MASK;
}

int setBit(int brew, int position, bool onOff) {
    return onOff ? brew | (1 << position) : brew & ~(1 << position);
}

int valueOf(int brew, int p1, int p2, int p3, int p4) {
    return (isLit(brew, p1) ? 0x08 : 0) | (isLit(brew, p2) ? 0x04 : 0) | (isLit(brew, p3) ? 0x02 : 0) |
           (isLit(brew, p4) ? 0x01 : 0);
}

int valueOf(int brew, int p1, int p2, int p3, int p4, int p5) {
    return (isLit(brew, p1) ? 0x10 : 0) | (isLit(brew, p2) ? 0x08 : 0) | (isLit(brew, p3) ? 0x04 : 0) |
           (isLit(brew, p4) ? 0x02 : 0) | (isLit(brew, p5) ? 0x01 : 0);
}

}
