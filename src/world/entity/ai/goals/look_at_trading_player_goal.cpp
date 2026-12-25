#include "world/entity/ai/goals/look_at_trading_player_goal.h"
#include "world/entity/npc/villager.h"
#include "world/entity/player.h"

LookAtTradingPlayerGoal::LookAtTradingPlayerGoal(Villager* villager)
:   LookAtPlayerGoal((Mob*)villager, 8.0f), villager(villager) {}

bool LookAtTradingPlayerGoal::canUse() {
    if (villager->isTrading()) {
        targetId = villager->getTradingPlayer()->entityId;
        return true;
    }
    return false;
}
