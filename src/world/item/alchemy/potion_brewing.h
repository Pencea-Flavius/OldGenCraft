
#ifndef MCPSP_WORLD_ITEM_ALCHEMY_POTION_BREWING_H
#define MCPSP_WORLD_ITEM_ALCHEMY_POTION_BREWING_H

#include "world/effect/mob_effect.h"

namespace PotionBrewing {
    static const int BREWING_TIME_SECONDS = 20;
    static const int THROWABLE_BIT = 14;
    static const int THROWABLE_MASK = 1 << THROWABLE_BIT;
    static const int NUM_BITS = 15;
    static const int BREW_MASK = 0x7fff;

    extern const char* const MOD_WATER;
    extern const char* const MOD_SUGAR;
    extern const char* const MOD_GHASTTEARS;
    extern const char* const MOD_SPIDEREYE;
    extern const char* const MOD_FERMENTEDEYE;
    extern const char* const MOD_SPECKLEDMELON;
    extern const char* const MOD_BLAZEPOWDER;
    extern const char* const MOD_MAGMACREAM;
    extern const char* const MOD_REDSTONE;
    extern const char* const MOD_GLOWSTONE;
    extern const char* const MOD_NETHERWART;
    extern const char* const MOD_GUNPOWDER;
    extern const char* const MOD_GOLDENCARROT;

    bool isLit(int brew, int position);
    int  getAppearanceValue(int brew);

    int  getAppearanceName(int brew);

    int  getColorValue(int brew);

    int  getEffects(int brew, MobEffectInstance* out);
    int  applyBrew(int currentBrew, const char* formula);
    int  setBit(int brew, int position, bool onOff);
    int  valueOf(int brew, int p1, int p2, int p3, int p4);
    int  valueOf(int brew, int p1, int p2, int p3, int p4, int p5);
}

#define MASK_SPLASH          0x4000
#define MASK_BIT13           0x2000
#define MASK_TYPE_AWKWARD    0x0010
#define MASK_LEVEL2          0x0020
#define MASK_EXTENDED        0x0040

#define NORMALISE_POTION_AUXVAL(aux) ((aux) & (MASK_BIT13 | MASK_SPLASH | 0xFF))

#endif
