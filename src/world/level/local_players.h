
#pragma once
#include "platform/platform.h"

#if defined(PLATFORM_PC) || defined(PLATFORM_PS2) || defined(PLATFORM_WII) || defined(PLATFORM_GC) || defined(PLATFORM_XBOX) || defined(PLATFORM_PSP) || defined(PLATFORM_3DS)
#define MAX_LOCAL_PLAYERS 2
#else
#define MAX_LOCAL_PLAYERS 1
#endif

#if MAX_LOCAL_PLAYERS > 1 && !defined(PLATFORM_ANDROID) && !defined(PLATFORM_PSP) && !defined(PLATFORM_3DS)
#define SPLIT_SCREEN 1
#else
#define SPLIT_SCREEN 0
#endif

#if defined(PLATFORM_ANDROID)
#define NET_GUESTS 3
#elif defined(PLATFORM_PC)
#define NET_GUESTS 7
#else
#define NET_GUESTS (MAX_LOCAL_PLAYERS - 1)
#endif
#define MAX_PLAYERS (1 + NET_GUESTS)
#if defined(PLATFORM_ANDROID)
int netGuestsHere();
#else
static inline constexpr int netGuestsHere() { return NET_GUESTS; }
#endif

#if MAX_LOCAL_PLAYERS > 1
#include <type_traits>
#include <utility>
class LceContainerScreen;
bool containerScreenOpen(const LceContainerScreen* s);
struct PlayerStateBase {
    PlayerStateBase* next;
    static PlayerStateBase* first;
    PlayerStateBase() : next(first) { first = this; }
    virtual void look() {}
    virtual void swap() = 0;
    virtual void forget() = 0;
};

void playerBytesSwap(void* a, void* b, unsigned n);

template <class T, bool BIG = (sizeof(T) > 64)> struct PlayerState : PlayerStateBase {
    T& cur; T other, fresh;
    explicit PlayerState(T& v) : cur(v), other(v), fresh(v) {}
    void swap() override { playerBytesSwap(&cur, &other, sizeof(cur)); }
    void forget() override { other = fresh; }
};

template <class T> struct PlayerState<T, true> : PlayerStateBase {
    struct Box { T v; };
    T& cur; Box* other;
    bool here = true, away = true;
    explicit PlayerState(T& v) : cur(v), other(0) {}
    void look() override {
        if constexpr (std::is_base_of<LceContainerScreen, T>::value) here = containerScreenOpen(&cur);
    }
    void swap() override {
        if constexpr (std::is_base_of<LceContainerScreen, T>::value) {
            if (!other && !here) return;
            if (!other) {
                other = new Box(reinterpret_cast<Box&>(cur));
                other->v.forgetCarried();
                away = false;
            }
            if (!here && !away) return;
            away = here;
        }
        if (!other) other = new Box(reinterpret_cast<Box&>(cur));
        playerBytesSwap(&cur, &other->v, sizeof(T));
    }
    void forget() override { delete other; other = 0; }
};
template <class T, unsigned N> struct PlayerState<T[N], false> : PlayerStateBase {
    T (&cur)[N]; T other[N], fresh[N];
    explicit PlayerState(T (&v)[N]) : cur(v) { for (unsigned i = 0; i < N; i++) other[i] = fresh[i] = v[i]; }
    void swap() override { playerBytesSwap(&cur, &other, sizeof(cur)); }
    void forget() override { for (unsigned i = 0; i < N; i++) other[i] = fresh[i]; }
};
template <class T> struct PlayerText : PlayerStateBase {
    T& cur; T other;
    explicit PlayerText(T& v) : cur(v) {}
    void swap() override { std::swap(cur, other); }
    void forget() override { other = T(); }
};
int currentPlayerSlot();
#define PLAYER_STATE_TEXT(v) static PlayerText<decltype(v)> v##_theirs(v);
#define PLAYER_STATE_AS(name, v) static PlayerState<decltype(v)> name##_theirs(v);
#else
inline int currentPlayerSlot() { return 0; }
#define PLAYER_STATE_AS(name, v)
#define PLAYER_STATE_TEXT(v)
#endif
#define PLAYER_STATE(v) PLAYER_STATE_AS(v, v)
