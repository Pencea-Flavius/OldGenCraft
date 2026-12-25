
#ifndef RENDER_GX_CHUNK_FACING_H
#define RENDER_GX_CHUNK_FACING_H
struct ChunkFacing {
    unsigned short n[7];
    short at[6];
};

void renderGxFacing(const ChunkFacing* f);
#endif
