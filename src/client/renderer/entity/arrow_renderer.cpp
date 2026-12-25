
#include "render/render_manager.h"
#include "client/renderer/entity/arrow_renderer.h"
#include "world/entity/arrow.h"
#include "gpu/texture.h"
#include "platform/path.h"
#include "util/mth.h"
#include "world/level/world.h"
#include <cmath>

struct AVert { float u, v; unsigned int color; float x, y, z; };

static Texture s_tex;
static bool s_loaded = false;
static bool s_ok = false;

static void ensureTex() {
    if (s_loaded) return;
    s_loaded = true;
    s_ok = textureLoad16(assetPath("data/images/item/arrows.png"), &s_tex, TEX_FMT_5551)
        || textureLoad16("data/images/item/arrows.png", &s_tex, TEX_FMT_5551);
}

static inline int quad(AVert* m, int n, unsigned int col,
                       float ax,float ay,float az,float au,float av,
                       float bx,float by,float bz,float bu,float bv,
                       float cx,float cy,float cz,float cu,float cv,
                       float dx,float dy,float dz,float du,float dv) {
    m[n++] = (AVert){au,av,col,ax,ay,az};
    m[n++] = (AVert){bu,bv,col,bx,by,bz};
    m[n++] = (AVert){cu,cv,col,cx,cy,cz};
    m[n++] = (AVert){au,av,col,ax,ay,az};
    m[n++] = (AVert){cu,cv,col,cx,cy,cz};
    m[n++] = (AVert){du,dv,col,dx,dy,dz};
    return n;
}

static void drawMesh(AVert* m, int n) {

    void* v = g_renderer.FrameCopy(m, n * sizeof(AVert));
    if (!v) return;
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, n, v, Renderer::VERTEX_TYPE_PCT);
}

void ArrowRenderer::render(Entity* entity, float x, float y, float z, float , float a) {
    ensureTex();
    if (!s_ok) return;

    Arrow* arrow = (Arrow*)entity;

    extern World g_world;
    unsigned int col = lightColorAt(&g_world, Mth::floor(arrow->x), Mth::floor(arrow->y), Mth::floor(arrow->z), 0.35f);

    const float DEG = Mth::PI / 180.0f;
    float yawI   = arrow->yRotO + (arrow->yRot - arrow->yRotO) * a;
    float pitchI = arrow->xRotO + (arrow->xRot - arrow->xRotO) * a;

    float u0 = 0.0f, u1 = 16 / 32.0f, v0 = 0.0f, v1 = 5 / 32.0f;
    float u02 = 0.0f, u12 = 5 / 32.0f, v02 = 5 / 32.0f, v12 = 10 / 32.0f;
    const float ss = 0.9f / 16.0f;

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);
    g_renderer.MatrixRotateY((yawI - 90.0f) * DEG);
    g_renderer.MatrixRotateZ(pitchI * DEG);

    float shake = arrow->shakeTime - a;
    if (shake > 0) {
        float pw = -sinf(shake * 3.0f) * shake;
        g_renderer.MatrixRotateZ(pw * DEG);
    }

    g_renderer.MatrixRotateX(45.0f * DEG);
    RenderVec3 sc = { ss, ss, ss };
    g_renderer.MatrixScaleV(&sc);
    RenderVec3 t2 = { -4, 0, 0 };
    g_renderer.MatrixTranslateV(&t2);

    g_renderer.StateSetFaceCull(false);
    textureBind(&s_tex);

    static AVert fletch[6];
    int fn = quad(fletch, 0, col,
        -7,-2,-2, u02,v02,
        -7,-2,+2, u12,v02,
        -7,+2,+2, u12,v12,
        -7,+2,-2, u02,v12);
    drawMesh(fletch, fn);

    static AVert shaft[6];
    int sn = quad(shaft, 0, col,
        -8,-2,0, u0,v0,
        +8,-2,0, u1,v0,
        +8,+2,0, u1,v1,
        -8,+2,0, u0,v1);
    for (int i = 0; i < 4; i++) {
        g_renderer.MatrixRotateX(90.0f * DEG);
        drawMesh(shaft, sn);
    }

    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}
