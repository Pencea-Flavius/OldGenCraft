
#ifndef MCPSP_LEVELGEN_GEN_RANDOM_H
#define MCPSP_LEVELGEN_GEN_RANDOM_H

#include <cmath>

namespace gen {

class Random {
public:
    Random() : seed(0) { setSeed(0); }
    explicit Random(long long s) { setSeed(s); }

    void setSeed(long long s) {
        seed = (s ^ 0x5DEECE66DLL) & ((1LL << 48) - 1);
        haveNextNextGaussian = false;
    }

    int nextInt() { return next(32); }

    int nextInt(int n) {
        if ((n & -n) == n) return (int)(((long long)next(31) * n) >> 31);
        int bits, val;
        do {
            bits = next(31);
            val = bits % n;
        } while (bits - val + (n - 1) < 0);
        return val;
    }

    void skip(int n) {
        unsigned long long m = 0x5DEECE66DULL, a = 0xBULL, M = 1, A = 0;
        for (; n; n >>= 1) {
            if (n & 1) { M *= m; A = A * m + a; }
            a *= m + 1;
            m *= m;
        }
        seed = (long long)((M * (unsigned long long)seed + A) & ((1ULL << 48) - 1));
    }

    long long nextLong() { return ((long long)next(32) << 32) + next(32); }
    bool nextBoolean() { return next(1) != 0; }
    float nextFloat() { return next(24) / ((float)(1 << 24)); }

    float nextDouble() {
        return (float)(((long long)next(26) << 27) + next(27)) * (1.0f / 9007199254740992.0f);
    }

    double nextDoubleExact() {
        return (double)(((long long)next(26) << 27) + next(27)) / 9007199254740992.0;
    }

    float nextGaussian() {
        if (haveNextNextGaussian) { haveNextNextGaussian = false; return nextNextGaussian; }
        float v1, v2, s;
        do {
            v1 = 2 * nextDouble() - 1;
            v2 = 2 * nextDouble() - 1;
            s = v1 * v1 + v2 * v2;
        } while (s >= 1 || s == 0);
        float multiplier = sqrtf(-2 * logf(s) / s);
        nextNextGaussian = v2 * multiplier;
        haveNextNextGaussian = true;
        return v1 * multiplier;
    }

private:
    long long seed;
    bool haveNextNextGaussian = false;
    float nextNextGaussian = 0;

    int next(int bits) {
        seed = (long long)(((unsigned long long)seed * 0x5DEECE66DULL + 0xBULL) & ((1ULL << 48) - 1));
        return (int)(seed >> (48 - bits));
    }
};

}

#endif
