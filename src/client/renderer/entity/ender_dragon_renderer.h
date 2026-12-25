
#ifndef MCPSP_CLIENT_ENDER_DRAGON_RENDERER_H
#define MCPSP_CLIENT_ENDER_DRAGON_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class EnderDragonRenderer : public EntityRenderer {
public:
    EnderDragonRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

void enderDragonRendererFree();

#endif
