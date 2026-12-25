#ifndef MCPSP_WORLD_LEVEL_TILE_WIRE_HANDLER_H
#define MCPSP_WORLD_LEVEL_TILE_WIRE_HANDLER_H

struct World;

namespace wire {

void onWireUpdated(World* w, int x, int y, int z);
void onWireAdded(World* w, int x, int y, int z);
void onWireRemoved(World* w, int x, int y, int z);

void notifyReach(World* w, int x, int y, int z);
}

int  wireExternalPower(World* w, int x, int y, int z);
void wirePop(World* w, int x, int y, int z);

#endif
