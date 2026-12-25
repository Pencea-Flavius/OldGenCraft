
#pragma once
#include <cstring>

template <class T> inline void leFix(T& v) {
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__
    unsigned char* p = (unsigned char*)&v;
    for (size_t i = 0; i < sizeof(T) / 2; i++) {
        const unsigned char t = p[i];
        p[i] = p[sizeof(T) - 1 - i];
        p[sizeof(T) - 1 - i] = t;
    }
#else
    (void)v;
#endif
}

template <class T> inline void putLE(void* dst, T v) { leFix(v); memcpy(dst, &v, sizeof(T)); }
template <class T> inline void getLE(T& v, const void* src) { memcpy(&v, src, sizeof(T)); leFix(v); }

inline unsigned int leTexel(unsigned int v) { leFix(v); return v; }
