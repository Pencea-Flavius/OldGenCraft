
#ifndef MCPSP_CLIENT_BOAT_RENDERER_H
#define MCPSP_CLIENT_BOAT_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class BoatRenderer : public EntityRenderer {
public:

    BoatRenderer() { shadowRadius = 0.5f; }
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

#endif
