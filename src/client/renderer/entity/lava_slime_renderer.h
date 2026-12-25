
#ifndef MCPSP_CLIENT_ENTITY_LAVA_SLIME_RENDERER_H
#define MCPSP_CLIENT_ENTITY_LAVA_SLIME_RENDERER_H
#include "client/renderer/entity/entity_renderer.h"
class LavaSlimeRenderer : public EntityRenderer {
public:
    LavaSlimeRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
#endif
