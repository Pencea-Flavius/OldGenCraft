
#ifndef MCPSP_CLIENT_PLAYER_H
#define MCPSP_CLIENT_PLAYER_H

#include "client/gui/screens/menu.h"
#include "platform/input.h"

class LocalPlayer;
#if MAX_LOCAL_PLAYERS > 1
bool playerCanJoin(bool net = false);
void playerJoinSay(bool joined);
void playerJoinCancel();
void playerJoin();
void playerLeave();
LocalPlayer* playerGuestSeat(const float* at);
void playerGuestUnseat(LocalPlayer* p);
extern bool g_leaveRequested;
#endif
void gameUpdate(MenuState& s, unsigned int pressed, const InputPad& pad);

void playerSpawnAt(float eyeY);

void playerSpawnEnsure();

#define HOTBAR_SLOTS 9
#include "world/item/item.h"
#include "world/inventory/inventory.h"

extern bool g_invOpen;
extern bool g_creativeOpen;

extern bool g_paused;
extern bool g_gameInfoOpen;
extern int  g_pauseSel;
extern int  g_thirdPerson;
extern bool g_optionsOpen;
extern bool g_quitConfirm;
extern int  g_quitConfirmSel;

extern bool g_saveRequested;
extern bool g_saveIsAuto;

extern bool g_quitAfterSave;

enum { DIM_NO_HOP = 2 };
bool playerCrossing(const LocalPlayer* p);
extern int  g_dimHopTarget;
extern int  g_dimHopFrom;
extern int  g_dimHopTo;
extern bool g_dimHopEntry;
extern bool g_dimHopExact;
extern bool g_dimHopRespawn;
void playerRequestDimensionChange(int target);
void playerHopTo(int dim, const float at[5]);
void dimensionHopTeardown();
void dimensionHopArrive();
class LocalPlayer;
LocalPlayer* dimHopper();

void playerRespawn();

void playerRespawnPlace();

void playerChangeDimension(int dim);
void playerWinGameDone();

void releaseWorldAndPlayer();
void quitToMenuNoSave(MenuState& s);

#endif
