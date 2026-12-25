
#ifndef MCPSP_CLIENT_ENTITY_MOB_MODEL_H
#define MCPSP_CLIENT_ENTITY_MOB_MODEL_H

#include <math.h>

class Mob;
struct Texture;

#if defined(PLATFORM_PS2)
#define MOB_GE_LIT 0
#else
#define MOB_GE_LIT 1
#endif
#if MOB_GE_LIT
struct MobVertex { float u, v; signed char nx, ny, nz, npad; float x, y, z; };
#define MOB_FMT Renderer::VERTEX_TYPE_PTN
#else
struct MobVertex { float u, v; float x, y, z; };
#define MOB_FMT Renderer::VERTEX_TYPE_PT
#endif

#define MOB_LIGHTING 1

inline void mobFaceNormal(int face, float* n) {
    static const signed char F[6][3] = {
        {  0, -1,  0 },
        { -1,  0,  0 },
        {  1,  0,  0 },
        {  0,  1,  0 },
        {  0,  0, -1 },
        {  0,  0,  1 },
    };
    n[0] = F[face][0];
    n[1] = F[face][1];
    n[2] = F[face][2];
}

#define MOB_LIGHT_DIFFUSE 0.6f
#define MOB_LIGHT_AMBIENT 0.4f

#ifndef MOB_LIGHTING
#error "MOB_LIGHTING must be defined"
#endif

inline unsigned int mobDirLitColor(const float* m, const float* n, unsigned int brCol) {
#if !MOB_LIGHTING
    (void)m; (void)n; return brCol;
#else
    static const float LDIR[2][3] = {
        {  0.161690f, 0.808452f, -0.565916f },
        { -0.161690f, 0.808452f,  0.565916f },
    };

    float wx = m[0] * n[0] + m[4] * n[1] + m[8]  * n[2];
    float wy = m[1] * n[0] + m[5] * n[1] + m[9]  * n[2];
    float wz = m[2] * n[0] + m[6] * n[1] + m[10] * n[2];

    float len = sqrtf(wx * wx + wy * wy + wz * wz);
    if (len > 1e-6f) { wx /= len; wy /= len; wz /= len; }

    float d = MOB_LIGHT_AMBIENT;
    for (int i = 0; i < 2; i++) {
        float nl = wx * LDIR[i][0] + wy * LDIR[i][1] + wz * LDIR[i][2];
        if (nl > 0.0f) d += MOB_LIGHT_DIFFUSE * nl;
    }

    if (d > 1.0f) d = 1.0f;

    unsigned int q = (unsigned int)(d * 256.0f);
    unsigned int r = ((brCol        & 0xFFu) * q) >> 8;
    unsigned int g = (((brCol >> 8)  & 0xFFu) * q) >> 8;
    unsigned int b = (((brCol >> 16) & 0xFFu) * q) >> 8;
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    return (brCol & 0xFF000000u) | (b << 16) | (g << 8) | r;
#endif
}

inline unsigned int mobFaceLitColor(const float* m, int face, unsigned int brCol) {
#if !MOB_LIGHTING
    (void)m; (void)face; return brCol;
#else
    float n[3]; mobFaceNormal(face, n);
    return mobDirLitColor(m, n, brCol);
#endif
}

void mobDrawPartLit(const MobVertex* base, unsigned int brCol, const float* toWorld = 0);

struct MobRenderOverride {
    bool active;
    float outer[16];
    unsigned int light;
};
extern MobRenderOverride g_mobRenderOverride;

struct SkinVertex { float u, v; unsigned int color; float x, y, z; };

struct MobAnim {
    float bodyRot;
    float headYaw;
    float pitch;
    float speed;
    float pos;
};
MobAnim mobAnimSetup(Mob* mob, float rot, float a);

#define MOB_MAX_PARTS 16

struct MobPart { MobVertex base[36]; float px, py, pz; float xRot, yRot, zRot; bool head; bool rollable; };

inline void mobPartAttach(MobPart& c, const MobPart& p, float x, float y, float z, float xr, float yr, float zr) {
    struct M { float m[9]; M(float a, float b, float g) {
        const float sx = sinf(a), cx = cosf(a), sy = sinf(b), cy = cosf(b), sz = sinf(g), cz = cosf(g);
        m[0] = cz * cy; m[1] = cz * sy * sx - sz * cx; m[2] = cz * sy * cx + sz * sx;
        m[3] = sz * cy; m[4] = sz * sy * sx + cz * cx; m[5] = sz * sy * cx - cz * sx;
        m[6] = -sy;     m[7] = cy * sx;                m[8] = cy * cx;
    } };
    const M P(p.xRot, p.yRot, p.zRot), C(xr, yr, zr);
    c.px = p.px + P.m[0] * x + P.m[1] * y + P.m[2] * z;
    c.py = p.py + P.m[3] * x + P.m[4] * y + P.m[5] * z;
    c.pz = p.pz + P.m[6] * x + P.m[7] * y + P.m[8] * z;
    #define PC(r, k) (P.m[(r) * 3] * C.m[k] + P.m[(r) * 3 + 1] * C.m[3 + (k)] + P.m[(r) * 3 + 2] * C.m[6 + (k)])
    float s = -PC(2, 0);
    s = s > 1.0f ? 1.0f : s < -1.0f ? -1.0f : s;
    c.yRot = asinf(s);
    c.xRot = atan2f(PC(2, 1), PC(2, 2));
    c.zRot = atan2f(PC(1, 0), PC(0, 0));
    #undef PC
}

bool mobNearMatrix(float vm[16], float* minEdge, float* safePerEdge);

void mobBuildBox(MobVertex* out, float x0, float y0, float z0,
                 float x1, float y1, float z1, int tx, int ty, int w, int h, int d,
                 bool mirror, float grow, float texW = 64.0f, float texH = 32.0f,
                 bool lce = false);

inline void mobBoxToColoured(SkinVertex* dst, const MobVertex* src, int n, unsigned int col) {
    for (int i = 0; i < n; i++) {
        dst[i].u = src[i].u; dst[i].v = src[i].v;
        dst[i].x = src[i].x; dst[i].y = src[i].y; dst[i].z = src[i].z;
        dst[i].color = col;
    }
}

typedef void (*MobSetupRotations)(Mob* mob, float ibody, float a);

typedef void (*MobAdditionalRender)(Mob* mob, MobPart* parts, float a, unsigned int light);

struct MobArmorPass {
    Texture*     tex;
    MobPart*     parts;
    int          count;
    unsigned int color;
    bool         additive;
    float        uOff, vOff;

    bool         lit;
    bool         depthWrite = false;
};

inline unsigned int mobHurtTint(unsigned int c) {
    const unsigned int HURT_GB = 140;
    return (c & 0xFF0000FFu) | ((((c >> 16) & 0xFFu) * HURT_GB / 255) << 16) | ((((c >> 8) & 0xFFu) * HURT_GB / 255) << 8);
}
void mobRenderParts(Mob* mob, MobPart* parts, int count, Texture* tex,
                    float x, float y, float z, float ibody, float a, unsigned int tint,
                    float babyHeadY = 8.0f, float babyHeadZ = 4.0f, float modelScale = 1.0f,
                    float overlayWhite = 0.0f, int bowPartIndex = -1, float modelScaleY = -1.0f,
                    MobSetupRotations setupRotations = 0,
                    bool translucent = false, MobAdditionalRender additional = 0,
                    const MobArmorPass* armor = 0, float babyHeadScale = 1.0f,
                    bool darkSkinHurt = false);

static inline int mobDepthBiasUnits(float d2, float nearZ, float biasBlocks) {
    if (d2 < 0.25f) d2 = 0.25f;
    float units = 65535.0f * nearZ * biasBlocks / d2;
    if (units > 4000.0f) units = 4000.0f;

    return (int)units;
}

#endif
