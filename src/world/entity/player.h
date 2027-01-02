
#ifndef MCPSP_WORLD_ENTITY_PLAYER_H
#define MCPSP_WORLD_ENTITY_PLAYER_H

#include "world/level/game_options.h"
#include "world/entity/mob.h"
#include "world/food/food_data.h"
#include "world/item/item_instance.h"

class PlayerEnderChestContainer;

class Inventory;
class FishingHook;

class Player : public Mob {
public:
    Player(Level* level);
    virtual ~Player();

    virtual float getHeadHeight() { return 0.12f; }

    int   changingDimensionDelay = 20;
    bool  isInsidePortal = false;
    float portalTime = 0, oPortalTime = 0;
    void handleInsidePortal() {
        if (changingDimensionDelay > 0) { changingDimensionDelay = 10; return; }
        isInsidePortal = true;
    }

    virtual void changeDimension(int dim) { (void)dim; }

    void drop(ItemInstance* item);
    void drop(ItemInstance* item, bool randomly);

    struct Blow { bool crit, sprint; int more; };
    Blow blow();
    void attack(Entity* target, const Blow* told = 0);

    long long getXuid() const        { return 1; }

    const char* getName() const;
    int       getPlayerIndex() const { return 0; }
    bool      canShowOnMaps() const  { return true; }

    Inventory* inventory;

    PlayerEnderChestContainer* enderChestInventory;
    PlayerEnderChestContainer* getEnderChestInventory() { return enderChestInventory; }

    bool seenCredits = false;

    enum EPlayerGamePrivileges {
        ePlayerGamePrivilege_CannotMine = 0,
        ePlayerGamePrivilege_CannotBuild,
        ePlayerGamePrivilege_CannotAttackMobs,
        ePlayerGamePrivilege_CannotAttackPlayers,
        ePlayerGamePrivilege_Op,
        ePlayerGamePrivilege_CanFly,
        ePlayerGamePrivilege_ClassicHunger,
        ePlayerGamePrivilege_Invisible,
        ePlayerGamePrivilege_Invulnerable,
        ePlayerGamePrivilege_CreativeMode,
        ePlayerGamePrivilege_CannotAttackAnimals,
        ePlayerGamePrivilege_CanUseDoorsAndSwitches,
        ePlayerGamePrivilege_CanUseContainers,
        ePlayerGamePrivilege_CanToggleInvisible,
        ePlayerGamePrivilege_CanToggleFly,
        ePlayerGamePrivilege_CanToggleClassicHunger,
        ePlayerGamePrivilege_CanTeleport,
        ePlayerGamePrivilege_MAX = 32,
        ePlayerGamePrivilege_All = 33,
        ePlayerGamePrivilege_HOST,
    };
    unsigned int m_uiGamePrivileges = 0;
    static unsigned int getPlayerGamePrivilege(unsigned int privs, int privilege);
    static void setPlayerGamePrivilege(unsigned int& privs, int privilege, unsigned int value);
    static void enableAllPlayerPrivileges(unsigned int& privs, bool enable);
    unsigned int getPlayerGamePrivilege(int privilege) const { return getPlayerGamePrivilege(m_uiGamePrivileges, privilege); }
    void setPlayerGamePrivilege(int privilege, unsigned int value) { setPlayerGamePrivilege(m_uiGamePrivileges, privilege, value); }

    bool isAllowedToUse(const class Tile* tile) const;
    bool isAllowedToUse(const ItemInstance* item) const;
    bool isAllowedToInteract(Entity* target) const;
    bool isAllowedToMine() const;
    bool isAllowedToBuild() const;
    bool isAllowedToAttackPlayers() const;
    bool isAllowedToAttackAnimals() const;
    bool isAllowedToHurtEntity(Entity* target) const;
    bool isAllowedToFly() const;
    bool isAllowedToIgnoreExhaustion() const;
    bool hasInvisiblePrivilege() const;
    bool hasInvulnerablePrivilege() const;
    virtual bool canCreateParticles() const { return !hasInvisiblePrivilege(); }

    FoodData foodData;
    FoodData* getFoodData() { return &foodData; }

    void causeFoodExhaustion(float amount);

    bool canEat(bool magicalItem);

    virtual void actuallyHurt(const DamageSource& source, int dmg);

    virtual int decreaseAirSupply(int currentSupply);

    bool  canDestroy(int tileId);
    float getDestroySpeed(int tileId);

    bool  isUnderWater();

    virtual void jumpFromGround();

    void checkMovementStatistiscs(float dx, float dy, float dz);

    bool isSprinting() const { return sprinting; }
    virtual void setSprinting(bool value) { sprinting = value; }
    bool sprinting = false;

    FishingHook* fishing;

    static const int NUM_ARMOR = 4;
    ItemInstance armor[NUM_ARMOR];

    ItemInstance* getArmor(int slot);
    virtual int getEquipmentSlots(ItemInstance** out);
    virtual ItemInstance* getCarriedItem();
    void setArmor(int slot, const ItemInstance* item);
    virtual int getArmorValue();
    void hurtArmor(int dmg);

    float bob, oBob, tilt, oTilt;

    float xCloak, yCloak, zCloak, xCloakO, yCloakO, zCloakO;

    float xBob, yBob, xBobO, yBobO;

    ItemInstance item;
    int useItemDuration;

    bool isUsingItem() const        { return !item.isNull(); }

    bool isBlocking() const;
    ItemInstance* getUseItem()      { return &item; }
    int  getUseItemDuration() const { return useItemDuration; }

    int  getTicksUsingItem() const;
    void startUsingItem(const ItemInstance& used, int duration);
    void stopUsingItem();
    void releaseUsingItem();
    void completeUsingItem();

    void spawnEatParticles(const ItemInstance* used, int count);

    virtual bool isPlayer() { return true; }

    virtual float getRidingHeight() { return heightOffset - 0.5f; }

    virtual float getBaseSpeed() { return 0.1f; }
    virtual int  getEntityTypeId() const;
    virtual int  getMaxHealth() { return 20; }

    int score;
    int getScore() const { return score; }
    virtual void awardKillScore(Entity* victim, int amount) { score += amount; }

    int   experienceLevel, totalExperience;
    float experienceProgress;
    int   takeXpDelay;
    void increaseXp(int i);
    void withdrawExperienceLevels(int amount);
    int  getXpNeededForNextLevel() const;
    void levelUp() { experienceLevel++; }
    int  lastLevelUpTick = 0;

    virtual int  getExperienceReward() {
        if (gameRule(RULE_KEEP_INVENTORY)) return 0;
        return experienceLevel * 7 > 100 ? 100 : experienceLevel * 7;
    }
    virtual bool isAlwaysExperienceDropper() { return true; }

    enum { BED_OK = 0, BED_NOT_POSSIBLE_HERE = 1, BED_NOT_POSSIBLE_NOW = 2,
           BED_TOO_FAR_AWAY = 3, BED_OTHER_PROBLEM = 4, BED_NOT_SAFE = 5 };
    static const int SLEEP_DURATION = 100;
    bool  sleeping;
    short sleepCounter;
    int   bedX, bedY, bedZ;

    int   respawnX, respawnY, respawnZ;
    bool hasRespawnPosition() const { return respawnY >= 0; }
    void setRespawnPosition(int x, int y, int z) { respawnX = x; respawnY = y; respawnZ = z; }

    void nightPasses();
    bool isSleeping() const { return sleeping; }
    bool isSleepingLongEnough() const { return sleeping && sleepCounter >= SLEEP_DURATION; }
    int  startSleepInBed(int x, int y, int z);
    void stopSleepInBed(bool forcefulWakeUp, bool saveRespawnPoint);
    void sleepTick();
    bool checkBed();

    virtual bool hurt(const DamageSource& source, int dmg);
    void directAllTameWolvesOnTarget(Mob* target, bool skipSitting);

    virtual void causeFallDamage(float dist);

    virtual void travel(float xs, float yf);
    void travelInner(float xs, float yf);

protected:
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
};

struct World;
extern const int BED_HEAD_OFF[4][2];
bool bedFindStandUpPosition(World* w, int x, int y, int z, int dir, int* ox, int* oy, int* oz);

#endif
