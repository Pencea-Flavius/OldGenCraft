
#include "platform/boot.h"
#include "platform/pc/pc_window.h"
#include <SDL2/SDL.h>
#include <cstdio>
#include <cstdlib>

static SDL_Window* s_window = 0;
static void (*s_onExit)() = 0;

SDL_Window* pcWindow() { return s_window; }

void platformBoot() {
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        exit(1);
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    s_window = SDL_CreateWindow("Minecraft PlayStation Portable Edition", SDL_WINDOWPOS_CENTERED,
                                SDL_WINDOWPOS_CENTERED, 960, 544, SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE);
    if (!s_window || !SDL_GL_CreateContext(s_window)) {
        fprintf(stderr, "SDL window/GL: %s\n", SDL_GetError());
        exit(1);
    }
    SDL_GL_SetSwapInterval(1);
    SDL_StopTextInput();
}

void platformSetupCallbacks(void (*onExit)(), void (*)(), void (*)()) { s_onExit = onExit; }

void platformDetect(int*, int*) {}

void platformKeepAwake() {
    for (SDL_Event e; SDL_PollEvent(&e);) {
        if (pcKeyboardEvent(e)) continue;
        if (e.type == SDL_QUIT && s_onExit) s_onExit();
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F11 && !e.key.repeat) {
            const bool full = SDL_GetWindowFlags(s_window) & SDL_WINDOW_FULLSCREEN_DESKTOP;
            SDL_SetWindowFullscreen(s_window, full ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP);
        }
        pcInputEvent(e);
    }
}

bool platformStorageReady(const char*) { return true; }

void platformExit() {
    SDL_Quit();
    exit(0);
}
