
#pragma once

struct MenuState;
struct World;
class LocalPlayer;
class Player;
class Entity;
class Container;
struct DamageSource;

enum { NET_PORT = 19140, NET_FIND_PORT = 19141, NET_TOLD_PORT = 19142 };

inline bool g_netHost = false;
inline bool g_netClient = false;
inline bool g_netWanted = false;

void netHostOpen(int port);
bool netJoinAddress(const char* text);
inline bool g_netLocal = false;
void netFind(bool on);
int  netFound();
const char* netFoundName(int i);
void netJoinFound(int i);
const char* netJoinSays();
bool netJoining();
void netJoinForget();
void netPump(MenuState& s);
void netTick();
void netGuestTick();
void netFilterSave(MenuState& s);
void netWorldClosed();
void netEntityTick(Entity* e);
bool netUse(Entity* e, bool attack);
bool netHurtGuest(Player* p, const DamageSource& src, int dmg);
void netBurnGuest(Entity* e, int seconds);
void netMovedGuest(LocalPlayer* p);
bool netGuestFull(LocalPlayer* p);
void netSound(float x, float y, float z, const char* name, float volume, float pitch);
bool netUseHere(Entity* e);
void netTraded(class Villager* v, int offer);
void netPull(Entity* e, float x, float y, float z);
void netHopped(const LocalPlayer* who);
int  netDimension();
void netOpened(Container* c);
bool netSaveWait();

enum { NET_AWARD, NET_AWARD_WOLF, NET_AWARD_KILL };
bool netAward(Entity* who, int what, int a = 0, int bits = 0, float x = 0, float y = 0, float z = 0);
void netAwake();
void netCrit(Entity* e, bool magic);
void netBroke(int x, int y, int z, int id, int data);
class ItemEntity;
void netTook(ItemEntity* e, LocalPlayer* p);
void netFx(int kind, float x, float y, float z, float a, float b, float c, int d);
class MobEffectInstance;
bool netEffect(class Mob* m, const MobEffectInstance& e);
bool netHeal(class Mob* m, int amount);
void netBolt(int x, int y, int z);
void netTileChanged(int x, int y, int z);
enum { NET_BODIES = 8 };
inline int  g_netBodyDrawn = 0;
inline bool g_netQuiet = false;
void netBlockWritten(int x, int y, int z);
LocalPlayer* netBody(int i);
const char* netBodyName(int i);
int  netBodyOf(const LocalPlayer* p);
const char* netNameOf(const LocalPlayer* p);
int  netRadius();
int  netWorldType();
int  netGameType();
int  netOptions();
int  netDifficulty();
int  netRules();
void netKick(const LocalPlayer* p);
bool netLoad(World* w);

int  netChunkFetch(int cx, int cz, unsigned char* out, int cap);
void netFetchAbort(bool on);
