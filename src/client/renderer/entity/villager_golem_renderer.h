#ifndef MCPSP_CLIENT_ENTITY_VILLAGER_GOLEM_RENDERER_H
#define MCPSP_CLIENT_ENTITY_VILLAGER_GOLEM_RENDERER_H
#include "client/renderer/entity/entity_renderer.h"

class VillagerGolemRenderer : public EntityRenderer {
public:
    VillagerGolemRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};
#endif
