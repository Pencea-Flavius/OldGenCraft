
#include "render/render_manager.h"
#include "client/renderer/entity/ender_dragon_renderer.h"
#include "client/renderer/entity/ender_crystal_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/entity/boss/ender_dragon.h"
#include "world/entity/boss/ender_crystal.h"
#include "world/level/levelgen/gen_random.h"
#include "world/level/world.h"
#include "world/level/chunk/chunk.h"
#include "gpu/texture.h"
#include "platform/dcache.h"
#include "util/mth.h"
#include <math.h>

extern World g_world;

static const float PI = 3.14159265358979f;
static const float RAD = PI / 180.0f;

namespace {
struct DPart {
    float x, y, z;
    float xRot, yRot, zRot;
    int nBox;
    MobVertex box[6][36];
    DPart* child;
};
DPart head, jaw, neck, body, wing, wingTip, frontLeg, frontLegTip, frontFoot, rearLeg, rearLegTip, rearFoot;
bool s_built = false;

void addBox(DPart& p, int tu, int tv, float x0, float y0, float z0, int w, int h, int d, bool mirror = false) {
    mobBuildBox(p.box[p.nBox++], x0, y0, z0, x0 + w, y0 + h, z0 + d, tu, tv, w, h, d, mirror, 0, 256, 256);
}
void setPos(DPart& p, float x, float y, float z) { p.x = x; p.y = y; p.z = z; }

void build() {
    if (s_built) return;
    const float zo = -16;

    addBox(head, 176, 44, -6, -1, -8 + zo, 12, 5, 16);
    addBox(head, 112, 30, -8, -8, 6 + zo, 16, 16, 16);
    addBox(head, 0, 0, -1 - 4, -12, 12 + zo, 2, 4, 6, true);
    addBox(head, 112, 0, -1 - 4, -3, -6 + zo, 2, 2, 4, true);
    addBox(head, 0, 0, -1 + 4, -12, 12 + zo, 2, 4, 6);
    addBox(head, 112, 0, -1 + 4, -3, -6 + zo, 2, 2, 4);
    setPos(jaw, 0, 4, 8 + zo);
    addBox(jaw, 176, 65, -6, 0, -16, 12, 4, 16);
    head.child = &jaw;
    addBox(neck, 192, 104, -5, -5, -5, 10, 10, 10);
    addBox(neck, 48, 0, -1, -9, -5 + 2, 2, 4, 6);
    setPos(body, 0, 4, 8);
    addBox(body, 0, 0, -12, 0, -16, 24, 24, 64);
    addBox(body, 220, 53, -1, -6, -10 + 20 * 0, 2, 6, 12);
    addBox(body, 220, 53, -1, -6, -10 + 20 * 1, 2, 6, 12);
    addBox(body, 220, 53, -1, -6, -10 + 20 * 2, 2, 6, 12);
    setPos(wing, -12, 5, 2);
    addBox(wing, 112, 88, -56, -4, -4, 56, 8, 8);
    addBox(wing, -56, 88, -56, 0, +2, 56, 0, 56);
    setPos(wingTip, -56, 0, 0);
    addBox(wingTip, 112, 136, -56, -2, -2, 56, 4, 4);
    addBox(wingTip, -56, 144, -56, 0, +2, 56, 0, 56);
    wing.child = &wingTip;
    setPos(frontLeg, -12, 20, 2);
    addBox(frontLeg, 112, 104, -4, -4, -4, 8, 24, 8);
    setPos(frontLegTip, 0, 20, -1);
    addBox(frontLegTip, 226, 138, -3, -1, -3, 6, 24, 6);
    frontLeg.child = &frontLegTip;
    setPos(frontFoot, 0, 23, 0);
    addBox(frontFoot, 144, 104, -4, 0, -12, 8, 4, 16);
    frontLegTip.child = &frontFoot;
    setPos(rearLeg, -12 - 4, 16, 2 + 40);
    addBox(rearLeg, 0, 0, -8, -4, -8, 16, 32, 16);
    setPos(rearLegTip, 0, 32, -4);
    addBox(rearLegTip, 196, 0, -6, -2, 0, 12, 32, 12);
    rearLeg.child = &rearLegTip;
    setPos(rearFoot, 0, 31, 4);
    addBox(rearFoot, 112, 0, -9, 0, -20, 18, 6, 24);
    rearLegTip.child = &rearFoot;
    DPart* all[] = { &head, &jaw, &neck, &body, &wing, &wingTip, &frontLeg, &frontLegTip, &frontFoot,
                     &rearLeg, &rearLegTip, &rearFoot };
    for (DPart* p : all) dcacheFlush(p->box, sizeof(p->box));
    s_built = true;
}

bool s_flat = false;
unsigned int s_col = 0xFFFFFFFFu;

void renderPart(const DPart& p) {
    const float s = 1 / 16.0f;
    g_renderer.MatrixPush();
    RenderVec3 t = { p.x * s, p.y * s, p.z * s };
    g_renderer.MatrixTranslateV(&t);
    if (p.zRot != 0) g_renderer.MatrixRotateZ(p.zRot);
    if (p.yRot != 0) g_renderer.MatrixRotateY(p.yRot);
    if (p.xRot != 0) g_renderer.MatrixRotateX(p.xRot);
    g_renderer.MatrixPush();
    RenderVec3 sc = { s, s, s };
    g_renderer.MatrixScaleV(&sc);
    for (int i = 0; i < p.nBox; i++) {
        if (s_flat) g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_LIST, 36, p.box[i], MOB_FMT);
        else        mobDrawPartLit(p.box[i], s_col);
    }
    g_renderer.MatrixPop();
    if (p.child) renderPart(*p.child);
    g_renderer.MatrixPop();
}

float rotWrap(double d) {
    while (d >= 180) d -= 360;
    while (d < -180) d += 360;
    return (float)d;
}

void modelRender(EnderDragon* dragon, float a) {
    g_renderer.MatrixPush();
    const float ttt = dragon->oFlapTime + (dragon->flapTime - dragon->oFlapTime) * a;
    jaw.xRot = (sinf(ttt * PI * 2) + 1) * 0.2f;

    float yo = sinf(ttt * PI * 2 - 1) + 1;
    yo = (yo * yo * 1 + yo * 2) * 0.05f;

    RenderVec3 t0 = { 0, yo - 2.0f, -3 };
    g_renderer.MatrixTranslateV(&t0);
    g_renderer.MatrixRotateX(yo * 2 * RAD);

    float yy, zz, xx = 0.0f;
    const float rotScale = 1.5f;

    float start[3], la[3], lb[3], p[3];
    dragon->getLatencyPos(start, 6, a);
    dragon->getLatencyPos(la, 5, a);
    dragon->getLatencyPos(lb, 10, a);
    const float rot2 = rotWrap(la[0] - lb[0]);
    const float rot = rotWrap(la[0] + rot2 / 2);

    float rr = 0;
    float roff = ttt * PI * 2.0f;
    yy = 20.0f;
    zz = -12.0f;
    for (int i = 0; i < 5; i++) {
        dragon->getLatencyPos(p, 5 - i, a);
        rr = cosf(i * 0.45f + roff) * 0.15f;
        neck.yRot = rotWrap(dragon->getHeadPartYRotDiff(i, start, p)) * RAD * rotScale;
        neck.xRot = rr + (float)(dragon->getHeadPartYOffset(i, start, p)) * RAD * rotScale * 5.0f;
        neck.zRot = -rotWrap(p[0] - rot) * RAD * rotScale;
        neck.y = yy; neck.z = zz; neck.x = xx;
        yy += sinf(neck.xRot) * 10.0f;
        zz -= cosf(neck.yRot) * cosf(neck.xRot) * 10.0f;
        xx -= sinf(neck.yRot) * cosf(neck.xRot) * 10.0f;
        renderPart(neck);
    }

    head.y = yy; head.z = zz; head.x = xx;
    dragon->getLatencyPos(p, 0, a);
    head.yRot = rotWrap(dragon->getHeadPartYRotDiff(6, start, p)) * RAD * 1;
    head.xRot = (float)(dragon->getHeadPartYOffset(6, start, p)) * RAD * rotScale * 5.0f;
    head.zRot = -rotWrap(p[0] - rot) * RAD * 1;
    renderPart(head);

    g_renderer.MatrixPush();
    RenderVec3 t1 = { 0, 1, 0 };
    g_renderer.MatrixTranslateV(&t1);
    g_renderer.MatrixRotateZ(-rot2 * rotScale * 1 * RAD);
    RenderVec3 t2 = { 0, -1, 0 };
    g_renderer.MatrixTranslateV(&t2);
    body.zRot = 0;
    renderPart(body);

    for (int i = 0; i < 2; i++) {
        const float flapTime = ttt * PI * 2;
        wing.xRot = 0.125f - cosf(flapTime) * 0.2f;
        wing.yRot = 0.25f;
        wing.zRot = (sinf(flapTime) + 0.125f) * 0.8f;
        wingTip.zRot = -(sinf(flapTime + 2.0f) + 0.5f) * 0.75f;
        rearLeg.xRot = 1.0f + yo * 0.1f;
        rearLegTip.xRot = 0.5f + yo * 0.1f;
        rearFoot.xRot = 0.75f + yo * 0.1f;
        frontLeg.xRot = 1.3f + yo * 0.1f;
        frontLegTip.xRot = -0.5f - yo * 0.1f;
        frontFoot.xRot = 0.75f + yo * 0.1f;
        renderPart(wing);
        renderPart(frontLeg);
        renderPart(rearLeg);
        RenderVec3 m = { -1, 1, 1 };
        g_renderer.MatrixScaleV(&m);
        if (i == 0) g_renderer.StateSetFrontFaceCCW(false);
    }
    g_renderer.MatrixPop();
    g_renderer.StateSetFrontFaceCCW(true);

    rr = -sinf(ttt * PI * 2) * 0.0f;
    roff = ttt * PI * 2;
    yy = 10;
    zz = 60;
    xx = 0;
    dragon->getLatencyPos(start, 11, a);
    for (int i = 0; i < 12; i++) {
        dragon->getLatencyPos(p, 12 + i, a);
        rr += sinf(i * 0.45f + roff) * 0.05f;
        neck.yRot = (rotWrap(p[0] - start[0]) * rotScale + 180) * RAD;
        neck.xRot = rr + (p[1] - start[1]) * RAD * rotScale * 5;
        neck.zRot = rotWrap(p[0] - rot) * RAD * rotScale;
        neck.y = yy; neck.z = zz; neck.x = xx;
        yy += sinf(neck.xRot) * 10;
        zz -= cosf(neck.yRot) * cosf(neck.xRot) * 10;
        xx -= sinf(neck.yRot) * cosf(neck.xRot) * 10;
        renderPart(neck);
    }
    g_renderer.MatrixPop();
}

Texture s_ender, s_eyes, s_shuffle, s_beam;
int s_enderState = 0, s_eyesState = 0, s_shuffleState = 0, s_beamState = 0;
bool load(Texture* t, int* state, const char* rel, int psm) {
    if (*state == 0)
        *state = textureLoad16(rel, t, psm) ? 1 : -1;
    return *state > 0;
}

struct ColVertex { unsigned int color; float x, y, z; };
struct UvVertex { float u, v; float x, y, z; };

void deathRays(EnderDragon* mob, float a) {
    const float tt = (mob->dragonDeathTime + a) / 200.0f;
    float overDrive = 0;
    if (tt > 0.8f) overDrive = (tt - 0.8f) / 0.2f;
    gen::Random random(432);
    g_renderer.StateSetTextureEnable(false);

    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_FIX, 0, 0xFFFFFFFF);
    g_renderer.StateSetAlphaTestEnable(false);
    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetDepthWrite(false);
    g_renderer.MatrixPush();
    RenderVec3 t = { 0, -1, -2 };
    g_renderer.MatrixTranslateV(&t);
    const int n = (int)((tt + tt * tt) / 2 * 60);
    const unsigned int centre = ((unsigned int)(255 * (1 - overDrive)) << 24) | 0xFFFFFF;
    const unsigned int rim = 0x00FF00FFu;
    for (int i = 0; i < n; i++) {
        g_renderer.MatrixRotateX(random.nextFloat() * 360 * RAD);
        g_renderer.MatrixRotateY(random.nextFloat() * 360 * RAD);
        g_renderer.MatrixRotateZ(random.nextFloat() * 360 * RAD);
        g_renderer.MatrixRotateX(random.nextFloat() * 360 * RAD);
        g_renderer.MatrixRotateY(random.nextFloat() * 360 * RAD);
        g_renderer.MatrixRotateZ((random.nextFloat() * 360 + tt * 90) * RAD);
        const float dist = random.nextFloat() * 20 + 5 + overDrive * 10;
        const float w = random.nextFloat() * 2 + 1 + overDrive * 2;
#if defined(PLATFORM_PS2)

        const int CUTS = 8;
        ColVertex* f = (ColVertex*)g_renderer.FrameAlloc(3 * 2 * (CUTS + 1) * sizeof(ColVertex));
        if (!f) break;
        const float ends[4][2] = { { -0.866f * w, -0.5f * w }, { 0.866f * w, -0.5f * w }, { 0, w }, { -0.866f * w, -0.5f * w } };
        for (int side = 0; side < 3; side++) {
            ColVertex* v = f + side * 2 * (CUTS + 1);
            for (int c = 0; c <= CUTS; c++) {
                const float k = (float)c / CUTS, fade = 1 - k;
                const unsigned int col = ((unsigned int)((centre >> 24) * fade) << 24) | 0xFF00FF | ((unsigned int)(255 * fade) << 8);
                v[c * 2]     = { col, ends[side + 1][0] * k, dist * k, ends[side + 1][1] * k };
                v[c * 2 + 1] = { col, ends[side][0] * k, dist * k, ends[side][1] * k };
            }
            g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP, 2 * (CUTS + 1), v, Renderer::VERTEX_TYPE_PC);
        }
#else
        ColVertex* f = (ColVertex*)g_renderer.FrameAlloc(5 * sizeof(ColVertex));
        if (!f) break;
        f[0] = { centre, 0, 0, 0 };
        f[1] = { rim, -0.866f * w, dist, -0.5f * w };
        f[2] = { rim, +0.866f * w, dist, -0.5f * w };
        f[3] = { rim, 0, dist, 1 * w };
        f[4] = { rim, -0.866f * w, dist, -0.5f * w };
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_FAN, 5, f, Renderer::VERTEX_TYPE_PC);
#endif
    }
    g_renderer.MatrixPop();
    g_renderer.StateSetDepthWrite(true);
    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetTextureEnable(true);
    g_renderer.StateSetAlphaTestEnable(true);
}

float s_beamRot = 0.0f;
void healingBeam(EnderDragon* mob, EnderCrystal* crystal, float x, float y, float z, float a) {
    if (!load(&s_beam, &s_beamState, "data/images/mob/enderdragon/beam.png", TEX_FMT_8888)) return;
    const float tt = crystal->time + a;
    float hh = sinf(tt * 0.2f) / 2 + 0.5f;
    hh = (hh * hh + hh) * 0.2f;
    const float xd = crystal->x - mob->x - (mob->xo - mob->x) * (1 - a);
    const float yd = hh + crystal->y - 1 - mob->y - (mob->yo - mob->y) * (1 - a);
    const float zd = crystal->z - mob->z - (mob->zo - mob->z) * (1 - a);
    const float sdd = sqrtf(xd * xd + zd * zd);
    const float dd = sqrtf(xd * xd + yd * yd + zd * zd);

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();
    RenderVec3 t = { x - g_relBaseX, y + 2 - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&t);
    g_renderer.MatrixRotateY((-atan2f(zd, xd) * 180.0f / PI - 90.0f) * RAD);
    g_renderer.MatrixRotateX((-atan2f(sdd, yd) * 180.0f / PI - 90.0f) * RAD);
    g_renderer.MatrixRotateZ(s_beamRot * RAD);
    s_beamRot += 0.5f;
    if (s_beamRot >= 360.0f) s_beamRot = 0.0f;

    g_renderer.StateSetFaceCull(false);
    g_renderer.StateSetBlendEnable(true);
    g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_FIX, 0, 0xFFFFFFFF);
    textureBind(&s_beam);
    g_renderer.StateSetTextureWrap(false);
    g_renderer.StateSetColour(0xFFFFFFFFu);

    const float v0 = 0 - (mob->tickCount % 200 + a) * 0.005f;
    const float v1 = dd / 32.0f + v0;
    const int steps = 8;
    UvVertex* s = (UvVertex*)g_renderer.FrameAlloc((steps + 1) * 2 * sizeof(UvVertex));
    if (s) {
        for (int i = 0; i <= steps; i++) {
            const float sn = sinf(i % steps * PI * 2 / steps) * 0.75f;
            const float cs = cosf(i % steps * PI * 2 / steps) * 0.75f;
            const float u = i % steps * 1.0f / steps;
            s[i * 2]     = { u, v1, sn * 0.2f, cs * 0.2f, 0 };
            s[i * 2 + 1] = { u, v0, sn, cs, dd };
        }
        g_renderer.DrawVertices(Renderer::PRIMITIVE_TYPE_TRIANGLE_STRIP, (steps + 1) * 2, s, Renderer::VERTEX_TYPE_PT);
    }
    g_renderer.StateSetTextureWrap(true);
    g_renderer.StateSetBlendEnable(false);
    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();
}
}

EnderDragonRenderer::EnderDragonRenderer() { shadowRadius = 0.5f; shadowStrength = 1.0f; }

#if defined(PLATFORM_PS2)

static int s_dissolved = 0;
static void dissolveSkin(int deathTime) {
    if (deathTime < s_dissolved) { textureFree(&s_ender); s_enderState = 0; s_dissolved = 0; return; }
    if (deathTime == s_dissolved ||
        !load(&s_shuffle, &s_shuffleState, "data/images/mob/enderdragon/shuffle.png", TEX_FMT_8888)) return;
    s_dissolved = deathTime;
    const unsigned int gone = (unsigned int)(deathTime / 200.0f * 255);
    unsigned short* skin = (unsigned short*)s_ender.data;
    const unsigned int* mask = (const unsigned int*)s_shuffle.data;
    const int n = s_ender.texW * s_ender.texH;
    for (int i = 0; i < n; i++) if ((mask[i] >> 24) <= gone) skin[i] &= 0x7FFF;
    dcacheFlush(skin, n * 2);
}
#endif

void EnderDragonRenderer::render(Entity* e, float x, float y, float z, float, float a) {
    EnderDragon* mob = (EnderDragon*)e;
#if defined(PLATFORM_PS2)
    if (s_enderState > 0) dissolveSkin(mob->dragonDeathTime);
#endif
    if (!load(&s_ender, &s_enderState, "data/images/mob/enderdragon/ender.png", TEX_FMT_5551)) return;
    build();

    const unsigned int col = lightColorAt(&g_world, Mth::floor(x), Mth::floor(y), Mth::floor(z));

    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();

    g_renderer.StateSetFaceCull(true);
    g_renderer.StateSetFrontFaceCCW(true);
    RenderVec3 tr = { x - g_relBaseX, y - g_relBaseY, z - g_relBaseZ };
    g_renderer.MatrixTranslateV(&tr);

    {
        float lp[3];
        mob->getLatencyPos(lp, 7, a);
        const float yr = lp[0];
        const float rot2 = mob->getTilt(a);
        g_renderer.MatrixRotateY(-yr * RAD);
        g_renderer.MatrixRotateX(rot2 * RAD);
        RenderVec3 t = { 0, 0, 1 };
        g_renderer.MatrixTranslateV(&t);
        if (mob->deathTime > 0) {
            float fall = (mob->deathTime + a - 1) / 20.0f * 1.6f;
            fall = sqrtf(fall);
            if (fall > 1) fall = 1;
            g_renderer.MatrixRotateZ(fall * 90 * RAD);
        }
    }
    RenderVec3 flip = { -1, -1, 1 };
    g_renderer.MatrixScaleV(&flip);
    RenderVec3 down = { 0, -24 / 16.0f - 0.125f / 16.0f, 0 };
    g_renderer.MatrixTranslateV(&down);
    g_renderer.StateSetAlphaTestEnable(true);

    bool equal = false;
#if !defined(PLATFORM_PS2)
    if (mob->dragonDeathTime > 0 &&
        load(&s_shuffle, &s_shuffleState, "data/images/mob/enderdragon/shuffle.png", TEX_FMT_8888)) {
        const float tt = mob->dragonDeathTime / 200.0f;
        g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, (int)(tt * 255), 0xFF);
        textureBind(&s_shuffle);
        s_flat = false; s_col = col;
        modelRender(mob, a);
        g_renderer.StateSetAlphaFunc(Renderer::CMP_GREATER, (int)(0.1f * 255), 0xFF);
        g_renderer.StateSetDepthFunc(Renderer::CMP_EQUAL);
        equal = true;
    }
#endif
    textureBind(&s_ender);
    s_flat = false; s_col = col;
    modelRender(mob, a);
    if (mob->hurtTime > 0) {
        g_renderer.StateSetDepthFunc(Renderer::CMP_EQUAL);
        g_renderer.StateSetTextureEnable(false);
        g_renderer.StateSetBlendEnable(true);
        g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        g_renderer.StateSetColour(0x800000FFu);
        s_flat = true;
        modelRender(mob, a);
        g_renderer.StateSetTextureEnable(true);
        g_renderer.StateSetBlendEnable(false);
        g_renderer.StateSetDepthFunc(Renderer::CMP_GEQUAL);
    }
    if (equal) g_renderer.StateSetDepthFunc(Renderer::CMP_GEQUAL);

    if (load(&s_eyes, &s_eyesState, "data/images/mob/enderdragon/ender_eyes.png", TEX_FMT_5650)) {
        textureBind(&s_eyes);
        g_renderer.StateSetBlendEnable(true);
        g_renderer.StateSetBlendFunc(Renderer::BLEND_FIX, Renderer::BLEND_FIX, 0xFFFFFFFF, 0xFFFFFFFF);
        g_renderer.StateSetDepthFunc(Renderer::CMP_EQUAL);
        g_renderer.StateSetColour(0xFFFFFFFFu);
        s_flat = true;
        modelRender(mob, a);
        g_renderer.StateSetDepthFunc(Renderer::CMP_GEQUAL);
        g_renderer.StateSetBlendEnable(false);
    }

    if (mob->dragonDeathTime > 0) { deathRays(mob, a); g_renderer.StateSetFaceCull(true); }

    if (mob->hurtTime > 0) {
        const unsigned int br = col & 0xFF;
        g_renderer.StateSetTextureEnable(false);
        g_renderer.StateSetAlphaTestEnable(false);
        g_renderer.StateSetBlendEnable(true);
        g_renderer.StateSetBlendFunc(Renderer::BLEND_SRC_ALPHA, Renderer::BLEND_ONE_MINUS_SRC_ALPHA);
        g_renderer.StateSetDepthFunc(Renderer::CMP_EQUAL);
        g_renderer.StateSetColour(0x66000000u | br);
        s_flat = true;
        modelRender(mob, a);
        g_renderer.StateSetDepthFunc(Renderer::CMP_GEQUAL);
        g_renderer.StateSetBlendEnable(false);
        g_renderer.StateSetAlphaTestEnable(true);
        g_renderer.StateSetTextureEnable(true);
    }
    g_renderer.StateSetColour(0xFFFFFFFFu);
    g_renderer.StateSetFaceCull(true);
    g_renderer.MatrixPop();

    Entity* c = mob->getNearestCrystal();
    if (c && c->getEntityTypeId() == EntityTypes::IdEnderCrystal) healingBeam(mob, (EnderCrystal*)c, x, y, z, a);
}

void enderDragonRendererFree() {
    textureFree(&s_ender);   s_enderState = 0;
#if defined(PLATFORM_PS2)
    s_dissolved = 0;
#endif
    textureFree(&s_eyes);    s_eyesState = 0;
    textureFree(&s_shuffle); s_shuffleState = 0;
    textureFree(&s_beam);    s_beamState = 0;
}
