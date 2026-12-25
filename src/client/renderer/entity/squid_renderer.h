
#ifndef MCPSP_CLIENT_ENTITY_SQUID_RENDERER_H
#define MCPSP_CLIENT_ENTITY_SQUID_RENDERER_H
#include "client/renderer/entity/entity_renderer.h"
class SquidRenderer : public EntityRenderer {
public:
    SquidRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
#endif
