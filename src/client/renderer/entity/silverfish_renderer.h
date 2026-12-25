
#ifndef MCPSP_CLIENT_ENTITY_SILVERFISH_RENDERER_H
#define MCPSP_CLIENT_ENTITY_SILVERFISH_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"
#include "gpu/texture.h"

class SilverfishRenderer : public EntityRenderer {
public:
    SilverfishRenderer();
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);

private:
    Texture tex;
    bool    haveTex;
};

#endif
