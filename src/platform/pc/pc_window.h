
#pragma once
struct SDL_Window;
SDL_Window* pcWindow();

union SDL_Event;
bool pcKeyboardEvent(const SDL_Event& e);

void pcInputEvent(const SDL_Event& e);
