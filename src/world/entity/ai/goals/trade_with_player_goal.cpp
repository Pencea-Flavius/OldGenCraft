#include "world/entity/ai/goals/trade_with_player_goal.h"
#include "world/entity/npc/villager.h"
#include "world/entity/player.h"
#include "world/level/pathfinder/path_navigation.h"
#include "world/level/tile/tile_gui_hooks.h"

TradeWithPlayerGoal::TradeWithPlayerGoal(Villager* mob) : mob(mob) {
    setRequiredControlFlags(CONTROL_JUMP | CONTROL_MOVE);
}

bool TradeWithPlayerGoal::canUse() {
    if (!mob->isAlive()) return false;
    if (mob->isInWater()) return false;
    if (!mob->onGround) return false;
    if (mob->hurtMarked) return false;
    Player* trader = mob->getTradingPlayer();
    if (!trader) return false;
    if (mob->distanceToSqr(trader) > (4 * 4)) return false;
    if (guiContainerMenuOpen()) return false;
    return true;
}

void TradeWithPlayerGoal::start() { mob->getNavigation()->stop(); }
void TradeWithPlayerGoal::stop()  { mob->setTradingPlayer(0); }
