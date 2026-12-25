
#ifndef MCPSP_WORLD_ENTITY_NPC_VILLAGER_H
#define MCPSP_WORLD_ENTITY_NPC_VILLAGER_H

#include "world/entity/agable_mob.h"
#include "world/entity/ai/village/village.h"
#include <map>
#include <string>

class Player;
class MerchantRecipe;
class MerchantRecipeList;
class Random;

class Villager : public AgableMob {
public:
    static const int PROFESSION_FARMER = 0;
    static const int PROFESSION_LIBRARIAN = 1;
    static const int PROFESSION_PRIEST = 2;
    static const int PROFESSION_SMITH = 3;
    static const int PROFESSION_BUTCHER = 4;
    static const int PROFESSION_MAX = 5;

    explicit Villager(Level* level, int profession = 0);
    virtual ~Villager();

    virtual bool useNewAi() { return true; }
    virtual int  getEntityTypeId() const;
    virtual bool playerInteract();
    virtual int  getMaxHealth() { return 20; }
    virtual void addAdditonalSaveData(CompoundTag* tag);
    virtual void readAdditionalSaveData(CompoundTag* tag);
    virtual bool removeWhenFarAway() { return false; }
    virtual const char* getAmbientSound() { return isTrading() ? "mob.villager.haggle" : "mob.villager.idle"; }
    virtual const char* getHurtSound()    { return "mob.villager.hit"; }
    virtual const char* getDeathSound()   { return "mob.villager.death"; }

    void setProfession(int p) { profession = p; }
    int  getProfession() const { return profession; }
    bool isInLove() const { return inLove; }
    void setInLove(bool v) { inLove = v; }
    void setChasing(bool v) { chasing = v; }
    bool isChasing() const { return chasing; }
    virtual void setLastHurtByMob(Mob* mob);
    virtual void die(const DamageSource& source);
    virtual void thunderHit();

    void    setTradingPlayer(Player* player);
    Player* getTradingPlayer() const;
    bool    isTrading() const { return getTradingPlayer() != 0; }
    void    notifyTrade(MerchantRecipe* activeRecipe);
    void    notifyTradeUpdated(const ItemInstance* item);
    MerchantRecipeList* getOffers(Player* forPlayer);

    virtual void finalizeMobSpawn();
    void setRewardPlayersInVillage() { rewardPlayersOnFirstVillage = true; }
    virtual AgableMob* getBreedOffspring(AgableMob* partner);

    int  getDisplayName() const;

    enum { PARTICLE_HEART, PARTICLE_ANGRY, PARTICLE_HAPPY };
    void addParticlesAroundSelf(int particle);

    static int getTradeInValue(int itemId, Random* random);
    static int getPurchaseCost(int itemId, Random* random);

protected:
    virtual void serverAiMobStep();

private:
    float getRecipeChance(float baseChance) const;
    void  addOffers(int addCount);
    static void addItemForTradeIn(MerchantRecipeList* list, int itemId, Random* random, float likelyHood);
    static void addItemForPurchase(MerchantRecipeList* list, int itemId, Random* random, float likelyHood);

    int  profession;
    int  villageUpdateInterval = 0;
    bool inLove = false;
    bool chasing = false;
    std::weak_ptr<Village> village;
    int  tradingPlayerId = 0;
    MerchantRecipeList* offers = 0;
    int  updateMerchantTimer = 0;
    bool addRecipeOnUpdate = false;
    int  riches = 0;
    std::string lastPlayerTradeName;
    bool rewardPlayersOnFirstVillage = false;
    float baseRecipeChanceMod = 0.0f;
};

#endif
