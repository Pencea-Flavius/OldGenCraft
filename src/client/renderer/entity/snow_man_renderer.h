#ifndef MCPSP_CLIENT_ENTITY_SNOW_MAN_RENDERER_H
#define MCPSP_CLIENT_ENTITY_SNOW_MAN_RENDERER_H
#include "client/renderer/entity/entity_renderer.h"

class SnowManRenderer : public EntityRenderer {
public:
    SnowManRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
#endif
