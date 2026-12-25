
#pragma once
#include <pspgu.h>
#include <pspgum.h>
#include "gpu/gu.h"

static_assert(Renderer::MATRIX_MODE_PROJECTION == GU_PROJECTION && Renderer::MATRIX_MODE_VIEW == GU_VIEW &&
              Renderer::MATRIX_MODE_MODEL == GU_MODEL, "matrix modes are the GU ones");
static_assert(Renderer::PRIMITIVE_TYPE_LINE_LIST == GU_LINES && Renderer::PRIMITIVE_TYPE_LINE_STRIP == GU_LINE_STRIP &&
              Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST == GU_TRIANGLES &&
              Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP == GU_TRIANGLE_STRIP &&
              Renderer::PRIMITIVE_TYPE_TRIANGLE_FAN == GU_TRIANGLE_FAN &&
              Renderer::PRIMITIVE_TYPE_SPRITES == GU_SPRITES, "primitives are the GU ones");
static_assert(Renderer::VERTEX_TYPE_P == (GU_VERTEX_32BITF | GU_TRANSFORM_3D) &&
              Renderer::VERTEX_TYPE_PC == (GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D) &&
              Renderer::VERTEX_TYPE_PT == (GU_TEXTURE_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D) &&
              Renderer::VERTEX_TYPE_PCT == (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_3D) &&
              Renderer::VERTEX_TYPE_PCTN ==
                  (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_NORMAL_8BIT | GU_VERTEX_32BITF | GU_TRANSFORM_3D) &&
              Renderer::VERTEX_TYPE_CHUNK == (GU_TEXTURE_16BIT | GU_COLOR_5650 | GU_NORMAL_8BIT | GU_VERTEX_16BIT | GU_TRANSFORM_3D) &&
              Renderer::VERTEX_TYPE_NEAR_PATCH == (GU_TEXTURE_16BIT | GU_COLOR_8888 | GU_NORMAL_8BIT | GU_VERTEX_32BITF | GU_TRANSFORM_3D) &&
              Renderer::VERTEX_TYPE_PC_2D == (GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D) &&
              Renderer::VERTEX_TYPE_PCT_2D == (GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D),
              "vertex types are the GU flags");

static_assert(Renderer::BLEND_SRC_ALPHA == GU_SRC_ALPHA && Renderer::BLEND_ONE_MINUS_SRC_ALPHA == GU_ONE_MINUS_SRC_ALPHA &&
              Renderer::BLEND_DST_ALPHA == GU_DST_ALPHA && Renderer::BLEND_ONE_MINUS_DST_ALPHA == GU_ONE_MINUS_DST_ALPHA &&
              Renderer::BLEND_FIX == GU_FIX, "blend factors are the GU ones");
static_assert(Renderer::BLEND_OTHER_COLOUR == GU_SRC_COLOR && Renderer::BLEND_ONE_MINUS_OTHER_COLOUR == GU_ONE_MINUS_SRC_COLOR,
              "the 0/1 colour factors");
static_assert(Renderer::TEXFILTER_NEAREST == GU_NEAREST && Renderer::TEXFILTER_LINEAR == GU_LINEAR &&
              Renderer::TEXFILTER_NEAREST_MIPMAP_NEAREST == GU_NEAREST_MIPMAP_NEAREST &&
              Renderer::TEXFILTER_LINEAR_MIPMAP_NEAREST == GU_LINEAR_MIPMAP_NEAREST &&
              Renderer::TEXFILTER_NEAREST_MIPMAP_LINEAR == GU_NEAREST_MIPMAP_LINEAR &&
              Renderer::TEXFILTER_LINEAR_MIPMAP_LINEAR == GU_LINEAR_MIPMAP_LINEAR, "texture filters are the GU ones");
static_assert(Renderer::TEXPROJ_POSITION == GU_POSITION && Renderer::TEXPROJ_UV == GU_UV, "projection sources are the GU ones");
static_assert(Renderer::CMP_NEVER == GU_NEVER && Renderer::CMP_ALWAYS == GU_ALWAYS && Renderer::CMP_EQUAL == GU_EQUAL &&
              Renderer::CMP_NOTEQUAL == GU_NOTEQUAL && Renderer::CMP_LESS == GU_LESS && Renderer::CMP_LEQUAL == GU_LEQUAL &&
              Renderer::CMP_GREATER == GU_GREATER && Renderer::CMP_GEQUAL == GU_GEQUAL, "compares are the GU ones");
static_assert(Renderer::CLEAR_COLOUR == GU_COLOR_BUFFER_BIT && Renderer::CLEAR_STENCIL == GU_STENCIL_BUFFER_BIT &&
              Renderer::CLEAR_DEPTH == GU_DEPTH_BUFFER_BIT, "clear flags are the GU ones");
static_assert(Renderer::TEXFUNC_MODULATE == GU_TFX_MODULATE && Renderer::TEXFUNC_DECAL == GU_TFX_DECAL &&
              Renderer::TEXFUNC_BLEND == GU_TFX_BLEND && Renderer::TEXFUNC_REPLACE == GU_TFX_REPLACE &&
              Renderer::TEXFUNC_ADD == GU_TFX_ADD, "texture functions are the GU ones");

static_assert(Renderer::SCREEN_WIDTH == GU_SCR_WIDTH && Renderer::SCREEN_HEIGHT == GU_SCR_HEIGHT, "the PSP screen");
static_assert((int)Renderer::PHASE_FRAME_START == (int)GU_PHASE_FRAME_START && (int)Renderer::PHASE_TERRAIN == (int)GU_PHASE_TERRAIN &&
              (int)Renderer::PHASE_WATER == (int)GU_PHASE_WATER && (int)Renderer::PHASE_ENTITY == (int)GU_PHASE_ENTITY &&
              (int)Renderer::PHASE_2D == (int)GU_PHASE_2D && (int)Renderer::PHASE_PHOTO == (int)GU_PHASE_PHOTO, "gu.cpp's checkpoints");

inline void Renderer::Initialise() { guInit(); }
inline void Renderer::Terminate() { guTerm(); }
inline bool Renderer::StartFrame(unsigned int clearAbgr) { return guStartFrame(clearAbgr); }
inline void Renderer::EndFrame() { guEndFrame(); }
inline void Renderer::FinishFrame() { guFinishFrame(); }
inline void Renderer::ListSync() { guListSync(); }
inline void Renderer::DeferFree(void* p) { guDeferFree(p); }
inline int  Renderer::FrameSteps() { return guFrameSteps(); }
inline void Renderer::SetupPerspective(float fovDeg, float zNear, float zFar) { guPerspective(fovDeg, zNear, zFar); }
inline void Renderer::SetupOrtho2D() { guOrtho(); }
inline void Renderer::DebugCheckState(eFramePhase phase) { guGlobalsCheck(phase); }
inline unsigned int Renderer::DebugCanaryBroken() { return g_canaryBroken; }
inline void Renderer::SuspendForDialog() { guSuspendForDialog(); }
inline void Renderer::ResumeFromDialog() { guResumeFromDialog(); }
inline void Renderer::ResumeFromSleep() { guResumeFromSleep(); }
inline void Renderer::DialogBegin(unsigned int clearAbgr) { guDialogBegin(clearAbgr); }
inline void Renderer::DialogEnd() { guDialogEnd(); }
inline void Renderer::DialogPresent() { guDialogPresent(); }
inline void Renderer::WaitDrawBufferHidden() { guWaitDrawBufferHidden(); }
inline bool Renderer::ScreenshotPng(const char* path, int shrink, int outW, int outH) { return guSavePhotoPng(path, shrink, outW, outH); }

inline void Renderer::MatrixMode(eMatrixMode mode) { sceGumMatrixMode(mode); }
inline void Renderer::MatrixSetIdentity() { sceGumLoadIdentity(); }
inline void Renderer::MatrixPush() { sceGumPushMatrix(); }
inline void Renderer::MatrixPop() { sceGumPopMatrix(); }
inline void Renderer::MatrixTranslate(float x, float y, float z) { ScePspFVector3 v = { x, y, z }; sceGumTranslate(&v); }
static_assert(sizeof(RenderVec3) == sizeof(ScePspFVector3) && sizeof(RenderMatrix) == sizeof(ScePspFMatrix4) &&
              alignof(RenderMatrix) == alignof(ScePspFMatrix4), "the GU's own vector/matrix shapes");
inline void Renderer::MatrixTranslateV(const RenderVec3* v) { sceGumTranslate((const ScePspFVector3*)v); }
inline void Renderer::MatrixScaleV(const RenderVec3* v) { sceGumScale((const ScePspFVector3*)v); }
inline void Renderer::MatrixScale(float x, float y, float z) { ScePspFVector3 v = { x, y, z }; sceGumScale(&v); }
inline void Renderer::MatrixRotateX(float rad) { sceGumRotateX(rad); }
inline void Renderer::MatrixRotateY(float rad) { sceGumRotateY(rad); }
inline void Renderer::MatrixRotateZ(float rad) { sceGumRotateZ(rad); }

inline void Renderer::MatrixPerspective(float fovy, float aspect, float n, float f) { sceGumPerspective(fovy, aspect, n, f); }
inline void Renderer::MatrixLookAt(float ex, float ey, float ez, float cx, float cy, float cz, float ux, float uy, float uz) {
    ScePspFVector3 eye = { ex, ey, ez }, ctr = { cx, cy, cz }, up = { ux, uy, uz };
    sceGumLookAt(&eye, &ctr, &up);
}
inline void Renderer::MatrixLookAtV(const RenderVec3* eye, const RenderVec3* ctr, const RenderVec3* up) {
    sceGumLookAt((ScePspFVector3*)eye, (ScePspFVector3*)ctr, (ScePspFVector3*)up);
}
inline void Renderer::MatrixGet(float* m16) { sceGumStoreMatrix((ScePspFMatrix4*)m16); }
inline void Renderer::MatrixMult(const float* m16) { sceGumMultMatrix((const ScePspFMatrix4*)m16); }
inline void Renderer::MatrixLoad(const float* m16) { sceGumLoadMatrix((const ScePspFMatrix4*)m16); }
inline void Renderer::MatrixOrthogonal(float l, float r, float b, float t, float n, float f) { sceGumOrtho(l, r, b, t, n, f); }

inline void Renderer::StateSetColour(unsigned int abgr) { sceGuColor(abgr); }
inline void Renderer::StateSetFaceCull(bool enable) { if (enable) sceGuEnable(GU_CULL_FACE); else sceGuDisable(GU_CULL_FACE); }
inline void Renderer::StateSetTextureEnable(bool enable) { if (enable) sceGuEnable(GU_TEXTURE_2D); else sceGuDisable(GU_TEXTURE_2D); }

inline void Renderer::StateSetFrontFaceCCW(bool ccw) { sceGuFrontFace(ccw ? GU_CCW : GU_CW); }
inline void Renderer::StateSetBlendEnable(bool enable) { if (enable) sceGuEnable(GU_BLEND); else sceGuDisable(GU_BLEND); }
inline void Renderer::StateSetBlendFunc(eBlendFactor src, eBlendFactor dst, unsigned int fixSrc, unsigned int fixDst) {
    sceGuBlendFunc(GU_ADD, src, dst, fixSrc, fixDst);
}
inline void Renderer::StateSetAlphaTestEnable(bool enable) { if (enable) sceGuEnable(GU_ALPHA_TEST); else sceGuDisable(GU_ALPHA_TEST); }
inline void Renderer::StateSetAlphaFunc(eCompare func, int ref, int mask) { sceGuAlphaFunc(func, ref, mask); }
inline void Renderer::StateSetDepthTestEnable(bool enable) { if (enable) sceGuEnable(GU_DEPTH_TEST); else sceGuDisable(GU_DEPTH_TEST); }

inline void Renderer::StateSetDepthWrite(bool enable) { sceGuDepthMask(enable ? GU_FALSE : GU_TRUE); }
inline void Renderer::StateSetDepthFunc(eCompare func) { sceGuDepthFunc(func); }
inline void Renderer::StateSetTextureOffset(float u, float v) { sceGuTexOffset(u, v); }
inline void Renderer::StateSetTextureMatrix(const float* m16) { sceGuSetMatrix(GU_TEXTURE, (const ScePspFMatrix4*)m16); }
inline void Renderer::StateSetTextureEnvColour(unsigned int abgr) { sceGuTexEnvColor(abgr); }
inline void Renderer::StateSetScissor(int x, int y, int w, int h) { sceGuScissor(x, y, w, h); }
inline void Renderer::StateSetClearDepth(unsigned int depth) { sceGuClearDepth(depth); }
inline void Renderer::Clear(int flags) { sceGuClear(flags); }
inline void Renderer::StateSetTextureLodSlope(float slope, float bias) { sceGuTexSlope(slope); sceGuTexLevelMode(GU_TEXTURE_SLOPE, bias); }
inline void Renderer::StateSetFogEnable(bool enable) { if (enable) sceGuEnable(GU_FOG); else sceGuDisable(GU_FOG); }
inline void Renderer::StateSetFog(float n, float f, unsigned int abgr) { sceGuFog(n, f, abgr); }
inline void Renderer::StateSetLightingEnable(bool enable) { if (enable) sceGuEnable(GU_LIGHTING); else sceGuDisable(GU_LIGHTING); }
inline void Renderer::StateSetLightEnable(int light, bool enable) { if (enable) sceGuEnable(GU_LIGHT0 + light); else sceGuDisable(GU_LIGHT0 + light); }
inline void Renderer::StateSetLightDirection(int light, const RenderVec3* dir) {
    sceGuLight(light, GU_DIRECTIONAL, GU_DIFFUSE, (const ScePspFVector3*)dir);
}
inline void Renderer::StateSetLightColour(int light, unsigned int abgr) { sceGuLightColor(light, GU_DIFFUSE, abgr); }
inline void Renderer::StateSetLightAmbientColour(unsigned int abgr) { sceGuAmbient(abgr); }
inline void Renderer::StateSetLightMaterialFromVertex() {
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);
    sceGuModelColor(0, 0xFFFFFFFFu, 0xFFFFFFFFu, 0);
}
inline void Renderer::StateSetDepthBias(int offset) { sceGuDepthOffset(offset); }
inline void Renderer::StateSetTextureWrap(bool clamp) { const int m = clamp ? GU_CLAMP : GU_REPEAT; sceGuTexWrap(m, m); }
inline void Renderer::StateSetTextureFunc(eTexFunc func, bool useTextureAlpha) {
    sceGuTexFunc(func, useTextureAlpha ? GU_TCC_RGBA : GU_TCC_RGB);
}

inline void Renderer::DrawVertices(ePrimitiveType prim, int count, const void* data, eVertexType vType) {
    sceGumDrawArray(prim, vType, count, 0, data);
}

inline void Renderer::DrawVerticesNoKick(ePrimitiveType prim, int count, const void* data, eVertexType vType) {
    sceGumUpdateMatrix();
    const unsigned int a = (unsigned int)data;
    sceGuSendCommandi(18, vType & 0xffffff);
    sceGuSendCommandi(16, (a >> 8) & 0xf0000);
    sceGuSendCommandi(1, a & 0xffffff);
    sceGuSendCommandi(4, ((prim << 16) | count) & 0xffffff);
}
inline void Renderer::DrawVerticesScreen(ePrimitiveType prim, int count, const void* data, eVertexType vType) {
    sceGuDrawArray(prim, vType, count, 0, data);
}
inline bool Renderer::StateGetBlendEnable() { return sceGuGetStatus(GU_BLEND) != 0; }

inline void Renderer::TextureSetFormat(int fmt, int mipLevels, bool swizzled) { sceGuTexMode(fmt, mipLevels, 0, swizzled ? 1 : 0); }
inline void Renderer::TextureSetLevel(int level, int w, int h, int stride, const void* px) { sceGuTexImage(level, w, h, stride, px); }
inline void Renderer::TextureFlush() { sceGuTexFlush(); }
inline void Renderer::TextureSetPalette(const unsigned int* abgr, int entries) {
    sceGuClutMode(GU_PSM_8888, 0, 0xff, 0);
    sceGuClutLoad(entries / 8, abgr);
}
inline void Renderer::StateSetTextureFilter(eTexFilter min, eTexFilter mag) { sceGuTexFilter(min, mag); }
inline void Renderer::StateSetTextureLodAuto(float bias) { sceGuTexLevelMode(GU_TEXTURE_AUTO, bias); }
inline void Renderer::StateSetTextureLodConst(float lod) { sceGuTexLevelMode(GU_TEXTURE_CONST, lod); }
inline void Renderer::StateSetTextureScale(float u, float v) { sceGuTexScale(u, v); }
inline void Renderer::StateSetTextureProjection(eTexProjection src) {
    if (src == TEXPROJ_NONE) { sceGuTexMapMode(GU_TEXTURE_COORDS, 0, 0); return; }
    sceGuTexMapMode(GU_TEXTURE_MATRIX, 0, 0);
    sceGuTexProjMapMode(src);
}
inline void* Renderer::TextureMemAlloc(unsigned int bytes) { return guVramAllocTexture(bytes); }
inline void Renderer::TextureMemFree(void* p) { guVramFreeTexture(p); }
inline void Renderer::TextureForget(const void*) {}

inline void* Renderer::FrameCopy(const void* src, int bytes) { return guFrameCopy(src, bytes); }
inline void* Renderer::FrameAlloc(int bytes) { return guFrameAlloc(bytes); }
inline void* Renderer::FrameAllocPriority(int bytes) { return guFrameAllocPriority(bytes); }
inline void* Renderer::ListAlloc(int bytes) { return sceGuGetMemory(bytes); }
inline unsigned int Renderer::FrameId() { return guFrameId(); }
inline void Renderer::UiSpare(int* x, int* y) { *x = 0; *y = 0; }
inline void Renderer::UiShift(int, int) {}
inline void Renderer::UiFill(bool) {}
