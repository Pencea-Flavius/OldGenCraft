
#ifndef MCPSP_CLIENT_RENDER_H
#define MCPSP_CLIENT_RENDER_H

#include "client/gui/screens/menu.h"

#define SKY_COLOR 0xFFFFD8C0u

extern unsigned int g_clearColorNow;
extern unsigned int g_skyColorNow;

extern float g_camX, g_camY, g_camZ;
extern float g_worldFov;

extern float g_camYawNow, g_camPitchNow;

extern float g_nearZPlane;

void gameRender(MenuState& s);

bool gameProgressScreenUp();
void gameSettleBegin(int to, int from);
bool gameSettling();
bool gameSettleOverlay(MenuState& s);

void worldFogBlack(bool black);

#endif
