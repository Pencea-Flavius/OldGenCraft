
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

#endif
