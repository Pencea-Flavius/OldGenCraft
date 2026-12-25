
#pragma once

#if defined(__psp__)
#define PLATFORM_PSP 1
#elif !defined(PLATFORM_PC) && !defined(PLATFORM_PS2) && !defined(PLATFORM_WII) && !defined(PLATFORM_3DS)
#define PLATFORM_PC 1
#endif

#if defined(PLATFORM_PS2) || defined(PLATFORM_WII)
#define PLATFORM_TV 1
#endif

#if defined(PLATFORM_TV) || defined(PLATFORM_ANDROID)
#define PLATFORM_ASKS_NAME 1
#endif
