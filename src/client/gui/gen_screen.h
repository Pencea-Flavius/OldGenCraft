#pragma once
#include "client/gui/screens/menu.h"

void drawGeneratingScreen(MenuState& s, int percent, const char* status = "Generating spawn area",
                          const char* title = "Initializing server", bool savingIcon = false);
