
#include "render/render_manager.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/level/tile/entity/enchantment_table_entity.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "platform/dcache.h"
#include "util/mth.h"
#include <cmath>

enum { LEFT_LID, RIGHT_LID, SEAM, LEFT_PAGES, RIGHT_PAGES, FLIP_PAGE1, FLIP_PAGE2, BOOK_PARTS,
       GUI_LEFT_PAGES = BOOK_PARTS, GUI_RIGHT_PAGES, ALL_PARTS };
static MobVertex s_part[ALL_PARTS][36];
static bool s_built = false;
static Texture s_tex;
static int s_texState = 0;

static void dropFace(MobVertex* box, int face) {
    for (int i = 1; i < 6; i++) box[face * 6 + i] = box[face * 6];
}

static void build() {
    if (s_built) return;
    mobBuildBox(s_part[LEFT_LID],   -6, -5, 0, 0, 5, 0,   0, 0, 6, 10, 0, false, 0, 64, 32);
    mobBuildBox(s_part[RIGHT_LID],   0, -5, 0, 6, 5, 0,  16, 0, 6, 10, 0, false, 0, 64, 32);
    mobBuildBox(s_part[SEAM],       -1, -5, 0, 1, 5, 0,  12, 0, 2, 10, 0, false, 0, 64, 32);

    const float E = 0.25f, EG = 0.01f;
    mobBuildBox(s_part[GUI_LEFT_PAGES],  0, -4, -1 + EG, 5, 4, EG,  0, 10, 5, 8, 1, false, 0, 64, 32);
    dropFace(s_part[GUI_LEFT_PAGES], 4);
    mobBuildBox(s_part[GUI_RIGHT_PAGES], 0, -4, -EG, 5, 4, 1 - EG, 12, 10, 5, 8, 1, false, 0, 64, 32);
    dropFace(s_part[GUI_RIGHT_PAGES], 5);
    mobBuildBox(s_part[LEFT_PAGES],  0, -4, -1 + E, 5, 4, E,  0, 10, 5, 8, 1, false, 0, 64, 32);
    dropFace(s_part[LEFT_PAGES], 4);
    mobBuildBox(s_part[RIGHT_PAGES], 0, -4, -E, 5, 4, 1 - E, 12, 10, 5, 8, 1, false, 0, 64, 32);
    dropFace(s_part[RIGHT_PAGES], 5);
    mobBuildBox(s_part[FLIP_PAGE1],  0, -4, 0, 5, 4, 0,  24, 10, 5, 8, 0, false, 0, 64, 32);
    mobBuildBox(s_part[FLIP_PAGE2],  0, -4, 0, 5, 4, 0,  24, 10, 5, 8, 0, false, 0, 64, 32);
    dcacheFlush(s_part, sizeof(s_part));
    s_built = true;
}

static bool s_lit = true;
static void drawPart(int p, float px, float py, float pz, float yRot, unsigned int col) {
    g_renderer.MatrixPush();
    RenderVec3 t = { px, py, pz };
    g_renderer.MatrixTranslateV(&t);
    if (yRot != 0) g_renderer.MatrixRotateY(yRot);
    if (s_lit) {
        mobDrawPartLit(s_part[p], col);
    } else {
        g_renderer.StateSetColour(col);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, s_part[p], MOB_FMT);
    }
    g_renderer.MatrixPop();
}

void bookModelRender(float tt, float ff1, float ff2, float o, unsigned int col, bool mirrored) {
    if (s_texState == 0) s_texState = textureLoad16("data/images/item/book.png", &s_tex, TEX_FMT_5551) ? 1 : -1;
    if (s_texState < 0) return;
    build();
    const float PI = Mth::PI;

    float openness = (sinf(tt * 0.02f) * 0.10f + 1.25f) * o;
    const float pagesX = sinf(openness);
    const float S = 1.0f / 16.0f;
    RenderVec3 sc = { S, S, S };
    g_renderer.MatrixScaleV(&sc);
    textureBind(&s_tex);

    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetFrontFaceCCW(true);
    s_lit = !mirrored;
    g_renderer.StateSetAlphaTestEnable(true);
    drawPart(LEFT_LID,    0, 0, -1, PI + openness, col);
    drawPart(RIGHT_LID,   0, 0,  1, -openness, col);
    drawPart(SEAM,        0, 0,  0, PI / 2, col);
    drawPart(mirrored ? GUI_LEFT_PAGES : LEFT_PAGES,   pagesX, 0, 0, +openness, col);
    drawPart(mirrored ? GUI_RIGHT_PAGES : RIGHT_PAGES, pagesX, 0, 0, -openness, col);
    drawPart(FLIP_PAGE1,  pagesX, 0, 0, +openness - openness * 2 * ff1, col);
    drawPart(FLIP_PAGE2,  pagesX, 0, 0, +openness - openness * 2 * ff2, col);
    g_renderer.StateSetColour(0xFFFFFFFFu);
}

void renderEnchantTable(EnchantmentTableEntity* table, float a) {
    const float PI = Mth::PI;
    const unsigned int col = tileEntityLightColor(table->level, table->x, table->y, table->z);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 t = { table->x + 0.5f - g_relBaseX, table->y + 12 / 16.0f - g_relBaseY,
                         table->z + 0.5f - g_relBaseZ };
    g_renderer.MatrixTranslateV(&t);
    float tt = table->time + a;
    RenderVec3 bob = { 0, 0.1f + sinf(tt * 0.1f) * 0.01f, 0 };
    g_renderer.MatrixTranslateV(&bob);
    float orot = table->rot - table->oRot;
    while (orot >= PI) orot -= PI * 2;
    while (orot < -PI) orot += PI * 2;
    float yRot = table->oRot + orot * a;
    g_renderer.MatrixRotateY(-yRot);
    g_renderer.MatrixRotateZ(80 * PI / 180);
    float ff1 = table->oFlip + (table->flip - table->oFlip) * a + 0.25f;
    float ff2 = table->oFlip + (table->flip - table->oFlip) * a + 0.75f;
    ff1 = (ff1 - floorf(ff1)) * 1.6f - 0.3f;
    ff2 = (ff2 - floorf(ff2)) * 1.6f - 0.3f;
    if (ff1 < 0) ff1 = 0;
    if (ff2 < 0) ff2 = 0;
    if (ff1 > 1) ff1 = 1;
    if (ff2 > 1) ff2 = 1;
    float o = table->oOpen + (table->open - table->oOpen) * a;
    bookModelRender(tt, ff1, ff2, o, col, false);
    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.MatrixPop();
}
