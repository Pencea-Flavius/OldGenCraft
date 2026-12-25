#pragma once

class Entity;
class Mob;
class Player;

struct DamageSource {

    enum Msg : unsigned char {
        InFire, OnFire, Lava, InWall, Drown, Starve, Cactus, Fall, OutOfWorld,
        Generic, Explosion, ControlledExplosion, Magic, DragonBreath, Wither, Anvil, FallingBlock,
        MobAttack, PlayerAttack, Arrow, Fireball, Thrown, IndirectMagic, Thorns
    };

    Msg   msg;
    bool  bypassArmor_      = false;
    bool  bypassInvul_      = false;
    bool  isFireSource      = false;
    bool  isProjectile_     = false;
    bool  scalesWithDifficulty_ = false;
    bool  isMagic_          = false;
    bool  indirect          = false;
    float exhaustion;
    Entity* entity = 0;
    Entity* owner  = 0;

    explicit DamageSource(Msg m);

    static const DamageSource inFire, onFire, lava, inWall, drown, starve, cactus,
        fall, outOfWorld, genericSource, explosion, controlledExplosion, magic,
        dragonbreath, wither, anvil, fallingBlock;

    static DamageSource mobAttack(Mob* mob);
    static DamageSource playerAttack(Player* player);
    static DamageSource arrow(Entity* arrow, Entity* owner);
    static DamageSource fireball(Entity* fireball, Entity* owner);
    static DamageSource thrown(Entity* entity, Entity* owner);
    static DamageSource indirectMagic(Entity* entity, Entity* owner);
    static DamageSource thorns(Entity* source);

    bool  isProjectile() const   { return isProjectile_; }
    bool  isBypassArmor() const  { return bypassArmor_; }
    bool  isBypassInvul() const  { return bypassInvul_; }
    bool  isFire() const         { return isFireSource; }
    bool  isMagic() const        { return isMagic_; }
    float getFoodExhaustion() const { return exhaustion; }

    bool  scalesWithDifficulty() const;

    Entity* getEntity() const       { return indirect ? owner : entity; }
    Entity* getDirectEntity() const { return entity; }

    bool is(Msg m) const { return msg == m; }

    DamageSource& setBypassArmor();
    DamageSource& setBypassInvul();
    DamageSource& setIsFire();
    DamageSource& setScalesWithDifficulty();
    DamageSource& setMagic();
    DamageSource& setProjectile();
};
