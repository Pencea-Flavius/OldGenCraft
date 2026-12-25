
#pragma once
#include <atomic>
#include <cstdint>
typedef uint8_t Uint8; typedef uint32_t Uint32;
typedef int SDL_Keycode;
enum { SDL_INIT_AUDIO = 1, AUDIO_S16SYS = 1 };
enum { SDL_QUIT = 1, SDL_KEYDOWN, SDL_KEYUP, SDL_TEXTINPUT, SDL_MOUSEBUTTONDOWN };
enum { SDLK_RETURN = 1, SDLK_KP_ENTER, SDLK_ESCAPE, SDLK_UP, SDLK_DOWN, SDLK_LEFT, SDLK_RIGHT, SDLK_PAGEUP,
       SDLK_PAGEDOWN, SDLK_BACKSPACE, SDLK_DELETE, SDLK_HOME, SDLK_END };
union SDL_Event {
    struct { Uint32 type; int x, y; } button;
    int type;
    struct { int type; char text[256]; } text;
    struct { int type; struct { SDL_Keycode sym; } keysym; } key;
};

enum { SDL_SCANCODE_LSHIFT, SDL_SCANCODE_I, SDL_SCANCODE_J, SDL_SCANCODE_K, SDL_SCANCODE_L, SDL_SCANCODE_U, SDL_SCANCODE_O };
static inline const Uint8* SDL_GetKeyboardState(int*) { static const Uint8 none[8] = { 0 }; return none; }
Uint32 SDL_GetTicks();
void SDL_StartTextInput();
void SDL_StopTextInput();
static inline int SDL_InitSubSystem(int) { return 0; }
static inline const char* SDL_GetError() { return ""; }

typedef Uint32 SDL_AudioDeviceID;
struct SDL_AudioSpec { int freq, format, channels, samples; void (*callback)(void*, Uint8*, int); };
SDL_AudioDeviceID SDL_OpenAudioDevice(const char*, int, const SDL_AudioSpec* want, SDL_AudioSpec*, int);
void SDL_PauseAudioDevice(SDL_AudioDeviceID, int);
void SDL_LockAudioDevice(SDL_AudioDeviceID);
void SDL_UnlockAudioDevice(SDL_AudioDeviceID);
void SDL_CloseAudioDevice(SDL_AudioDeviceID);

struct SDL_atomic_t { std::atomic<int> v; };
static inline int SDL_AtomicGet(SDL_atomic_t* a) { return a->v; }
static inline void SDL_AtomicSet(SDL_atomic_t* a, int v) { a->v = v; }
struct SDL_Thread;
SDL_Thread* SDL_CreateThread(int (*fn)(void*), const char*, void*);
void SDL_WaitThread(SDL_Thread*, int*);
void SDL_Delay(Uint32 ms);
