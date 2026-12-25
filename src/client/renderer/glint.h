
#ifndef MCPSP_CLIENT_RENDERER_GLINT_H
#define MCPSP_CLIENT_RENDERER_GLINT_H

struct ChunkVertex;

struct Texture;

void glintGuiBegin();
void glintGuiCapture(const Texture* atlas, int sx, int sy);
void glintGuiEnd(float x, float y, float w, float h);

void glintDraw3D(const ChunkVertex* v, int n, float ou, float ov);

void glintDrawModel(const void* verts, int n, float time);

#endif
