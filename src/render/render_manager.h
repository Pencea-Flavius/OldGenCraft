
#pragma once
#include "world/level/local_players.h"
#include "platform/platform.h"

struct alignas(16) RenderMatrix { float m[16]; };

struct RenderVec3 { float x, y, z; };

class Renderer {
public:

    enum { SCREEN_WIDTH = 480, SCREEN_HEIGHT = 272 };

    enum eFramePhase {
        PHASE_FRAME_START = 1, PHASE_TERRAIN, PHASE_WATER, PHASE_ENTITY, PHASE_2D, PHASE_PHOTO,
    };

    void Initialise();
    void Terminate();
    bool StartFrame(unsigned int clearAbgr);
    void EndFrame();
    void FinishFrame();
    void ListSync();
    void DeferFree(void* p);
    int  FrameSteps();
    void SetupPerspective(float fovDeg, float zNear, float zFar);
    void SetupOrtho2D();
    void DebugCheckState(eFramePhase phase);
    unsigned int DebugCanaryBroken();

    void SuspendForDialog();
    void ResumeFromDialog();
    void ResumeFromSleep();
    void DialogBegin(unsigned int clearAbgr);
    void DialogEnd();
    void DialogPresent();
    void WaitDrawBufferHidden();
    bool ScreenshotPng(const char* path, int shrink, int outW = 0, int outH = 0);

    enum eMatrixMode {
        MATRIX_MODE_PROJECTION = 0,
        MATRIX_MODE_VIEW       = 1,
        MATRIX_MODE_MODEL      = 2,
    };
    enum ePrimitiveType {
        PRIMITIVE_TYPE_LINE_LIST      = 1,
        PRIMITIVE_TYPE_LINE_STRIP     = 2,
        PRIMITIVE_TYPE_TRIANGLE_LIST  = 3,
        PRIMITIVE_TYPE_TRIANGLE_STRIP = 4,
        PRIMITIVE_TYPE_TRIANGLE_FAN   = 5,
        PRIMITIVE_TYPE_SPRITES        = 6,
    };

    enum eVertexType {
        VERTEX_TYPE_P       = 384,
        VERTEX_TYPE_PC      = 28 | 384,
        VERTEX_TYPE_PT      = 3 | 384,
        VERTEX_TYPE_PCT     = 3 | 28 | 384,
        VERTEX_TYPE_PCTN    = 3 | 28 | 32 | 384,
        VERTEX_TYPE_PTN     = 3 | 32 | 384,

        VERTEX_TYPE_CHUNK      = 2 | 16 | 32 | 256,

        VERTEX_TYPE_NEAR_PATCH = 2 | 28 | 32 | 384,
        VERTEX_TYPE_PC_2D   = 28 | 384 | (1 << 23),
        VERTEX_TYPE_PCT_2D  = 3 | 28 | 384 | (1 << 23),
    };

    enum eBlendFactor {

        BLEND_OTHER_COLOUR           = 0,
        BLEND_ONE_MINUS_OTHER_COLOUR = 1,
        BLEND_SRC_ALPHA           = 2,
        BLEND_ONE_MINUS_SRC_ALPHA = 3,
        BLEND_DST_ALPHA           = 4,
        BLEND_ONE_MINUS_DST_ALPHA = 5,
        BLEND_FIX                 = 10,
    };
    enum eCompare {
        CMP_NEVER = 0, CMP_ALWAYS, CMP_EQUAL, CMP_NOTEQUAL,
        CMP_LESS, CMP_LEQUAL, CMP_GREATER, CMP_GEQUAL,
    };
    enum eClearFlags { CLEAR_COLOUR = 1, CLEAR_STENCIL = 2, CLEAR_DEPTH = 4 };
    enum eTexFilter {
        TEXFILTER_NEAREST = 0, TEXFILTER_LINEAR = 1,
        TEXFILTER_NEAREST_MIPMAP_NEAREST = 4, TEXFILTER_LINEAR_MIPMAP_NEAREST = 5,
        TEXFILTER_NEAREST_MIPMAP_LINEAR = 6, TEXFILTER_LINEAR_MIPMAP_LINEAR = 7,
    };

    enum eTexProjection { TEXPROJ_NONE = -1, TEXPROJ_POSITION = 0, TEXPROJ_UV = 1 };
    enum eTexFunc {
        TEXFUNC_MODULATE = 0, TEXFUNC_DECAL, TEXFUNC_BLEND, TEXFUNC_REPLACE, TEXFUNC_ADD,
    };

    void MatrixMode(eMatrixMode mode);
    void MatrixSetIdentity();
    void MatrixPush();
    void MatrixPop();
    void MatrixTranslate(float x, float y, float z);
    void MatrixScale(float x, float y, float z);

    void MatrixTranslateV(const RenderVec3* v);
    void MatrixScaleV(const RenderVec3* v);

    void MatrixRotateX(float rad);
    void MatrixRotateY(float rad);
    void MatrixRotateZ(float rad);

    void MatrixGet(float* m16);
    void MatrixMult(const float* m16);
    void MatrixLoad(const float* m16);
    void MatrixOrthogonal(float left, float right, float bottom, float top, float zNear, float zFar);
    void MatrixPerspective(float fovyDeg, float aspect, float zNear, float zFar);
    void MatrixLookAt(float ex, float ey, float ez, float cx, float cy, float cz, float ux, float uy, float uz);
    void MatrixLookAtV(const RenderVec3* eye, const RenderVec3* centre, const RenderVec3* up);

    void StateSetColour(unsigned int abgr);
    void StateSetFaceCull(bool enable);
    void StateSetTextureEnable(bool enable);
    void StateSetFrontFaceCCW(bool ccw);
    void StateSetBlendEnable(bool enable);

    void StateSetBlendFunc(eBlendFactor src, eBlendFactor dst, unsigned int fixSrc = 0, unsigned int fixDst = 0);
    void StateSetAlphaTestEnable(bool enable);
    void StateSetAlphaFunc(eCompare func, int ref, int mask = 0xff);
    void StateSetDepthTestEnable(bool enable);
    void StateSetDepthWrite(bool enable);

    void StateSetDepthFunc(eCompare func);

#if defined(PLATFORM_PC)
    static const int OVERLAY_DEPTH_BIAS = 4;
#elif defined(PLATFORM_WII) || defined(PLATFORM_XBOX)
    static const int OVERLAY_DEPTH_BIAS = 24;
#else
    static const int OVERLAY_DEPTH_BIAS = 80;
#endif
    void StateSetDepthBias(int offset);
    void StateSetTextureWrap(bool clamp);
    void StateSetTextureFunc(eTexFunc func, bool useTextureAlpha);
    void StateSetTextureLodSlope(float slope, float bias);
    void StateSetFogEnable(bool enable);
    void StateSetFog(float zNear, float zFar, unsigned int abgr);

    void StateSetLightingEnable(bool enable);
    void StateSetLightEnable(int light, bool enable);
    void StateSetLightDirection(int light, const RenderVec3* dir);
    void StateSetLightColour(int light, unsigned int abgr);
    void StateSetLightAmbientColour(unsigned int abgr);
    void StateSetLightMaterialFromVertex();
    void StateSetTextureOffset(float u, float v);
    void StateSetTextureMatrix(const float* m16);
    void StateSetTextureEnvColour(unsigned int abgr);

    void StateSetScissor(int x, int y, int w, int h);
    void StateSetClearDepth(unsigned int depth);
    void StateSetClearColour(unsigned int abgr);
    void Clear(int flags);

    void DrawVertices(ePrimitiveType prim, int count, const void* data, eVertexType vType);

    void DrawVerticesNoKick(ePrimitiveType prim, int count, const void* data, eVertexType vType);

    void DrawVerticesScreen(ePrimitiveType prim, int count, const void* data, eVertexType vType);
    bool StateGetBlendEnable();

    void TextureSetFormat(int fmt, int mipLevels, bool swizzled);
    void TextureSetLevel(int level, int w, int h, int stride, const void* pixels);
    void TextureFlush();
    void TextureSetPalette(const unsigned int* abgr, int entries);
    void StateSetTextureFilter(eTexFilter min, eTexFilter mag);
    void StateSetTextureLodAuto(float bias);
    void StateSetTextureLodConst(float lod);
    void StateSetTextureScale(float u, float v);
    void StateSetTextureProjection(eTexProjection src);

    void* TextureMemAlloc(unsigned int bytes);
    void TextureMemFree(void* p);

    void TextureForget(const void* p);

    void* FrameCopy(const void* src, int bytes);
    void* FrameAlloc(int bytes);
    void* FrameAllocPriority(int bytes);
    void* ListAlloc(int bytes);
    unsigned int FrameId();

    void UiSpare(int* x, int* y);

    static int UiEdge(int spare, int margin) { return spare > margin ? spare - margin : spare < 0 ? spare - margin / 2 : 0; }
#if SPLIT_SCREEN || defined(PLATFORM_ANDROID)

    void ViewSet(int slot, int count, bool sideBySide);
    float ViewAspect();
#else
    static void ViewSet(int, int, bool) {}
    static float ViewAspect() { return (float)SCREEN_WIDTH / (float)SCREEN_HEIGHT; }
#endif
#if defined(PLATFORM_TV)
    void UiScale(float k);
#endif
    void UiShift(int dx, int dy);

    void UiFill(bool on);
};

extern Renderer g_renderer;

#if defined(PLATFORM_PSP)
#include "render/psp/render_psp.h"
#endif
