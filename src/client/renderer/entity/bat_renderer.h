
#ifndef MCPSP_CLIENT_ENTITY_BAT_RENDERER_H
#define MCPSP_CLIENT_ENTITY_BAT_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class BatRenderer : public EntityRenderer {
public:
    BatRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

#endif
