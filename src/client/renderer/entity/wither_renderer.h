
#ifndef MCPSP_CLIENT_ENTITY_WITHER_RENDERER_H
#define MCPSP_CLIENT_ENTITY_WITHER_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class WitherRenderer : public EntityRenderer {
public:
    WitherRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

class WitherSkullRenderer : public EntityRenderer {
public:
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

#endif
