
#pragma once

#ifndef SLEEP_TRACE
#define SLEEP_TRACE 0
#endif

#if SLEEP_TRACE
#define SLEEP_TRACE_FRAMES 60
void sleepTrace(const char* fmt, ...);
void sleepTraceWake();
void sleepTraceFrame(bool inWorldPlaying);
bool sleepTraceWindow();
#else
static inline void sleepTrace(const char*, ...) {}
static inline void sleepTraceWake() {}
static inline void sleepTraceFrame(bool) {}
static inline bool sleepTraceWindow() { return false; }
#endif
