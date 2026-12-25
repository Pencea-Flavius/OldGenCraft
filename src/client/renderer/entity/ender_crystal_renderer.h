
#ifndef MCPSP_CLIENT_ENDER_CRYSTAL_RENDERER_H
#define MCPSP_CLIENT_ENDER_CRYSTAL_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class EnderCrystalRenderer : public EntityRenderer {
public:
    EnderCrystalRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

void enderCrystalRendererFree();

void gumRotateAxis(float deg, float ax, float ay, float az);

#endif
