#ifndef MCPSP_WORLD_LEVEL_LEVELGEN_MONSTER_ROOM_FEATURE_H
#define MCPSP_WORLD_LEVEL_LEVELGEN_MONSTER_ROOM_FEATURE_H

#include "world/item/item_instance.h"

struct World;
namespace gen { class Random; }

bool monsterRoomFeature(World* w, gen::Random& random, int x, int y, int z);

ItemInstance monsterRoomRandomItem(gen::Random& random);
const char*  monsterRoomRandomEntityId(gen::Random& random);

#endif
