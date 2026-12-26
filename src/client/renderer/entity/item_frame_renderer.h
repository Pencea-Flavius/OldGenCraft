
#ifndef MCPSP_CLIENT_ITEM_FRAME_RENDERER_H
#define MCPSP_CLIENT_ITEM_FRAME_RENDERER_H

#include "client/renderer/entity/entity_renderer.h"

class ItemFrameRenderer : public EntityRenderer {
public:
    virtual void render(Entity* entity, float x, float y, float z, float rot, float a);
};

void itemFrameRendererFree();

#endif
