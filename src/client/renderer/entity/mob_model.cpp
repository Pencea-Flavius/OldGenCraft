#include "util/prof.h"
#include "render/render_manager.h"
#include "util/mat4.h"
#include "client/renderer/render.h"
#include "client/renderer/entity/mob_model.h"
#include "client/renderer/item_hand.h"
#include "world/entity/mob.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "client/renderer/item_model.h"
#include "world/item/item.h"
#include "gpu/texture.h"
#include "client/renderer/level/near_patch.h"
#include "client/renderer/level/near_patch_cut.h"
#include <math.h>
#include <math.h>

extern World g_world;

static const float DEG2RAD = 3.14159265f / 180.0f;

void mobBuildBox(MobVertex* out, float x0, float y0, float z0,
                 float x1, float y1, float z1, int tx, int ty, int w, int h, int d,
                 bool mirror, float grow, float texW, float texH, bool lce) {
    x0 -= grow; y0 -= grow; z0 -= grow;
    x1 += grow; y1 += grow; z1 += grow;

    const float W = texW, H = texH;

    const float insetU = lce ? 0.1f / W : 0.0f, insetV = lce ? 0.1f / H : 0.0f;
    int n = 0;
    auto addPoly = [&](float ax, float ay, float az, float bx, float by, float bz,
                       float cx, float cy, float cz, float dx, float dy, float dz,
                       float u0, float v0, float u1, float v1) {
        const float su = (u1 > u0) ? insetU : -insetU, sv = (v1 > v0) ? insetV : -insetV;
        u0 += su; u1 -= su; v0 += sv; v1 -= sv;
        if (mirror) { float t = u0; u0 = u1; u1 = t; }

        auto put = [&](float u, float v, float x, float y, float z) {
            MobVertex& o = out[n];
#if MOB_GE_LIT

            float fn[3];
            mobFaceNormal(n / 6, fn);
            o.nx = (signed char)(fn[0] * 127.0f); o.ny = (signed char)(fn[1] * 127.0f);
            o.nz = (signed char)(fn[2] * 127.0f); o.npad = 0;
#endif
            o.u = u; o.v = v; o.x = x; o.y = y; o.z = z;
            n++;
        };
        put(u0, v0, ax, ay, az);
        put(u1, v0, bx, by, bz);
        put(u1, v1, cx, cy, cz);
        put(u1, v1, cx, cy, cz);
        put(u0, v1, dx, dy, dz);
        put(u0, v0, ax, ay, az);
    };

    float lu0 = (tx+d)/W,       lu1 = (tx)/W;
    float ru0 = (tx+2*d+w)/W,   ru1 = (tx+d+w)/W;
    if (mirror) { float t0 = lu0, t1 = lu1; lu0 = ru0; lu1 = ru1; ru0 = t0; ru1 = t1; }
    addPoly(x1,y0,z1, x0,y0,z1, x0,y0,z0, x1,y0,z0, (tx+d+w)/W,(ty)/H,     (tx+d)/W,(ty+d)/H);
    addPoly(x0,y0,z0, x0,y0,z1, x0,y1,z1, x0,y1,z0, lu0,(ty+d)/H,          lu1,(ty+d+h)/H);
    addPoly(x1,y0,z1, x1,y0,z0, x1,y1,z0, x1,y1,z1, ru0,(ty+d)/H,          ru1,(ty+d+h)/H);

    if (lce)
        addPoly(x1,y1,z0, x0,y1,z0, x0,y1,z1, x1,y1,z1, (tx+d+2*w)/W,(ty)/H,   (tx+d+w)/W,(ty+d)/H);
    else
        addPoly(x1,y1,z0, x0,y1,z0, x0,y1,z1, x1,y1,z1, (tx+d+2*w)/W,(ty+d)/H, (tx+d+w)/W,(ty)/H);
    addPoly(x1,y0,z0, x0,y0,z0, x0,y1,z0, x1,y1,z0, (tx+d+w)/W,(ty+d)/H,   (tx+d)/W,(ty+d+h)/H);
    addPoly(x0,y0,z1, x1,y0,z1, x1,y1,z1, x0,y1,z1, (tx+2*d+2*w)/W,(ty+d)/H, (tx+2*d+w)/W,(ty+d+h)/H);
}

static void nearMatrixFrom(const float* model, float vm[16], float* minEdge, float* safePerEdge) {
    RenderMatrix view; RenderMatrix mm;
    if (!model) { g_renderer.MatrixGet(mm.m); model = (const float*)&mm; }
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_VIEW);
    g_renderer.MatrixGet(view.m);
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    mat4Mul(vm, view.m, model);
    nearPatchSplitParams(minEdge, safePerEdge);
}

bool mobNearMatrix(float vm[16], float* minEdge, float* safePerEdge) {
    nearMatrixFrom(0, vm, minEdge, safePerEdge);
    return true;
}

static void drawFace(const MobVertex* face, const float* vm, float minEdge, float safePerEdge) {
    const int depth = vm ? boxFaceDepth(vm, face, minEdge, safePerEdge) : 0;
    if (depth > 0) {
        const int nv = boxFaceVerts(depth);
        MobVertex* out = (MobVertex*)g_renderer.FrameAlloc(nv * (int)sizeof(MobVertex));
        if (out) {
            boxFaceEmit(out, face, depth);
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, nv, out, MOB_FMT);
            return;
        }
    }
    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, face, MOB_FMT);
}

struct PartBox { const MobVertex* p; float lo[3], hi[3], first[3], last[3]; };
static PartBox s_partBox[64];
static const PartBox& partBox(const MobVertex* v) {
    PartBox& b = s_partBox[((unsigned int)(size_t)v >> 6) & 63];
    if (b.p == v && b.first[0] == v[0].x && b.first[1] == v[0].y && b.first[2] == v[0].z &&
        b.last[0] == v[35].x && b.last[1] == v[35].y && b.last[2] == v[35].z) return b;
    b.p = v;
    b.lo[0] = b.hi[0] = v[0].x; b.lo[1] = b.hi[1] = v[0].y; b.lo[2] = b.hi[2] = v[0].z;
    for (int i = 1; i < 36; i++) {
        const float q[3] = { v[i].x, v[i].y, v[i].z };
        for (int j = 0; j < 3; j++) {
            if (q[j] < b.lo[j]) b.lo[j] = q[j];
            if (q[j] > b.hi[j]) b.hi[j] = q[j];
        }
    }
    b.first[0] = v[0].x; b.first[1] = v[0].y; b.first[2] = v[0].z;
    b.last[0] = v[35].x; b.last[1] = v[35].y; b.last[2] = v[35].z;
    return b;
}

static bool partBoxNear(const float* m, const PartBox& b, float safePerEdge) {
    float scale = 0.0f;
    for (int c = 0; c < 3; c++) {
        const float l = m[c * 4] * m[c * 4] + m[c * 4 + 1] * m[c * 4 + 1] + m[c * 4 + 2] * m[c * 4 + 2];
        if (l > scale) scale = l;
    }
    scale = sqrtf(scale);
    const float dx = b.hi[0] - b.lo[0], dy = b.hi[1] - b.lo[1], dz = b.hi[2] - b.lo[2];
    const float diag = sqrtf(dx * dx + dy * dy + dz * dz) * scale;
    MobVertex mid;
    mid.x = (b.lo[0] + b.hi[0]) * 0.5f; mid.y = (b.lo[1] + b.hi[1]) * 0.5f; mid.z = (b.lo[2] + b.hi[2]) * 0.5f;
    float c[3];
    boxToView(m, mid, c);
    const float dc = sqrtf(c[0] * c[0] + c[1] * c[1] + c[2] * c[2]);
    return dc - 0.5f * diag < safePerEdge * diag;
}

static bool s_partsFar = false;
static bool partNear(const MobVertex* base, float vm[16], float* minEdge, float* safePerEdge,
                     const float* model = 0) {
    if (s_partsFar) return false;
    nearMatrixFrom(model, vm, minEdge, safePerEdge);
    return partBoxNear(vm, partBox(base), *safePerEdge);
}

#if defined(PLATFORM_PS2)

struct Ps2Lit { float u, v; unsigned int c; float x, y, z; };
static Ps2Lit* s_mobBatch = 0;
static int     s_mobBatchN = 0;
static void mobBatchDraw() {
    if (s_mobBatch && s_mobBatchN) {
        g_renderer.MatrixPush();
        g_renderer.MatrixSetIdentity();
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, s_mobBatchN, s_mobBatch, Renderer::VERTEX_TYPE_PCT);
        g_renderer.MatrixPop();
    }
    s_mobBatch = 0; s_mobBatchN = 0;
}
#endif
bool g_mobLightsLoaded = false;

void mobDrawPartLit(const MobVertex* base, unsigned int brCol, const float* toWorld) {
    unsigned int profT = profNow();
    float vm[16], minEdge = 0.0f, safePerEdge = 0.0f;
    RenderMatrix m;
    g_renderer.MatrixGet(m.m);
    const bool nearCam = partNear(base, vm, &minEdge, &safePerEdge, (const float*)&m);
    { const unsigned int t = profNow(); profRenderPart(PMR_PNEAR, t - profT); profT = t; }
#if !MOB_LIGHTING
    (void)toWorld;

    g_renderer.StateSetColour(brCol);
    if (!nearCam) {
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, base, MOB_FMT);
    } else {
        for (int f = 0; f < 6; f++) drawFace(base + f * 6, vm, minEdge, safePerEdge);
    }
#else
#if MOB_GE_LIT

    {
        static const float LDIR[2][3] = { {  0.161690f, 0.808452f, -0.565916f },
                                          { -0.161690f, 0.808452f,  0.565916f } };
        static float s_for[9];
        static bool  s_forNone = true;
        bool same = toWorld ? !s_forNone : s_forNone;
        if (same && toWorld)
            for (int c = 0; c < 3 && same; c++)
                for (int r = 0; r < 3; r++) if (s_for[c * 3 + r] != toWorld[c * 4 + r]) { same = false; break; }
        if (!g_mobLightsLoaded || !same) {
            RenderVec3 d[2];
            for (int i = 0; i < 2; i++) {
                const float* L = LDIR[i];
                if (!toWorld) { d[i].x = L[0]; d[i].y = L[1]; d[i].z = L[2]; continue; }
                float o[3];
                for (int k = 0; k < 3; k++)
                    o[k] = toWorld[k * 4] * L[0] + toWorld[k * 4 + 1] * L[1] + toWorld[k * 4 + 2] * L[2];
                d[i].x = o[0]; d[i].y = o[1]; d[i].z = o[2];
            }
            if (!g_mobLightsLoaded) {
                g_renderer.StateSetLightEnable(0, true); g_renderer.StateSetLightEnable(1, true);
                g_renderer.StateSetLightEnable(2, false); g_renderer.StateSetLightEnable(3, false);
                g_renderer.StateSetLightColour(0, 0xFF999999u);
                g_renderer.StateSetLightColour(1, 0xFF999999u);
                g_renderer.StateSetLightAmbientColour(0xFF666666u);
                g_renderer.StateSetLightMaterialFromVertex();
            }
            g_renderer.StateSetLightDirection(0, &d[0]);
            g_renderer.StateSetLightDirection(1, &d[1]);
            s_forNone = !toWorld;
            if (toWorld) for (int c = 0; c < 3; c++) for (int r = 0; r < 3; r++) s_for[c * 3 + r] = toWorld[c * 4 + r];
            g_mobLightsLoaded = true;
        }
        g_renderer.StateSetLightingEnable(true);
        g_renderer.StateSetColour(brCol);
        { const unsigned int t = profNow(); profRenderPart(PMR_PLIT, t - profT); profT = t; }
        if (!nearCam) g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, base, MOB_FMT);
        else for (int f = 0; f < 6; f++) drawFace(base + f * 6, vm, minEdge, safePerEdge);
        g_renderer.StateSetLightingEnable(false);
        profRenderPart(PMR_PDRAW, profNow() - profT);
        return;
    }
#endif
    if (toWorld) {

        const float* a = toWorld;
        const float* b = (const float*)&m;
        float c[16];
        for (int i = 0; i < 16; i++) c[i] = b[i];
        for (int col = 0; col < 3; col++)
            for (int row = 0; row < 3; row++)
                c[col * 4 + row] = a[row] * b[col * 4]
                                 + a[4 + row] * b[col * 4 + 1]
                                 + a[8 + row] * b[col * 4 + 2];
        for (int i = 0; i < 16; i++) ((float*)&m)[i] = c[i];
    }

    unsigned int col[6];
    {
        const float* mm = (const float*)&m;
        float ax[3][3];
        for (int c = 0; c < 3; c++) {
            float wx = mm[c * 4], wy = mm[c * 4 + 1], wz = mm[c * 4 + 2];
            const float len = sqrtf(wx * wx + wy * wy + wz * wz);
            if (len > 1e-6f) { wx /= len; wy /= len; wz /= len; }
            ax[c][0] = wx; ax[c][1] = wy; ax[c][2] = wz;
        }
        static const signed char AXIS[6] = { 1, 0, 0, 1, 2, 2 };
        static const signed char SIGN[6] = { -1, -1, 1, 1, -1, 1 };
        static const float LDIR[2][3] = {
            {  0.161690f, 0.808452f, -0.565916f },
            { -0.161690f, 0.808452f,  0.565916f },
        };
        for (int f = 0; f < 6; f++) {
            const float* a = ax[(int)AXIS[f]];
            const float sg = (float)SIGN[f];
            const float wx = sg * a[0], wy = sg * a[1], wz = sg * a[2];
            float d = MOB_LIGHT_AMBIENT;
            for (int i = 0; i < 2; i++) {
                const float nl = wx * LDIR[i][0] + wy * LDIR[i][1] + wz * LDIR[i][2];
                if (nl > 0.0f) d += MOB_LIGHT_DIFFUSE * nl;
            }
            if (d > 1.0f) d = 1.0f;
            const unsigned int q = (unsigned int)(d * 256.0f);
            unsigned int r = ((brCol        & 0xFFu) * q) >> 8;
            unsigned int g = (((brCol >> 8)  & 0xFFu) * q) >> 8;
            unsigned int b = (((brCol >> 16) & 0xFFu) * q) >> 8;
            if (r > 255) r = 255;
            if (g > 255) g = 255;
            if (b > 255) b = 255;
            col[f] = (brCol & 0xFF000000u) | (b << 16) | (g << 8) | r;
        }
    }
    { const unsigned int t = profNow(); profRenderPart(PMR_PLIT, t - profT); profT = t; }
    if (nearCam) {
        for (int f = 0; f < 6; f++) {
            g_renderer.StateSetColour(col[f]);
            drawFace(base + f * 6, vm, minEdge, safePerEdge);
        }
    } else {
#if defined(PLATFORM_PS2)

        Ps2Lit* out = s_mobBatch ? s_mobBatch + s_mobBatchN : (Ps2Lit*)g_renderer.FrameAlloc(36 * (int)sizeof(Ps2Lit));
        if (out) {
            const float* mm = m.m;
            for (int i = 0; i < 36; i++) {
                const MobVertex& v = base[i];
                out[i] = { v.u, v.v, col[i / 6], v.x, v.y, v.z };
                if (!s_mobBatch) continue;
                out[i].x = mm[0] * v.x + mm[4] * v.y + mm[8]  * v.z + mm[12];
                out[i].y = mm[1] * v.x + mm[5] * v.y + mm[9]  * v.z + mm[13];
                out[i].z = mm[2] * v.x + mm[6] * v.y + mm[10] * v.z + mm[14];
            }
            if (s_mobBatch) s_mobBatchN += 36;
            else g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, out, Renderer::VERTEX_TYPE_PCT);
            profRenderPart(PMR_PDRAW, profNow() - profT);
            return;
        }
#endif

        for (int f = 0; f < 5; f++) {
            g_renderer.StateSetColour(col[f]);
            g_renderer.DrawVerticesNoKick(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, base + f * 6, MOB_FMT);
        }
        g_renderer.StateSetColour(col[5]);
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 6, base + 30, MOB_FMT);
    }
#endif
    profRenderPart(PMR_PDRAW, profNow() - profT);
}

static inline unsigned int mul(unsigned int a, unsigned int b) {
    unsigned int aa = ((a >> 24) & 0xFF) * ((b >> 24) & 0xFF) / 255;
    unsigned int bb = ((a >> 16) & 0xFF) * ((b >> 16) & 0xFF) / 255;
    unsigned int gg = ((a >> 8)  & 0xFF) * ((b >> 8)  & 0xFF) / 255;
    unsigned int rr = ( a        & 0xFF) * ( b        & 0xFF) / 255;
    return (aa << 24) | (bb << 16) | (gg << 8) | rr;
}

MobAnim mobAnimSetup(Mob* mob, float rot, float a) {
    MobAnim m;
    float dBody = mob->yBodyRot - mob->yBodyRotO;
    while (dBody > 180.0f) dBody -= 360.0f;
    while (dBody < -180.0f) dBody += 360.0f;
    m.bodyRot = mob->yBodyRotO + dBody * a;

    float dHead = mob->yHeadRot - mob->yHeadRotO;
    while (dHead > 180.0f) dHead -= 360.0f;
    while (dHead < -180.0f) dHead += 360.0f;
    m.headYaw = (mob->yHeadRotO + dHead * a) - m.bodyRot;
    while (m.headYaw > 180.0f) m.headYaw -= 360.0f;
    while (m.headYaw < -180.0f) m.headYaw += 360.0f;

    if (mob->riding && mob->riding->isMob()) {
        const Mob* on = (const Mob*)mob->riding;
        const float head = m.bodyRot + m.headYaw;
        m.bodyRot = on->yBodyRotO + Mth::wrapDegrees(on->yBodyRot - on->yBodyRotO) * a;
        float diff = Mth::wrapDegrees(head - m.bodyRot);
        diff = diff < -85.0f ? -85.0f : diff > 85.0f ? 85.0f : diff;
        m.bodyRot = head - diff;
        if (diff * diff > 50.0f * 50.0f) m.bodyRot += diff * 0.2f;
        m.headYaw = Mth::wrapDegrees(head - m.bodyRot);
    }
    m.pitch = mob->xRotO + (mob->xRot - mob->xRotO) * a;
    m.speed = mob->walkAnimSpeedO + (mob->walkAnimSpeed - mob->walkAnimSpeedO) * a;
    if (m.speed > 1.0f) m.speed = 1.0f;
    m.pos = mob->walkAnimPos - mob->walkAnimSpeed * (1.0f - a);
    if (mob->isBaby()) m.pos *= 3.0f;
    return m;
}

MobRenderOverride g_mobRenderOverride = { false, { 0 }, 0xFFFFFFFFu };

static void partRotate(const MobPart& p) {
    if (p.rollable) {
        if (p.yRot != 0.0f) g_renderer.MatrixRotateY(p.yRot);
        if (p.xRot != 0.0f) g_renderer.MatrixRotateX(p.xRot);
        if (p.zRot != 0.0f) g_renderer.MatrixRotateZ(p.zRot);
        return;
    }
    if (p.zRot != 0.0f) g_renderer.MatrixRotateZ(p.zRot);
    if (p.yRot != 0.0f) g_renderer.MatrixRotateY(p.yRot);
    if (p.xRot != 0.0f) g_renderer.MatrixRotateX(p.xRot);
}

void mobRenderParts(Mob* mob, MobPart* parts, int count, Texture* tex,
                    float x, float y, float z, float ibody, float a, unsigned int tint,
                    float babyHeadY, float babyHeadZ, float modelScale,
                    float overlayWhite, int bowPartIndex, float modelScaleY,
                    MobSetupRotations setupRotations, bool translucent,
                    MobAdditionalRender additional, const MobArmorPass* armor,
                    float babyHeadScale, bool darkSkinHurt) {
    const unsigned int profT0 = profNow();
    unsigned int profT = profT0;

    auto stamp = [&](int part) { const unsigned int t = profNow(); profRenderPart(part, t - profT); profT = t; };
    float feet = y - mob->heightOffset;

    int bx = (int)floorf(x), by = (int)floorf(feet + mob->bbHeight * 0.66f), bz = (int)floorf(z);

    const bool full = mob->isOnFire() || mob->isFullBright();
    unsigned int brCol = g_mobRenderOverride.active
                       ? g_mobRenderOverride.light
                       : full ? brightColorFloored(15, ENTITY_LIGHT_FLOOR) : lightColorAt(&g_world, bx, by, bz);
    const unsigned int lightCol = brCol;
    stamp(PMR_LIGHT);

    {
        float minEdge, safePerEdge;
        nearPatchSplitParams(&minEdge, &safePerEdge);
        const float sc = modelScale > 1.0f ? modelScale : 1.0f;
        const float reach = (2.0f * mob->bbWidth + mob->bbHeight + 0.5f) * sc;
        const float ddx = x - g_camX, ddy = feet + mob->bbHeight * 0.5f - g_camY, ddz = z - g_camZ;
        const float lim = (safePerEdge + 0.5f) * reach + reach;
        s_partsFar = !g_mobRenderOverride.active && ddx * ddx + ddy * ddy + ddz * ddz > lim * lim;
    }
    if (tint != 0xFFFFFFFFu) brCol = mul(brCol, tint);

    if (mob->hurtTime > 0 || mob->deathTime > 0) brCol = mobHurtTint(brCol);

    if (count > MOB_MAX_PARTS) count = MOB_MAX_PARTS;

    textureBind(tex);
    g_renderer.StateSetFaceCull(false);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    if (g_mobRenderOverride.active) {
        g_renderer.MatrixLoad(g_mobRenderOverride.outer);
        RenderVec3 tpos = { x, feet, z }; g_renderer.MatrixTranslateV(&tpos);
    } else {
        g_renderer.MatrixSetIdentity();
        RenderVec3 tpos = { x - g_relBaseX, feet - g_relBaseY, z - g_relBaseZ }; g_renderer.MatrixTranslateV(&tpos);
    }
    if (setupRotations) {
        setupRotations(mob, ibody, a);
    } else {
        g_renderer.MatrixRotateY((180.0f - ibody) * DEG2RAD);
        if (mob->deathTime > 0) {
            float fall = sqrtf(((mob->deathTime + a - 1.0f) / 20.0f) * 1.6f);
            if (fall > 1.0f) fall = 1.0f;
            g_renderer.MatrixRotateZ(fall * 90.0f * DEG2RAD);
        }
    }
    float msXZ = modelScale / 16.0f;
    float msY  = ((modelScaleY > 0.0f) ? modelScaleY : modelScale) / 16.0f;
    RenderVec3 sc = { -msXZ, -msY, msXZ }; g_renderer.MatrixScaleV(&sc);

    RenderVec3 gnd = { 0.0f, -24.0f - 0.125f, 0.0f }; g_renderer.MatrixTranslateV(&gnd);

    bool baby = mob->isBaby();
    #define MOB_BABY_XFORM(i)                                                          \
        if (baby) {                                                                    \
            if (parts[i].head) {                                                       \
                RenderVec3 ho = { 0.0f, babyHeadY, babyHeadZ }; g_renderer.MatrixTranslateV(&ho); \
                if (babyHeadScale != 1.0f) {                                           \
                    RenderVec3 hk = { babyHeadScale, babyHeadScale, babyHeadScale };  \
                    g_renderer.MatrixScaleV(&hk);                                                  \
                }                                                                      \
            } else {                                                                   \
                RenderVec3 hs = { 0.5f, 0.5f, 0.5f }; g_renderer.MatrixScaleV(&hs);            \
                RenderVec3 bo = { 0.0f, 24.0f, 0.0f }; g_renderer.MatrixTranslateV(&bo);       \
            }                                                                          \
        }

    if (translucent) {
        g_renderer.StateSetBlendEnable(true);
        g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    } else {
        g_renderer.StateSetBlendEnable(false);
    }
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);

    g_renderer.StateSetAlphaTestEnable(true);
    g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, 0, 0xff);

    const float MOB_DEPTH_BIAS_BLOCKS = 0.10f;
    {
        float ddx = x - g_camX, ddy = feet - g_camY, ddz = z - g_camZ;
        g_renderer.StateSetDepthBias(mobDepthBiasUnits(ddx * ddx + ddy * ddy + ddz * ddz,
                                           g_nearZPlane, MOB_DEPTH_BIAS_BLOCKS));
    }

    unsigned int skinCol = brCol;
    const bool darkHurt = darkSkinHurt && (mob->hurtTime > 0 || mob->deathTime > 0);
#if defined(PLATFORM_PS2)

#else
    if (darkHurt) {
        const unsigned int br = lightCol & 0xFFu;
        g_renderer.StateSetTextureEnvColour(brCol & 0x00FFFFFFu);
        g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_BLEND, true);
        skinCol = 0xFF000000u | ((br * 102u) / 255u);
    }
#endif
    g_renderer.StateSetColour(skinCol);
    stamp(PMR_SETUP);

#if defined(PLATFORM_PS2)

    if (!mob->invisible && !translucent && !armor && !darkHurt && overlayWhite <= 0.01f)
        s_mobBatch = (Ps2Lit*)g_renderer.FrameAlloc(count * 36 * (int)sizeof(Ps2Lit));
#endif
    for (int i = 0; i < count && !mob->invisible; i++) {
        g_renderer.MatrixPush();
        MOB_BABY_XFORM(i);
        RenderVec3 piv = { parts[i].px, parts[i].py, parts[i].pz }; g_renderer.MatrixTranslateV(&piv);
        partRotate(parts[i]);
        mobDrawPartLit(parts[i].base, skinCol);
        g_renderer.MatrixPop();
    }
#if defined(PLATFORM_PS2)
    mobBatchDraw();
#endif
    if (darkHurt) g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.StateSetColour(brCol);
    stamp(PMR_PARTS);

    const ItemInstance* held = bowPartIndex >= 0 && bowPartIndex < count ? mob->getCarriedItem() : 0;
    if (held && !held->isNull()) {
        MobPart& ap = parts[bowPartIndex];
        const short drawId = held->id;

        static ItemModelRenderer heldModel;
        if (heldModel.buildShared(drawId, held->data, brCol, held->customColor, held->isFoil())) {
            const Item* it = Item::items[drawId];
            const bool flat = itemIsFlat2D(drawId);
            #define MOVE(x, y, z)  { RenderVec3 v = { x, y, z }; g_renderer.MatrixTranslateV(&v); }
            #define SCALE(x, y, z) { RenderVec3 v = { x, y, z }; g_renderer.MatrixScaleV(&v); }
            #define ROT(axis, d)   g_renderer.MatrixRotate##axis((d) * DEG2RAD)
            g_renderer.MatrixPush();
            if (baby) { MOVE(0.0f, 10.0f, 0.0f); ROT(X, 20.0f); SCALE(0.5f, 0.5f, 0.5f); }
            MOVE(ap.px, ap.py, ap.pz);
            partRotate(ap);
            MOVE(-1.0f, 7.0f, 1.0f);
            SCALE(16.0f, 16.0f, 16.0f);

            if (!flat) {
                MOVE(0.0f, 3.0f/16.0f, -5.0f/16.0f);
                ROT(X, 20.0f); ROT(Y, 45.0f);
                SCALE(0.375f, -0.375f, 0.375f);
                ROT(Y, 90.0f);
                MOVE(-0.5f, -150.5f, -0.5f);
            } else if (drawId == ITEM_BOW) {
                MOVE(0.0f, 2.0f/16.0f, 5.0f/16.0f);
                ROT(Y, -20.0f);
                SCALE(10.0f/16.0f, -10.0f/16.0f, 10.0f/16.0f);
                ROT(X, -100.0f); ROT(Y, 45.0f);
            } else if (it && it->isHandEquipped()) {
                if (it->isMirroredArt()) { ROT(Z, 180.0f); MOVE(0.0f, -2.0f/16.0f, 0.0f); }
                MOVE(0.0f, 3.0f/16.0f, 0.0f);
                SCALE(10.0f/16.0f, -10.0f/16.0f, 10.0f/16.0f);
                ROT(X, -100.0f); ROT(Y, 45.0f);
            } else {
                MOVE(4.0f/16.0f, 3.0f/16.0f, -3.0f/16.0f);
                SCALE(6.0f/16.0f, 6.0f/16.0f, 6.0f/16.0f);
                ROT(Z, 60.0f); ROT(X, -90.0f); ROT(Z, 20.0f);
            }
            #undef MOVE
            #undef SCALE
            #undef ROT
            if (flat) ItemModelRenderer::applyFlatPreTransform();
            heldModel.drawShared(true);
            g_renderer.MatrixPop();
            textureBind(tex);
        }
    }

    stamp(PMR_HELD);

#if defined(PLATFORM_PS2)
    extern void ps2AlphaMask(int mode);
    const bool redPass = darkHurt && !mob->invisible;
#else
    const bool redPass = false;
#endif
    if (overlayWhite > 0.01f || redPass) {
        unsigned int wa = (unsigned int)(overlayWhite * 255.0f); if (wa > 255) wa = 255;
        const unsigned int WHITE = (wa << 24) | 0x00FFFFFFu;

        g_renderer.StateSetBlendEnable(true);
        g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_ADD, true);
        g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        g_renderer.StateSetDepthWrite(false);
        g_renderer.StateSetFaceCull(true);
        g_renderer.StateSetFrontFaceCCW(true);
        g_renderer.StateSetColour(WHITE);
#if defined(PLATFORM_PS2)
        if (redPass) {
            ps2AlphaMask(3);
            g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0xFFFFFFFF, 0xFFFFFFFF);
            g_renderer.StateSetColour((((lightCol & 0xFFu) * 204u) / 255u) << 24);
        } else g_renderer.StateSetTextureEnable(false);
#endif
        for (int i = 0; i < count; i++) {
            g_renderer.MatrixPush();
            MOB_BABY_XFORM(i);
            RenderVec3 piv = { parts[i].px, parts[i].py, parts[i].pz }; g_renderer.MatrixTranslateV(&piv);
            partRotate(parts[i]);

            {
                float ovm[16], oMin = 0.0f, oSafe = 0.0f;
                if (!partNear(parts[i].base, ovm, &oMin, &oSafe)) {
                    g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, parts[i].base, MOB_FMT);
                } else {
                    for (int f = 0; f < 6; f++) drawFace(parts[i].base + f * 6, ovm, oMin, oSafe);
                }
            }
            g_renderer.MatrixPop();
        }
#if defined(PLATFORM_PS2)
        ps2AlphaMask(0);
        g_renderer.StateSetTextureEnable(true);
#endif
        g_renderer.StateSetFaceCull(false);
        g_renderer.StateSetDepthWrite(true);
        g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    }

    if (armor && armor->tex && armor->parts) {
        textureBind(armor->tex);
        const bool scroll = armor->uOff != 0.0f || armor->vOff != 0.0f;
        if (scroll) {
            g_renderer.StateSetTextureWrap(false);
            g_renderer.StateSetTextureOffset(armor->uOff - floorf(armor->uOff), armor->vOff - floorf(armor->vOff));
        }
        g_renderer.StateSetBlendEnable(true);
        if (armor->additive) g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0xFFFFFFFF, 0xFFFFFFFF);
        else                 g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
        g_renderer.StateSetDepthWrite(armor->depthWrite);
        g_renderer.StateSetFaceCull(true);
        g_renderer.StateSetFrontFaceCCW(true);
        g_renderer.StateSetColour(armor->lit ? mul(lightCol, armor->color) : armor->color);
        MobPart* ap = armor->parts;
        const int an = armor->count > MOB_MAX_PARTS ? MOB_MAX_PARTS : armor->count;
        for (int i = 0; i < an; i++) {
            g_renderer.MatrixPush();
            if (baby) {
                if (ap[i].head) { RenderVec3 ho = { 0.0f, babyHeadY, babyHeadZ }; g_renderer.MatrixTranslateV(&ho);
                                  if (babyHeadScale != 1.0f) { RenderVec3 hk = { babyHeadScale, babyHeadScale, babyHeadScale }; g_renderer.MatrixScaleV(&hk); } }
                else { RenderVec3 hs = { 0.5f, 0.5f, 0.5f }; g_renderer.MatrixScaleV(&hs);
                       RenderVec3 bo = { 0.0f, 24.0f, 0.0f }; g_renderer.MatrixTranslateV(&bo); }
            }
            RenderVec3 piv = { ap[i].px, ap[i].py, ap[i].pz }; g_renderer.MatrixTranslateV(&piv);
            partRotate(ap[i]);
            float ovm[16], oMin = 0.0f, oSafe = 0.0f;
            if (!partNear(ap[i].base, ovm, &oMin, &oSafe)) {
                g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, ap[i].base, MOB_FMT);
            } else {
                for (int f = 0; f < 6; f++) drawFace(ap[i].base + f * 6, ovm, oMin, oSafe);
            }
            g_renderer.MatrixPop();
        }
        if (scroll) g_renderer.StateSetTextureOffset(0.0f, 0.0f);
        g_renderer.StateSetFaceCull(false);
        g_renderer.StateSetDepthWrite(true);

        if (translucent) g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        else             g_renderer.StateSetBlendEnable(false);
        g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
        textureBind(tex);
    }
    #undef MOB_BABY_XFORM

    if (additional) {
        g_renderer.StateSetColour(0xFFFFFFFFu);
        additional(mob, parts, a, lightCol);
        textureBind(tex);
    }

    g_renderer.StateSetDepthBias(0);
    g_renderer.StateSetColour(0xFFFFFFFFu);

    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
    g_renderer.StateSetTextureFunc(Renderer::TEXFUNC_MODULATE, true);
    g_renderer.MatrixPop();
    g_renderer.StateSetFaceCull(true);
    s_partsFar = false;
    stamp(PMR_TAIL);
    profRenderPart(PMR_MOBPARTS, profNow() - profT0);
}
