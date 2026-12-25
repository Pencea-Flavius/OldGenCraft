#pragma once

#include "world/level/chunk/chunk.h"
struct Texture;

class ItemModelRenderer {
public:

    static const int AS_BLOCK = -2;
    bool build(short id, short data, int bowStage = -1, int color = -1, bool foil = false);

    bool isFlat() const { return m_flat; }

    void keepLitCopy() { m_keepLit = true; }
    int  count()  const { return m_count; }

    void draw(unsigned int brCol, bool noMip, bool priority = false,
              const float* toWorld = 0);

    bool buildShared(short id, short data, unsigned int brCol, int color = -1, bool foil = false);
    void drawShared(bool noMip);

    static void drawMesh(ChunkVertex* m, int n, unsigned int brCol,
                         const Texture* tex, bool noMip);

    static void applyFlatPreTransform();

private:

    static const int MESH_MAX = 4700;

    ChunkVertex*   m_base = 0;
    int            m_cap = 0;
    signed char*   m_axis = 0;
    int            m_axisCap = 0;
    bool           m_allAxis = false;

    ChunkVertex*   m_lit[2] = { 0, 0 };
    int            m_litCap = 0;
    int            m_litFront = -1;
    unsigned int   m_litKey[7] = {};
    unsigned int   m_buildSerial = 0, m_litSerial = 0;
    unsigned int   m_litDrawn[2] = { 0xFFFFFFFFu, 0xFFFFFFFFu };
    bool           m_keepLit = false;
    int            m_count = 0;
    bool           m_flat  = false;
    bool           m_foil  = false;
    short          m_id = -1;
    short          m_data = -1;
    int            m_bowStage = -2;
    int            m_color = -1;
    int            m_texGen = 0;
    const Texture* m_tex = 0;
    int            m_sharedSlot = -1;
    unsigned int   m_fallbackCol = 0xFFFFFFFFu;
};
