
#ifndef MCPSP_WORLD_EFFECT_MOB_EFFECT_H
#define MCPSP_WORLD_EFFECT_MOB_EFFECT_H

class Mob;
class Entity;

class MobEffect {
public:
    static const int NUM_EFFECTS = 32;
    enum {
        MOVEMENT_SPEED = 1, MOVEMENT_SLOWDOWN = 2, DIG_SPEED = 3, DIG_SLOWDOWN = 4,
        DAMAGE_BOOST = 5, HEAL = 6, HARM = 7, JUMP = 8, CONFUSION = 9,
        REGENERATION = 10, DAMAGE_RESISTANCE = 11, FIRE_RESISTANCE = 12,
        WATER_BREATHING = 13, INVISIBILITY = 14, BLINDNESS = 15, NIGHT_VISION = 16,
        HUNGER = 17, WEAKNESS = 18, POISON = 19, WITHER = 20
    };

    static const MobEffect* get(int id);

    const int    id;
    const bool   harmful;
    const double durationModifier;
    const unsigned int color;
    const bool   instantenous;
    const int    descriptionId;

    void applyEffectTick(Mob* mob, int amplification) const;

    void applyInstantenousEffect(Entity* source, Mob* mob, int amplification, double scale) const;
    bool isDurationEffectTick(int remainingDuration, int amplification) const;
};

class MobEffectInstance {
public:
    int id = 0, duration = 0, amplifier = 0;
    bool ambient = false;

    MobEffectInstance() {}
    MobEffectInstance(int id, int duration, int amplifier = 0, bool ambient = false)
        : id(id), duration(duration), amplifier(amplifier), ambient(ambient) {}

    void update(const MobEffectInstance& takeOver);

    bool tick(Mob* target);
};

unsigned int mobEffectsColor(const MobEffectInstance* const* effects, int n);

#endif
