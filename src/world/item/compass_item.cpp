#include "world/item/compass_item.h"
#include "world/item/dial_math.h"
#include "world/entity/player.h"
#include "world/level/level.h"
#include "world/level/dimension.h"

int CompassItem::getAnimationFrameFor(const Player* p) const {

    static Dial::Spin spin;
    extern int g_cloudTicks;
    if (!dimIsNatural()) return spin.frame(g_cloudTicks, 2.0 * M_PI, Dial::COMPASS_FRAMES);
    if (!p) return 0;
    return Dial::compassFrame((float)g_level.spawnX, (float)g_level.spawnZ,
                              p->x, p->z, p->yRot);
}
