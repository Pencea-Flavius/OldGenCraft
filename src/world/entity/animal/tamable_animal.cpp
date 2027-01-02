#include "world/entity/animal/tamable_animal.h"
#include "world/entity/ai/goals/sit_goal.h"
#include "world/entity/local_player.h"
#include "world/level/level.h"
#include "net/net_game.h"
#include "nbt/compound_tag.h"
#include "client/renderer/particle.h"
#include <string.h>

TamableAnimal::TamableAnimal(Level* level) : Animal(level) {
    ownerName[0] = 0;
    sitGoal = new SitGoal(this);
}

TamableAnimal::~TamableAnimal() { delete sitGoal; }

void TamableAnimal::setOwnerUUID(const char* name) {
    strncpy(ownerName, name ? name : "", sizeof(ownerName) - 1);
    ownerName[sizeof(ownerName) - 1] = 0;
}

Mob* TamableAnimal::getOwner() {
    if (!ownerName[0]) return 0;

    LocalPlayer* p = level->players[0];
    if (!strcmp(ownerName, "Player2")) p = level->playerCount > 1 ? level->players[1] : 0;
    if (ownerName[0] == '@') {
        p = 0;
        for (int i = 1; i < level->playerCount; i++) if (!strcmp(netNameOf(level->players[i]), ownerName + 1)) { p = level->players[i]; break; }
    }
    if (!p || p->removed || !p->isAlive()) return 0;
    return (Mob*)p;
}

void TamableAnimal::addAdditonalSaveData(CompoundTag* tag) {
    Animal::addAdditonalSaveData(tag);
    tag->putString("Owner", ownerName);
    tag->putBoolean("Sitting", isSitting());
}

void TamableAnimal::readAdditionalSaveData(CompoundTag* tag) {
    Animal::readAdditionalSaveData(tag);
    std::string owner = tag->getString("Owner");
    if (owner.length() > 0) {
        setOwnerUUID(owner.c_str());
        setTame(true);
    }
    sitGoal->wantToSit(tag->getBoolean("Sitting"));

    setSitting(tag->getBoolean("Sitting"));
}

void TamableAnimal::spawnTamingParticles(bool success) {
    for (int i = 0; i < 7; i++) {
        float xa = sharedRandom.nextGaussian() * 0.02f;
        float ya = sharedRandom.nextGaussian() * 0.02f;
        float za = sharedRandom.nextGaussian() * 0.02f;
        float px = x + sharedRandom.nextFloat() * bbWidth * 2 - bbWidth;
        float py = (y - heightOffset) + .5f + sharedRandom.nextFloat() * bbHeight;
        float pz = z + sharedRandom.nextFloat() * bbWidth * 2 - bbWidth;
        if (success) particlesHeart(px, py, pz, xa, ya, za);
        else         particlesSmoke(px, py, pz, xa, ya, za);
    }
}
