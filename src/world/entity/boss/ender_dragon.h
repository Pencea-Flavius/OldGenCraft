
#ifndef MCPSP_WORLD_ENTITY_BOSS_ENDER_DRAGON_H
#define MCPSP_WORLD_ENTITY_BOSS_ENDER_DRAGON_H

#include "world/entity/boss/boss_mob.h"
#include "world/level/pathfinder/node.h"
#include "world/level/pathfinder/path.h"
#include "world/level/pathfinder/binary_heap.h"
#include "world/phys/aabb.h"
#include <vector>

class EnderDragon : public BossMob {
public:
    explicit EnderDragon(Level* level);

    enum EEnderdragonAction {
        e_EnderdragonAction_HoldingPattern,
        e_EnderdragonAction_StrafePlayer,
        e_EnderdragonAction_LandingApproach,
        e_EnderdragonAction_Landing,
        e_EnderdragonAction_Takeoff,
        e_EnderdragonAction_Sitting_Flaming,
        e_EnderdragonAction_Sitting_Scanning,
        e_EnderdragonAction_Sitting_Attacking,
    };

    static const int CRYSTAL_COUNT = 8;
    static const int FLAME_TICKS = 60;
    static const int FLAME_RANGE = 10;
    static const int ATTACK_TICKS = 20 * 2;
    static const int SITTING_ATTACK_Y_VIEW_RANGE = 10;
    static const int SITTING_ATTACK_VIEW_RANGE = FLAME_RANGE * 2;
    static const int SITTING_ATTACK_RANGE = FLAME_RANGE * 2;
    static const int SITTING_POST_ATTACK_IDLE_TICKS = 40;
    static const int SITTING_SCANNING_IDLE_TICKS = 100;
    static const int SITTING_FLAME_ATTACKS_COUNT = 4;
    static const float SITTING_ALLOWED_DAMAGE_PERCENTAGE;
    static int podiumX();
    static const int PODIUM_Z_POS = 0;

    virtual int  getEntityTypeId() const;
    virtual void aiStep();
    virtual bool hurt(BossMobPart* part, const DamageSource& source, int damage);
    using BossMob::hurt;
    virtual void tickDeath();
    virtual void checkDespawn() {}
    virtual bool isPickable() { return false; }
    virtual const char* getHurtSound() { return "mob.enderdragon.hit"; }
    virtual const std::vector<Entity*>* getSubEntities() { return &subEntities; }
    virtual bool isLevelGlobal() { return true; }
    virtual bool shouldRenderAtSqrDistance(float) { return true; }
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);

    void handleCrystalDestroyed(const DamageSource& source);

    void getLatencyPos(float result[3], int step, float a);
    void mirrorStep() {
        oFlapTime = flapTime;
        flapTime += 0.05f;
        if (posPointer < 0) for (int i = 0; i < positionsLength; i++) { positions[i][0] = yRot; positions[i][1] = y; }
        posPointer = (posPointer + 1) % positionsLength;
        positions[posPointer][0] = yRot;
        positions[posPointer][1] = y;
    }
    float getTilt(float a);
    double getHeadYOffset(float a);
    double getHeadYRotDiff(float a);
    double getHeadPartYOffset(int partIndex, const float bodyPos[3], const float partPos[3]);
    double getHeadPartYRotDiff(int partIndex, const float bodyPos[3], const float partPos[3]);
    void getHeadLookVector(float a, float out[3]);
    EEnderdragonAction getSynchedAction() const { return action; }

    Entity* getNearestCrystal() const;

    float oFlapTime, flapTime;
    int dragonDeathTime;

    BossMobPart head, neck, body, tail1, tail2, tail3, wing1, wing2;

private:
    static const int positionsLength = 64;
    double xTarget, yTarget, zTarget;
    double positions[positionsLength][3];
    int posPointer;
    std::vector<Entity*> subEntities;
    bool newTarget;
    bool inWall;

    int m_fireballCharge;
    float m_holdingPatternAngle;
    bool m_holdingPatternClockwise;
    int m_actionTicks;
    int m_sittingDamageReceived;
    int m_remainingCrystalsCount;
    int m_flameAttacks;
    int m_iGrowlTimer;
    double m_headYRot;
    AABB m_acidArea;

    Node m_nodes[24];
    bool m_nodesBuilt;
    int m_nodeAdjacency[24];
    BinaryHeap openSet;
    Path m_currentPath;
    bool m_hasPath;

    EEnderdragonAction action;
    int attackTargetId;
    int nearestCrystalId;

    Entity* attackTarget() const;
    Entity* nearestPlayer(float x, float y, float z, float maxDist, float maxYDist = -1) const;
    void entitiesIn(const AABB& box, std::vector<Entity*>& out);
    void viewVector(float out[3]);

    bool setSynchedAction(EEnderdragonAction a, bool force = false);
    void checkCrystals();
    void knockBack(const std::vector<Entity*>& entities);
    void hurtEntities(const std::vector<Entity*>& entities);
    void findNewTarget();
    float rotWrap(double d);
    bool checkWalls(const AABB& bb);
    void spawnExitPortal(int x, int z);
    int  findClosestNode(double tX, double tY, double tZ);
    int  findClosestNode();
    bool findPath(int startIndex, int endIndex, Node* finalNode = 0);
    void reconstructPath(Node* from, Node* to);
    void strafeAttackTarget();
    void navigateToNextPathNode();
    bool sitting() const {
        return action == e_EnderdragonAction_Sitting_Flaming || action == e_EnderdragonAction_Sitting_Scanning ||
               action == e_EnderdragonAction_Sitting_Attacking;
    }
};

void enderDragonDeathSound(float x, float y, float z);

#endif
