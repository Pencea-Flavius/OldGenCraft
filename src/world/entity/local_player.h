
#ifndef MCPSP_WORLD_ENTITY_LOCAL_PLAYER_H
#define MCPSP_WORLD_ENTITY_LOCAL_PLAYER_H

#include "platform/input.h"
#include "world/entity/player.h"

class LocalPlayer : public Player {
public:
    LocalPlayer(Level* level);
    virtual void changeDimension(int dim);

    using Mob::aiStep;

    void aiStep(unsigned int btn, unsigned char lx, unsigned char ly,
                unsigned char rx = 128, unsigned char ry = 128);

    void sprintDust(float xd, float zd);
    void onEffectAdded(MobEffectInstance& e);
    void onEffectUpdated(MobEffectInstance& e);
    void onEffectRemoved(MobEffectInstance& e);

    bool prevSneakBtn = false;

    virtual void move(float xa, float ya, float za);

    void checkInTile(float px, float py, float pz);

    int autoJumpTime = 0;

    using Player::push;
    virtual void push(float, float, float) {}

    float getFieldOfViewModifier();

    float fovMod = 1.0f, fovModO = 1.0f;

    int   sprintTriggerTime = 0;
    bool  sprintTriggerRegisteredReturn = false;
    bool  stickLetGo = false;

    void stickFrame(unsigned char lx, unsigned char ly, unsigned char rx, unsigned char ry, float ticks);
    float lastInputYa = 0.0f;

    static const int SPRINT_DURATION = 20 * 30;
    int   sprintTime = 0;
    virtual void setSprinting(bool value);

    virtual void die(const DamageSource& source);

    virtual void doWaterSplashEffect();
};

#include "world/level/level.h"
inline LocalPlayer* Level::nearestPlayer(float x, float y, float z) const {
    LocalPlayer* best = players[0];
    if (playerCount < 2) return best;
    float bestD = 3.4028235e38f;
    for (int i = 0; i < playerCount; i++) {
        const float dx = players[i]->x - x, dy = players[i]->y - y, dz = players[i]->z - z;
        const float d = dx * dx + dy * dy + dz * dz;
        if (d < bestD) { bestD = d; best = players[i]; }
    }
    return best;
}

#endif
