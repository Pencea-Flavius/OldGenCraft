
#ifndef MCPSP_CLIENT_EXPERIENCE_ORB_RENDERER_H
#define MCPSP_CLIENT_EXPERIENCE_ORB_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class ExperienceOrbRenderer : public EntityRenderer {
public:
    ExperienceOrbRenderer() { shadowRadius = 0.15f; shadowStrength = 0.75f; }
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

#endif
