
#ifndef MCPSP_CLIENT_ACHIEVEMENTS_H
#define MCPSP_CLIENT_ACHIEVEMENTS_H
#include "client/achievements_data.h"

struct MenuState;
struct Texture;
class Mob;
class Entity;
class Container;
class ItemFrame;

void achievementAward(int id);
void achievementAwardTo(Entity* who, int id);
bool achievementUnlocked(int id);
int  achievementUnlockedCount();

bool achievementsCanRecord();

void achievementsOptionGet(char* out, int outSize);
void achievementsOptionSet(const char* value);

void achievementsOnCrafted(int itemId);
void achievementsOnSmelted(int itemId, int data, int fuel);
void achievementsOnPickup(int itemId, int data);
void achievementsOnKill(int type, bool enemy, bool byArrow, float x, float z);
void achievementsOnKilled(Mob* victim, Entity* killer, Entity* direct);
void achievementsOnTamedWolf();
void achievementsOnFoodEaten(int itemId, int data, int hunger);
void achievementsOnPlaced(int itemId);
void achievementsOnEmeralds(int n);
void achievementsOnDyed(int itemId);
void achievementsOnContainerClosed(Container* c);
void achievementsOnFramedMap(ItemFrame* frame);

void achievementsTick();
void achievementsAddPlayTicks(unsigned int n);

const Texture* achievementsArtAcquire();
void achievementsArtRelease();
const Texture* achievementsArt();

void achievementsDrawIcon(const AchievementInfo& a, float x, float y);

void achievementsNine(float sx, float sy, float corner, float x, float y, float w, float h);

void achievementsToastDraw(MenuState& s);

#endif
