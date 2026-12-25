#include "world/entity/firework_rocket.h"
#include "client/renderer/particle.h"
#include "nbt/compound_tag.h"
#include "world/entity/entity_renderer_id.h"
#include "world/entity/entity_types.h"
#include "world/item/item.h"
#include "world/level/level.h"

void FireworkRocket::init() {
    entityRendererId = ER_SNOWBALL_RENDERER;
    setSize(0.25f, 0.25f);
    heightOffset = 0;
    life = lifetime = 0;
}

FireworkRocket::FireworkRocket(Level* level) : Entity(level) { init(); }

FireworkRocket::FireworkRocket(Level* level, float px, float py, float pz, const ItemInstance& item) : Entity(level) {
    init();
    setPos(px, py, pz);
    xo = xOld = x; yo = yOld = y; zo = zOld = z;
    int flight = 1;
    Firework f;
    if (fireworkGet(item.extra, &f)) { flight += f.flight; firework = item.extra; }
    xd = sharedRandom.nextGaussian() * 0.001f;
    zd = sharedRandom.nextGaussian() * 0.001f;
    yd = 0.05f;
    lifetime = 10 * flight + sharedRandom.nextInt(6) + sharedRandom.nextInt(7);
}

int FireworkRocket::getEntityTypeId() const { return EntityTypes::IdFireworkRocket; }

bool FireworkRocket::getSpriteItem(short* id, short* data) const { *id = ITEM_FIREWORKS; *data = 0; return true; }

void FireworkRocket::tick() {
    xOld = x; yOld = y; zOld = z;
    Entity::tick();
    xd *= 1.15f;
    zd *= 1.15f;
    yd += 0.04f;
    move(xd, yd, zd);
    if (life == 0) level->playSound(x, y, z, "fireworks.launch", 1.0f, 1.0f, 16.0f * 3);
    life++;
    particlesFireworkTrail(x, y - 0.3f, z, sharedRandom.nextGaussian() * 0.05f, -yd * 0.5f,
                           sharedRandom.nextGaussian() * 0.05f);
    if (life > lifetime) {
        particlesFirework(x, y, z, xd, yd, zd, firework);
        remove();
    }
}

void FireworkRocket::addAdditonalSaveData(CompoundTag* tag) {
    tag->putInt("Life", life);
    tag->putInt("LifeTime", lifetime);
    if (firework.size()) tag->putByteArray("Fireworks", firework.data(), firework.size());
}

void FireworkRocket::readAdditionalSaveData(CompoundTag* tag) {
    life = tag->getInt("Life");
    lifetime = tag->getInt("LifeTime");
    TagMemoryChunk c = tag->getByteArray("Fireworks");
    if (c.len > 0) firework.set(c.data, c.len);
}
