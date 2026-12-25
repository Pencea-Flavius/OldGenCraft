
#ifndef MCPSP_WORLD_ENTITY_EXPERIENCE_H
#define MCPSP_WORLD_ENTITY_EXPERIENCE_H

static inline int xpNeededForNextLevel(int level) {
    if (level >= 30) return 17 + 15 * 3 + (level - 30) * 7;
    if (level >= 15) return 17 + (level - 15) * 3;
    return 17;
}

static inline void xpAdd(int& level, float& progress, int& total, int i) {
    int max = 0x7fffffff - total;
    if (i > max) i = max;
    progress += (float)i / xpNeededForNextLevel(level);
    total += i;
    while (progress >= 1) {
        progress = (progress - 1) * xpNeededForNextLevel(level);
        level++;
        progress /= xpNeededForNextLevel(level);
    }
}

static const int XP_ORB_STEPS[10] = { 2477, 1237, 617, 307, 149, 73, 37, 17, 7, 3 };
static inline int xpOrbValue(int maxValue) {
    for (int i = 0; i < 10; ++i) if (maxValue >= XP_ORB_STEPS[i]) return XP_ORB_STEPS[i];
    return 1;
}
static inline int xpOrbIcon(int value) {
    for (int i = 0; i < 10; ++i) if (value >= XP_ORB_STEPS[i]) return 10 - i;
    return 0;
}

#endif
