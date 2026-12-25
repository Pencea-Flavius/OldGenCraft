
#ifndef MCPSP_CLIENT_FIREBALL_RENDERER_H
#define MCPSP_CLIENT_FIREBALL_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class FireballRenderer : public EntityRenderer {
public:
    explicit FireballRenderer(float scale) : scale(scale) {}
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
    virtual void renderFlame(Entity* entity, float x, float y, float z, float a);
private:
    float scale;
};

#endif
