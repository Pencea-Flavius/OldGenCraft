
#include "render/render_manager.h"
#include "client/renderer/tileentity/tile_entity_renderer.h"
#include "client/renderer/entity/entity_render_dispatcher.h"
#include "client/renderer/entity/entity_renderer.h"
#include "client/renderer/entity/mob_model.h"
#include "world/level/tile/entity/mob_spawner_tile_entity.h"
#include "world/level/level.h"
#include "world/level/chunk/chunk.h"
#include "world/entity/mob.h"
#include "world/entity/mob_factory.h"
#include "world/entity/entity_types.h"

namespace {
const int MAX_TYPES = 128;
Mob* s_display[MAX_TYPES];

Mob* displayEntity(Level* level, int type) {
    if (type <= 0 || type >= MAX_TYPES) return 0;
    if (!s_display[type]) {
        {
            Entity::HeapAllocScope heap;
            s_display[type] = MobFactory::createMob(type, level);
        }
        if (!s_display[type]) return 0;

        Mob* m = s_display[type];
        m->moveTo(0, 0, 0, 0, 0);
        m->xOld = m->x; m->yOld = m->y; m->zOld = m->z;
        m->yRotO = m->yRot;
        m->yBodyRot = m->yBodyRotO = 0;
        m->yHeadRot = m->yHeadRotO = 0;
    }
    return s_display[type];
}
}

void mobSpawnerRendererFree() {
    for (int i = 0; i < MAX_TYPES; i++) {
        delete s_display[i];
        s_display[i] = 0;
    }
}

void renderMobSpawner(MobSpawnerTileEntity* spawner, float a) {
    if (spawner->getEntityId().empty()) return;

    static const signed char kN[6][3] = { {-1,0,0}, {1,0,0}, {0,-1,0}, {0,1,0}, {0,0,-1}, {0,0,1} };
    int closed = 0;
    for (; closed < 6; closed++) {
        const int t = spawner->level->getTile(spawner->x + kN[closed][0], spawner->y + kN[closed][1], spawner->z + kN[closed][2]);
        if (t != BLOCK_MOB_SPAWNER && !isOpaque((unsigned char)t)) break;
    }
    if (closed == 6) return;
    Mob* e = displayEntity(spawner->level, spawner->getEntityType());
    if (!e) return;

    const float DEG = 3.14159265f / 180.0f;
    g_renderer.MatrixMode(Renderer::MATRIX_MODE_MODEL);
    g_renderer.MatrixPush();
    g_renderer.MatrixSetIdentity();

    RenderVec3 t0 = { spawner->x + 0.5f - g_relBaseX, spawner->y - g_relBaseY, spawner->z + 0.5f - g_relBaseZ };
    g_renderer.MatrixTranslateV(&t0);
    {
        float s = 7 / 16.0f;
        RenderVec3 t1 = { 0, 0.4f, 0 };
        g_renderer.MatrixTranslateV(&t1);
        g_renderer.MatrixRotateY((spawner->oSpin + (spawner->spin - spawner->oSpin) * a) * 10 * DEG);
        g_renderer.MatrixRotateX(-30 * DEG);
        RenderVec3 t2 = { 0, -0.4f, 0 };
        g_renderer.MatrixTranslateV(&t2);
        RenderVec3 sc = { s, s, s };
        g_renderer.MatrixScaleV(&sc);
    }
    RenderMatrix outer;
    g_renderer.MatrixGet(outer.m);
    g_renderer.MatrixPop();

    g_mobRenderOverride.active = true;
    for (int i = 0; i < 16; i++) g_mobRenderOverride.outer[i] = ((const float*)&outer)[i];
    g_mobRenderOverride.light = tileEntityLightColor(spawner->level, spawner->x, spawner->y, spawner->z);
    EntityRenderDispatcher::getInstance()->renderModelOnly(e, a);
    g_mobRenderOverride.active = false;
}
