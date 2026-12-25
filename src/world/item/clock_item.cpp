#include "world/item/clock_item.h"
#include "world/item/dial_math.h"
#include "world/level/world.h"
#include "world/level/level.h"
#include "world/level/dimension.h"

int ClockItem::getAnimationFrameFor(const Player* ) const {

    static Dial::Spin spin;

    extern int g_cloudTicks;
    if (!dimIsNatural()) return spin.frame(g_cloudTicks, 1.0, Dial::CLOCK_FRAMES);
    return Dial::clockFrame(worldTimeOfDay(g_level.w ? g_level.w->dayTime : 0, 1.0f));
}
