#include "world/damagesource/damage_source.h"
#include "world/entity/mob.h"
#include "world/entity/entity_types.h"
#include "world/food/food_constants.h"

DamageSource::DamageSource(Msg m) : msg(m), exhaustion(FoodConstants::EXHAUSTION_ATTACK) {}

DamageSource& DamageSource::setBypassArmor() { bypassArmor_ = true; exhaustion = 0; return *this; }
DamageSource& DamageSource::setBypassInvul() { bypassInvul_ = true; return *this; }
DamageSource& DamageSource::setIsFire()      { isFireSource = true; return *this; }
DamageSource& DamageSource::setScalesWithDifficulty() { scalesWithDifficulty_ = true; return *this; }
DamageSource& DamageSource::setMagic()       { isMagic_ = true; return *this; }
DamageSource& DamageSource::setProjectile()  { isProjectile_ = true; return *this; }

const DamageSource DamageSource::inFire       = DamageSource(InFire).setIsFire();
const DamageSource DamageSource::onFire       = DamageSource(OnFire).setBypassArmor().setIsFire();
const DamageSource DamageSource::lava         = DamageSource(Lava).setIsFire();
const DamageSource DamageSource::inWall       = DamageSource(InWall).setBypassArmor();
const DamageSource DamageSource::drown        = DamageSource(Drown).setBypassArmor();
const DamageSource DamageSource::starve       = DamageSource(Starve).setBypassArmor();
const DamageSource DamageSource::cactus       = DamageSource(Cactus);
const DamageSource DamageSource::fall         = DamageSource(Fall).setBypassArmor();
const DamageSource DamageSource::outOfWorld   = DamageSource(OutOfWorld).setBypassArmor().setBypassInvul();
const DamageSource DamageSource::genericSource = DamageSource(Generic).setBypassArmor();
const DamageSource DamageSource::explosion    = DamageSource(Explosion).setScalesWithDifficulty();
const DamageSource DamageSource::controlledExplosion = DamageSource(ControlledExplosion);
const DamageSource DamageSource::magic        = DamageSource(Magic).setBypassArmor().setMagic();
const DamageSource DamageSource::dragonbreath = DamageSource(DragonBreath).setBypassArmor();
const DamageSource DamageSource::wither       = DamageSource(Wither).setBypassArmor();
const DamageSource DamageSource::anvil        = DamageSource(Anvil);
const DamageSource DamageSource::fallingBlock = DamageSource(FallingBlock);

static DamageSource entitySource(DamageSource::Msg m, Entity* e) {
    DamageSource s(m); s.entity = e; return s;
}
static DamageSource indirectSource(DamageSource::Msg m, Entity* e, Entity* owner) {
    DamageSource s(m); s.entity = e; s.owner = owner; s.indirect = true; return s;
}

DamageSource DamageSource::mobAttack(Mob* mob)          { return entitySource(MobAttack, (Entity*)mob); }
DamageSource DamageSource::playerAttack(Player* player) { return entitySource(PlayerAttack, (Entity*)player); }
DamageSource DamageSource::arrow(Entity* a, Entity* owner) {
    return indirectSource(Arrow, a, owner).setProjectile();
}
DamageSource DamageSource::fireball(Entity* f, Entity* owner) {
    if (owner == 0) return indirectSource(OnFire, f, f).setIsFire().setProjectile();
    return indirectSource(Fireball, f, owner).setIsFire().setProjectile();
}
DamageSource DamageSource::thrown(Entity* e, Entity* owner) {
    return indirectSource(Thrown, e, owner).setProjectile();
}
DamageSource DamageSource::indirectMagic(Entity* e, Entity* owner) {
    return indirectSource(IndirectMagic, e, owner).setBypassArmor().setMagic();
}
DamageSource DamageSource::thorns(Entity* source) {
    return entitySource(Thorns, source).setMagic();
}

bool DamageSource::scalesWithDifficulty() const {
    if (!entity) return scalesWithDifficulty_;
    return entity->isMob() && !entity->isPlayer();
}
