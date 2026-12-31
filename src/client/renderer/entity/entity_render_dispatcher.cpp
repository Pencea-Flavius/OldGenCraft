#include "render/render_manager.h"
#include "client/renderer/entity/lightning_bolt_renderer.h"
#include "client/renderer/entity/entity_render_dispatcher.h"
#include "world/level/world.h"
#include "client/renderer/level/frustum.h"

extern World g_world;
#include "client/renderer/entity/entity_renderer.h"
#include "client/renderer/entity/painting_renderer.h"
#include "client/renderer/entity/item_frame_renderer.h"
#include "client/renderer/entity/fishing_hook_renderer.h"
#include "client/renderer/entity/experience_orb_renderer.h"
#include "client/renderer/entity/enderman_renderer.h"
#include "client/renderer/entity/arrow_renderer.h"
#include "client/renderer/entity/falling_tile_renderer.h"
#include "client/renderer/entity/primed_tnt_renderer.h"
#include "client/renderer/entity/minecart_renderer.h"
#include "client/renderer/entity/boat_renderer.h"
#include "client/renderer/entity/squid_renderer.h"
#include "client/renderer/entity/wolf_renderer.h"
#include "client/renderer/entity/ozelot_renderer.h"
#include "client/renderer/entity/snow_man_renderer.h"
#include "client/renderer/entity/villager_golem_renderer.h"
#include "client/renderer/entity/villager_renderer.h"
#include "client/renderer/entity/slime_renderer.h"
#include "client/renderer/entity/ghast_renderer.h"
#include "client/renderer/entity/blaze_renderer.h"
#include "client/renderer/entity/lava_slime_renderer.h"
#include "client/renderer/entity/fireball_renderer.h"
#include "client/renderer/entity/item_renderer.h"
#include "client/renderer/entity/throwable_renderer.h"
#include "client/renderer/entity/pig_renderer.h"
#include "client/renderer/entity/cow_renderer.h"
#include "client/renderer/entity/chicken_renderer.h"
#include "client/renderer/entity/sheep_renderer.h"
#include "client/renderer/entity/humanoid_renderer.h"
#include "world/item/item.h"
#include "client/renderer/entity/creeper_renderer.h"
#include "client/renderer/entity/spider_renderer.h"
#include "client/renderer/entity/silverfish_renderer.h"
#include "client/renderer/entity/tripod_camera_renderer.h"
#include "client/renderer/entity/ender_crystal_renderer.h"
#include "client/renderer/entity/ender_dragon_renderer.h"
#include "client/renderer/entity/bat_renderer.h"
#include "client/renderer/entity/witch_renderer.h"
#include "client/renderer/entity/wither_renderer.h"
#include "world/entity/entity.h"
#include "world/entity/local_player.h"
#include "world/entity/tripod_camera.h"
#include "world/level/level.h"
#include <cstring>
#include "util/prof.h"

EntityRenderDispatcher::EntityRenderDispatcher() {
    memset(_renderers, 0, sizeof(_renderers));
    assign(ER_PAINTING_RENDERER, new PaintingRenderer());
    assign(ER_ITEM_FRAME_RENDERER, new ItemFrameRenderer());
    assign(ER_ENDERMAN_RENDERER, new EndermanRenderer());
    assign(ER_FISHING_HOOK_RENDERER, new FishingHookRenderer());
    assign(ER_EXPERIENCE_ORB_RENDERER, new ExperienceOrbRenderer());
    assign(ER_TRIPODCAMERA_RENDERER, new TripodCameraRenderer());
    assign(ER_ARROW_RENDERER, new ArrowRenderer());
    assign(ER_FALLINGTILE_RENDERER, new FallingTileRenderer());
    assign(ER_TNT_RENDERER, new PrimedTntRenderer());
    assign(ER_MINECART_RENDERER, new MinecartRenderer());
    assign(ER_BOAT_RENDERER, new BoatRenderer());
    assign(ER_SQUID_RENDERER, new SquidRenderer());

    assign(ER_WOLF_RENDERER, new WolfRenderer());
    assign(ER_OZELOT_RENDERER, new OzelotRenderer());
    assign(ER_SNOWMAN_RENDERER, new SnowManRenderer());
    assign(ER_VILLAGER_GOLEM_RENDERER, new VillagerGolemRenderer());
    assign(ER_VILLAGER_RENDERER, new VillagerRenderer());
    assign(ER_SLIME_RENDERER, new SlimeRenderer());
    assign(ER_GHAST_RENDERER, new GhastRenderer());
    assign(ER_BLAZE_RENDERER, new BlazeRenderer());
    assign(ER_LAVASLIME_RENDERER, new LavaSlimeRenderer());

    assign(ER_MUSHROOMCOW_RENDERER, new CowRenderer("data/images/mob/redcow.png", true));

    assign(ER_FIREBALL_RENDERER, new FireballRenderer(2.0f));
    assign(ER_ENDER_CRYSTAL_RENDERER, new EnderCrystalRenderer());
    assign(ER_ENDER_DRAGON_RENDERER, new EnderDragonRenderer());
    assign(ER_SMALL_FIREBALL_RENDERER, new FireballRenderer(0.5f));
    assign(ER_LIGHTNING_RENDERER, new LightningBoltRenderer());
    assign(ER_ITEM_RENDERER, new ItemRenderer());

    assign(ER_SNOWBALL_RENDERER, new ItemSpriteRenderer());
    assign(ER_THROWNEGG_RENDERER, new ItemSpriteRenderer());
    assign(ER_PIG_RENDERER, new PigRenderer());
    assign(ER_COW_RENDERER, new CowRenderer());
    assign(ER_CHICKEN_RENDERER, new ChickenRenderer());
    assign(ER_SHEEP_RENDERER, new SheepRenderer());

    assign(ER_ZOMBIE_RENDERER,    new HumanoidRenderer("data/images/mob/zombie.png"));
    assign(ER_SKELETON_RENDERER,  new HumanoidRenderer("data/images/mob/skeleton.png", true));
    assign(ER_PIGZOMBIE_RENDERER, new HumanoidRenderer("data/images/mob/pigzombie.png"));
    assign(ER_CREEPER_RENDERER,   new CreeperRenderer());
    assign(ER_SPIDER_RENDERER,    new SpiderRenderer());
    assign(ER_SILVERFISH_RENDERER, new SilverfishRenderer());

    assign(ER_BAT_RENDERER, new BatRenderer());
    assign(ER_WITCH_RENDERER, new WitchRenderer());
    assign(ER_WITHER_SKELETON_RENDERER, new HumanoidRenderer("data/images/mob/skeleton_wither.png", true, 1.2f));
    assign(ER_WITHER_BOSS_RENDERER, new WitherRenderer());
    assign(ER_WITHER_SKULL_RENDERER, new WitherSkullRenderer());
    for (int i = 0; i < MAX_RENDERERS; i++)
        if (_renderers[i]) _renderers[i]->init(this);
}

void EntityRenderDispatcher::assign(EntityRendererId id, EntityRenderer* r) {
    if ((int)id >= 0 && (int)id < MAX_RENDERERS) _renderers[id] = r;
}

EntityRenderDispatcher* EntityRenderDispatcher::getInstance() {
    static EntityRenderDispatcher instance;
    return &instance;
}

EntityRenderer* EntityRenderDispatcher::getRenderer(Entity* entity) {
    EntityRendererId id = entity->entityRendererId;
    if (id == ER_QUERY_RENDERER) id = entity->queryEntityRenderer();
    if ((int)id < 0 || (int)id >= MAX_RENDERERS) return 0;
    return _renderers[id];
}

void EntityRenderDispatcher::render(Entity* e, float a) {
    float x = e->xOld + (e->x - e->xOld) * a;
    float y = e->yOld + (e->y - e->yOld) * a;
    float z = e->zOld + (e->z - e->zOld) * a;
    float r = e->yRotO + (e->yRot - e->yRotO) * a;
    EntityRenderer* renderer = getRenderer(e);
    if (renderer) {
        unsigned int t0 = profNow();
        renderer->render(e, x, y, z, r, a);
        unsigned int t1 = profNow();
        renderer->postRender(e, x, y, z, a);
        profRenderPart(PMR_RENDER, t1 - t0);
        profRenderPart(PMR_SHADOW, profNow() - t1);
    }
}

void EntityRenderDispatcher::renderModelOnly(Entity* e, float a) {
    float x = e->xOld + (e->x - e->xOld) * a;
    float y = e->yOld + (e->y - e->yOld) * a;
    float z = e->zOld + (e->z - e->zOld) * a;
    float r = e->yRotO + (e->yRot - e->yRotO) * a;
    if (EntityRenderer* renderer = getRenderer(e)) renderer->render(e, x, y, z, r, a);
}

void EntityRenderDispatcher::renderAll(Level* level, float a) {
    if (!level) return;

    extern float g_viewDist;
    const float entDist = (g_viewDist <= 16.0f) ? 16.0f : 32.0f;
    float entDist2 = entDist * entDist;
    profAdd(PROFC_ENTLIST, (int)level->entities.size());
    for (size_t i = 0; i < level->entities.size(); i++) {
        Entity* e = level->entities[i];
        if (!e || e->removed) continue;

        if (g_photoPending && e == g_photoCamera) continue;
        if (e->shouldAlwaysRender()) {
            if (e->shouldRender(0, 0, 0)) render(e, a);
            continue;
        }

        if (!worldColumnDrawn(&g_world, e->x, e->z)) continue;
        if (level->player) {
            float dx = e->x - level->player->x, dy = e->y - level->player->y, dz = e->z - level->player->z;
            if (dx * dx + dy * dy + dz * dz > entDist2 && !mobSeenToTheEdge(e)) continue;
            if (!e->shouldRender(level->player->x, level->player->y, level->player->z)) continue;
        }

        const AABB& b = e->bb;
        if (!boxInFrustum(b.x0 - 1, b.y0 - 1, b.z0 - 1, b.x1 + 1, b.y1 + 1, b.z1 + 1)) continue;
        profAdd(PROFC_ENTDRAWN, 1);
        const unsigned int profT0 = profNow();
        render(e, a);
        profEntityRenderAdd(e->getEntityTypeId(), profNow() - profT0);
    }
}
