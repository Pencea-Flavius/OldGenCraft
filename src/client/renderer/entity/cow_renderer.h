#ifndef MCPSP_CLIENT_ENTITY_COW_RENDERER_H
#define MCPSP_CLIENT_ENTITY_COW_RENDERER_H
#include "client/renderer/entity/entity_renderer.h"
#include "gpu/texture.h"

class CowRenderer : public EntityRenderer {
public:
    CowRenderer(const char* texPath = "data/images/mob/cow.png", bool mushrooms = false);
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
private:
    const char* texPath;
    bool        mushrooms;
    Texture     tex;
    bool        haveTex;
};
#endif
