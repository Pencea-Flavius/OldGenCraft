
#include "world/entity/minecart.h"
#include "platform/audio/sound.h"
#include "client/gamemode/gamemode.h"
#include "client/renderer/particle.h"
#include "world/entity/entity_types.h"
#include "world/entity/item_entity.h"
#include "world/entity/local_player.h"
#include "world/inventory/inventory.h"
#include "world/level/game_options.h"
#include "world/level/level.h"
#include "world/level/world.h"
#include "world/level/tile/entity/hopper_tile_entity.h"
#include "world/level/tile/rail_tile.h"
#include "world/level/tile/tile_gui_hooks.h"
#include "world/item/item.h"
#include "util/mth.h"
#include "nbt/compound_tag.h"
#include "nbt/list_tag.h"
#include <cmath>

Minecart::Minecart(Level* level)
    : super(level), Container(ContainerType::CONTAINER),
      items(9 * 3, 0, ContainerType::CONTAINER, false) { init(); }

Minecart::Minecart(Level* level, float px, float py, float pz, int type)
    : super(level), Container(ContainerType::CONTAINER),
      items(9 * 3, 0, ContainerType::CONTAINER, false) {
    init();

    setPos(px, py, pz);

    xo = xOld = x; yo = yOld = y; zo = zOld = z;
    xd = yd = zd = 0.0f;
    this->type = type;
}

void Minecart::init() {
    setSize(0.98f, 0.7f);
    heightOffset = bbHeight / 2.0f;
    entityRendererId = ER_MINECART_RENDERER;
    blocksBuilding = true;

    makeStepSound = false;
    damage = 0.0f; hurtTime = 0; hurtDir = 1; flipped = false; pushedCartThisTick = false;
    type = fuel = 0;
    xPush = zPush = 0.0f;
    fuelLit = false;
    fuse = -1;
}

Minecart::~Minecart() { if (counted) HopperTileEntity::count--; }

int Minecart::getEntityTypeId() const { return EntityTypes::IdMinecart; }
EntityRendererId Minecart::queryEntityRenderer() { return ER_MINECART_RENDERER; }

bool Minecart::interact() {
    LocalPlayer* player = level ? level->player : 0;
    if (!player) return false;
    if (type == RIDEABLE) {

        Entity* p = (Entity*)player;
        if (rider == p) { p->ride(0); return true; }
        if (rider && rider != p && rider->isPlayer()) return true;

        if (rider) rider->riding = 0;
        p->ride(this);
    } else if (isContainer()) {
        guiOpenContainer(this);
    } else if (type == FURNACE) {
        ItemInstance* selected = player->inventory->getSelected();
        if (selected && !selected->isNull() && selected->id == ITEM_COAL) {

            player->inventory->consumeSelected();
            fuel += 20 * 180;
        }
        xPush = x - player->x;
        zPush = z - player->z;
    }
    return true;
}

bool Minecart::stillValid(Player* player) {
    if (removed) return false;
    if (player->distanceToSqr(this) > 8 * 8) return false;
    return true;
}

bool Minecart::hurt(const DamageSource& source, int amount) {
    if (removed) return false;
    hurtDir = -hurtDir;
    hurtTime = 10;
    markHurt();

    if (rider && rider == source.getEntity()) amount += 1;
    Entity* by = source.getEntity();
    if (by && by->isPlayer() && g_gameMode && g_gameMode->isCreative()) damage = 100.0f;
    damage += amount * 10.0f;
    if (damage <= 40.0f) return true;

    if (rider) rider->ride(0);

    if (type == TNT && gameOption(HOST_TNT)) {
        const float speed2 = xd * xd + zd * zd;
        const bool byBlast = &source == &DamageSource::explosion || &source == &DamageSource::controlledExplosion;
        if (source.isFire() || byBlast || speed2 >= 0.01f) { if (blast < 0.0f) blast = speed2; return true; }
    }
    remove();

    spawnAtLocation(ITEM_MINECART, 1);
    if (type == CHEST) {

        spawnAtLocation(BLOCK_CHEST, 1);
    } else if (type == FURNACE) {
        spawnAtLocation(BLOCK_FURNACE, 1);
    } else if (type == TNT) {
        spawnAtLocation(BLOCK_TNT, 1);
    } else if (type == HOPPER) {
        spawnAtLocation(BLOCK_HOPPER, 1);
    }
    return true;
}

void Minecart::ignite() {
    if (!gameOption(HOST_TNT)) return;
    fuse = 80;
    level->playSound(this, "random.fuse", 1.0f, 1.0f);
}

void Minecart::explode(float speed2) {
    float speed = sqrtf(speed2);
    if (speed > 5.0f) speed = 5.0f;
    const float r = 4.0f + sharedRandom.nextFloat() * 1.5f * speed;
    remove();
    worldExplode(level->w, x, y, z, r, isInWaterQuiet(), false, this);
}

void Minecart::causeFallDamage(float distance) {
    if (type == TNT && gameOption(HOST_TNT) && distance >= 3.0f && !removed && blast < 0.0f) blast = distance * distance / 100.0f;
    super::causeFallDamage(distance);
}

void Minecart::tickHopper() {
    if (!counted) { counted = true; HopperTileEntity::count++; }
    if (!hopperOn) return;
    if (cooldown > 0 && --cooldown > 0) return;
    const int cx = Mth::floor(x), cy = Mth::floor(y + 1.0f), cz = Mth::floor(z);
    if (srcEpoch != TileEntity::containerEpoch || cx != srcCell[0] || cy != srcCell[1] || cz != srcCell[2]) {
        src = level->findTileEntity(cx, cy, cz);
        if (!hopper::containerOf(src)) src = 0;
        srcEpoch = TileEntity::containerEpoch;
        srcCell[0] = cx; srcCell[1] = cy; srcCell[2] = cz;
        asleep = false;
    }
    if (asleep && modCount == sleepMod && (!src || src->modCount == sleepSrcMod) &&
        hopper::itemMoves == sleepItems && hopper::cartMoves == sleepCarts &&
        fabsf(x - sleepX) + fabsf(y - sleepY) + fabsf(z - sleepZ) < 0.0625f) return;
    asleep = false;

    bool found = false;
    Container* c = hopper::openContainerOf(src);
    if (c) found = hopper::pullOne(c, src, this, 0);
    else if (Minecart* m = hopper::cartAt(level, cx, cy, cz, this)) found = hopper::pullOne(m, 0, this, 0);
    else found = hopper::takeDrop(level, AABB(x, y + 1.0f, z, x + 1.0f, y + 2.0f, z + 1.0f), this, 0);
    if (found) { cooldown = 4; return; }

    if (hopper::takeDrop(level, bb.grow(0.25f, 0.0f, 0.25f), this, 0)) return;

    static EntityList near;
    level->getEntitiesOfType(EntityTypes::IdItemEntity,
                             AABB(bb.x0 - 1.25f, bb.y0 - 1.0f, bb.z0 - 1.25f, x + 2.0f, y + 3.0f, z + 2.0f), near);
    if (!near.empty()) return;

    asleep = true;
    sleepMod = modCount; sleepSrcMod = src ? src->modCount : 0;
    sleepItems = hopper::itemMoves; sleepCarts = hopper::cartMoves;
    sleepX = x; sleepY = y; sleepZ = z;
}

void Minecart::remove() {
    for (int i = 0; i < getContainerSize(); i++) {
        ItemInstance* item = getItem(i);
        if (!item || item->isNull()) continue;
        float xo = sharedRandom.nextFloat() * 0.8f + 0.1f;
        float yo = sharedRandom.nextFloat() * 0.8f + 0.1f;
        float zo = sharedRandom.nextFloat() * 0.8f + 0.1f;
        while (item->count > 0) {
            int count = sharedRandom.nextInt(21) + 10;
            if (count > item->count) count = item->count;
            item->count -= count;
            ItemInstance piece = *item; piece.count = (short)count;
            ItemEntity* itemEntity = new ItemEntity(level, x + xo, y + yo, z + zo, piece);
            float pow = 0.05f;
            itemEntity->xd = sharedRandom.nextGaussian() * pow;
            itemEntity->yd = sharedRandom.nextGaussian() * pow + 0.2f;
            itemEntity->zd = sharedRandom.nextGaussian() * pow;
            level->addEntity(itemEntity);
        }
    }
    super::remove();
}

void Minecart::push(Entity* e) {
    if (!e || e == rider) return;

    if (e->isMob() && !level->isLocalPlayer(e) &&
        e->getEntityTypeId() != EntityTypes::IdVillagerGolem &&
        type == RIDEABLE && xd * xd + zd * zd > 0.01f) {
        if (!rider && !e->riding) e->ride(this);
    }

    float xa = e->x - x, za = e->z - z;
    float dd = xa * xa + za * za;
    if (dd < 0.0001f) return;
    dd = sqrtf(dd);
    xa /= dd; za /= dd;
    float pow = 1.0f / dd;
    if (pow > 1.0f) pow = 1.0f;
    xa *= pow; za *= pow;
    xa *= 0.1f; za *= 0.1f;
    xa *= 1.0f - pushthrough;
    za *= 1.0f - pushthrough;
    xa *= 0.5f; za *= 0.5f;

    if (e->getEntityTypeId() == EntityTypes::IdMinecart) {
        float xo2 = e->x - x, zo2 = e->z - z;

        float dl = sqrtf(xo2 * xo2 + zo2 * zo2);
        float dirX = dl > 0.0f ? xo2 / dl : 0.0f, dirZ = dl > 0.0f ? zo2 / dl : 0.0f;
        const float r = yRot * (3.14159265f / 180.0f);
        float dot = fabsf(dirX * cosf(r) + dirZ * sinf(r));
        if (dot < 0.8f) return;

        float xdd = e->xd + xd, zdd = e->zd + zd;

        Minecart* cart = (Minecart*)e;
        if (cart->type == FURNACE && type != FURNACE) {
            xd *= 0.2f; zd *= 0.2f;
            Entity::push(e->xd - xa, 0.0f, e->zd - za);
            e->xd *= 0.95f; e->zd *= 0.95f;
            pushedCartThisTick = true;
        } else if (cart->type != FURNACE && type == FURNACE) {
            e->xd *= 0.2f; e->zd *= 0.2f;
            e->push(xd + xa, 0.0f, zd + za);
            xd *= 0.95f; zd *= 0.95f;
            pushedCartThisTick = true;
        } else {
            xdd /= 2; zdd /= 2;
            xd *= 0.2f; zd *= 0.2f;
            Entity::push(xdd - xa, 0.0f, zdd - za);
            e->xd *= 0.2f; e->zd *= 0.2f;
            e->push(xdd + xa, 0.0f, zdd + za);
            pushedCartThisTick = true;

            float modifier = 1.0f;
            if (fabsf(xo2) < 1 && fabsf(zo2) < 1) modifier += 1 - ((fabsf(xo2) + fabsf(zo2)) / 2);
            e->xd /= modifier;
            e->zd /= modifier;
            if (!(xd == xd)) xd = 0;
            if (!(zd == zd)) zd = 0;
            if (!(e->xd == e->xd)) e->xd = 0;
            if (!(e->zd == e->zd)) e->zd = 0;
        }
    } else {
        Entity::push(-xa, 0.0f, -za);
        e->push(xa / 4, 0.0f, za / 4);
    }
}

bool Minecart::railPos(float px, float py, float pz, float* out) {
    World* w = level->w;
    int xt = Mth::floor(px), yt = Mth::floor(py), zt = Mth::floor(pz);
    if (isRail(worldBlock(w, xt, yt - 1, zt))) yt--;

    unsigned char id = worldBlock(w, xt, yt, zt);
    if (!isRail(id)) return false;
    int data = railDir(id, worldData(w, xt, yt, zt));

    float py2 = (float)yt;
    if (data >= 2 && data <= 5) py2 = (float)(yt + 1);

    int ex[2][3];
    RailShape::exits(data, ex);

    float x0 = xt + 0.5f + ex[0][0] * 0.5f;
    float y0 = yt + 0.5f + ex[0][1] * 0.5f;
    float z0 = zt + 0.5f + ex[0][2] * 0.5f;
    float x1 = xt + 0.5f + ex[1][0] * 0.5f;
    float y1 = yt + 0.5f + ex[1][1] * 0.5f;
    float z1 = zt + 0.5f + ex[1][2] * 0.5f;

    float xD = x1 - x0, yD = (y1 - y0) * 2.0f, zD = z1 - z0;
    float progress;
    if (xD == 0.0f)      { px = xt + 0.5f; progress = pz - zt; }
    else if (zD == 0.0f) { pz = zt + 0.5f; progress = px - xt; }
    else                 { progress = ((px - x0) * xD + (pz - z0) * zD) * 2.0f; }

    (void)py2;
    out[0] = x0 + xD * progress;
    out[1] = y0 + yD * progress;
    out[2] = z0 + zD * progress;
    if (yD < 0.0f) out[1] += 1.0f;
    if (yD > 0.0f) out[1] += 0.5f;
    return true;
}

bool Minecart::railPosOffs(float px, float py, float pz, float offs, float* out) {
    World* w = level->w;
    int xt = Mth::floor(px), yt = Mth::floor(py), zt = Mth::floor(pz);
    if (isRail(worldBlock(w, xt, yt - 1, zt))) yt--;

    unsigned char id = worldBlock(w, xt, yt, zt);
    if (!isRail(id)) return false;
    int data = railDir(id, worldData(w, xt, yt, zt));

    float ny = (float)yt;
    if (data >= 2 && data <= 5) ny = (float)(yt + 1);

    int ex[2][3];
    RailShape::exits(data, ex);
    float xD = (float)(ex[1][0] - ex[0][0]);
    float zD = (float)(ex[1][2] - ex[0][2]);
    float dd = sqrtf(xD * xD + zD * zD);
    xD /= dd; zD /= dd;
    px += xD * offs;
    pz += zD * offs;

    if (ex[0][1] != 0 && Mth::floor(px) - xt == ex[0][0] && Mth::floor(pz) - zt == ex[0][2])
        ny += ex[0][1];
    else if (ex[1][1] != 0 && Mth::floor(px) - xt == ex[1][0] && Mth::floor(pz) - zt == ex[1][2])
        ny += ex[1][1];

    return railPos(px, ny, pz, out);
}

static float s_rumble, s_rumblePitch, s_rush;

static void cartSound(Minecart* c, Level* level) {
    const float speed = sqrtf(c->xd * c->xd + c->zd * c->zd);
    if (speed < 0.01f) { c->rumblePitch = 0.0f; return; }
    c->rumblePitch += 0.0025f;
    if (c->rumblePitch > 1.0f) c->rumblePitch = 1.0f;
    const LocalPlayer* p = level->nearestPlayer(c->x, c->y, c->z);
    if (!p) return;
    const float v = (speed > 4.0f ? 4.0f : speed) / 4.0f;
    const float dx = c->x - p->x, dy = c->y - p->y, dz = c->z - p->z;
    const float near = soundAttenuate(dx * dx + dy * dy + dz * dz, (v * 2.0f > 1.0f ? 1.0f : v * 2.0f) * 0.7f);
    if (near > s_rumble) { s_rumble = near; s_rumblePitch = c->rumblePitch; }
    if (c->rider && level->isLocalPlayer(c->rider)) s_rush = v * 0.75f;
}

void Minecart::soundTick() {
    static bool on = false;
    const bool want = s_rumble > 0.0f || s_rush > 0.0f;
    if (want || on) {
        soundLoop("minecart.base", s_rumble, s_rumblePitch);
        soundLoop("minecart.inside", s_rush, 1.0f);
    }
    on = want;
    s_rumble = s_rush = 0.0f;
}

void Minecart::tick() {
    cartSound(this, level);
    World* w = level->w;

    xOld = x; yOld = y; zOld = z;
    yRotO = yRot; xRotO = xRot;
    if (isContainer()) hopper::announceCart(bb, hopperKey);
    if (type == TNT) {
        if (blast >= 0.0f) { explode(blast); return; }
        if (fuse > 0) {
            fuse--;
            particlesSmoke(x, y + 0.5f, z);
        } else if (fuse == 0) {
            explode(xd * xd + zd * zd);
            return;
        }
    }

    for (int pass = 0; pass < 2; pass++) {
    if (hurtTime > 0) hurtTime--;
    if (damage > 0.0f) damage -= 1.0f;
    if (y < -64.0f) outOfWorld();

    if (hasFuel() && sharedRandom.nextInt(4) == 0)
        particlesLargeSmoke(x, y + 0.8f, z);

    xo = x; yo = y; zo = z;
    yd -= 0.04f;

    int xt = Mth::floor(x), yt = Mth::floor(y), zt = Mth::floor(z);
    if (isRail(worldBlock(w, xt, yt - 1, zt))) yt--;

    const float MAXSPEED = 0.4f;
    const float SLIDE    = 1.0f / 128.0f;

    unsigned char tileId = worldBlock(w, xt, yt, zt);
    if (isRail(tileId)) {
        fallDistance = 0.0f;
        float oldPos[3];
        bool haveOld = railPos(x, y, z, oldPos);

        int data = railDir(tileId, worldData(w, xt, yt, zt));
        y = (float)yt;

        bool powerTrack = false, haltTrack = false;
        if (tileId == BLOCK_GOLDEN_RAIL) {
            powerTrack = (worldData(w, xt, yt, zt) & 8) != 0;
            haltTrack = !powerTrack;
        }

        if (data >= 2 && data <= 5) y = (float)(yt + 1);

        if (data == 2) xd -= SLIDE;
        if (data == 3) xd += SLIDE;
        if (data == 4) zd += SLIDE;
        if (data == 5) zd -= SLIDE;

        int ex[2][3];
        RailShape::exits(data, ex);

        float xD = (float)(ex[1][0] - ex[0][0]);
        float zD = (float)(ex[1][2] - ex[0][2]);
        float dd = sqrtf(xD * xD + zD * zD);

        if (xd * xD + zd * zD < 0.0f) { xD = -xD; zD = -zD; }
        float pow = sqrtf(xd * xd + zd * zd);
        xd = pow * xD / dd;
        zd = pow * zD / dd;

        if (rider) {
            float riderDist = rider->xd * rider->xd + rider->zd * rider->zd;
            float ownDist = xd * xd + zd * zd;
            if (riderDist > 0.0001f && ownDist < 0.01f) {
                xd += rider->xd * 0.1f;
                zd += rider->zd * 0.1f;
                haltTrack = false;
            }
        }

        if (haltTrack) {
            float speedLength = sqrtf(xd * xd + zd * zd);
            if (speedLength < 0.03f) { xd *= 0; yd *= 0; zd *= 0; }
            else                     { xd *= 0.5f; yd *= 0; zd *= 0.5f; }
        }

        float progress = 0.0f;
        float x0 = xt + 0.5f + ex[0][0] * 0.5f;
        float z0 = zt + 0.5f + ex[0][2] * 0.5f;
        float x1 = xt + 0.5f + ex[1][0] * 0.5f;
        float z1 = zt + 0.5f + ex[1][2] * 0.5f;
        xD = x1 - x0; zD = z1 - z0;
        if (xD == 0.0f)      { x = xt + 0.5f; progress = z - zt; }
        else if (zD == 0.0f) { z = zt + 0.5f; progress = x - xt; }
        else                 { progress = ((x - x0) * xD + (z - z0) * zD) * 2.0f; }
        x = x0 + xD * progress;
        z = z0 + zD * progress;

        setPos(x, y + heightOffset + 0.00001f, z);

        float xdd = xd, zdd = zd;
        if (rider) { xdd *= 0.75f; zdd *= 0.75f; }
        xdd = Mth::clamp(xdd, -MAXSPEED, MAXSPEED);
        zdd = Mth::clamp(zdd, -MAXSPEED, MAXSPEED);
        move(xdd, 0.0f, zdd);

        if (ex[0][1] != 0 && Mth::floor(x) - xt == ex[0][0] && Mth::floor(z) - zt == ex[0][2])
            setPos(x, y + ex[0][1], z);
        else if (ex[1][1] != 0 && Mth::floor(x) - xt == ex[1][0] && Mth::floor(z) - zt == ex[1][2])
            setPos(x, y + ex[1][1], z);

        if (rider) { xd *= 0.997f; yd = 0.0f; zd *= 0.997f; }
        else {

            if (type == FURNACE) {
                float sd = xPush * xPush + zPush * zPush;
                if (sd > 0.01f * 0.01f) {
                    sd = sqrtf(sd);
                    xPush /= sd;
                    zPush /= sd;
                    const float speed = 0.04f;
                    xd *= 0.8f; yd = 0.0f; zd *= 0.8f;
                    xd += xPush * speed;
                    zd += zPush * speed;
                } else {
                    xd *= 0.9f; yd = 0.0f; zd *= 0.9f;
                }
            }
            xd *= 0.96f; yd = 0.0f; zd *= 0.96f;
        }

        float newPos[3];
        if (haveOld && railPos(x, y, z, newPos)) {
            float speed = (oldPos[1] - newPos[1]) * 0.05f;
            pow = sqrtf(xd * xd + zd * zd);
            if (pow > 0.0f) {
                xd = xd / pow * (pow + speed);
                zd = zd / pow * (pow + speed);
            }
            setPos(x, newPos[1], z);
        }

        int xn = Mth::floor(x), zn = Mth::floor(z);
        if (xn != xt || zn != zt) {
            pow = sqrtf(xd * xd + zd * zd);
            xd = pow * (float)(xn - xt);
            zd = pow * (float)(zn - zt);
        }

        if (type == FURNACE) {
            float sd = xPush * xPush + zPush * zPush;
            if (sd > 0.01f * 0.01f && xd * xd + zd * zd > 0.001f) {
                sd = sqrtf(sd);
                xPush /= sd;
                zPush /= sd;
                if (xPush * xd + zPush * zd < 0.0f) {
                    xPush = 0.0f;
                    zPush = 0.0f;
                } else {
                    xPush = xd;
                    zPush = zd;
                }
            }
        }

        if (tileId == BLOCK_ACTIVATOR_RAIL) {
            const bool powered = (worldData(w, xt, yt, zt) & 8) != 0;
            if (type == HOPPER) hopperOn = !powered;
            else if (type == TNT && powered && fuse < 0) ignite();
        }

        if (powerTrack) {
            float sp = sqrtf(xd * xd + zd * zd);
            if (sp > 0.01f) {
                const float boost = 0.06f;
                xd += xd / sp * boost;
                zd += zd / sp * boost;
            } else {

                if (data == RailShape::DIR_FLAT_X) {
                    if (isSolidPhys(worldBlock(w, xt - 1, yt, zt)))      xd =  0.02f;
                    else if (isSolidPhys(worldBlock(w, xt + 1, yt, zt))) xd = -0.02f;
                } else if (data == RailShape::DIR_FLAT_Z) {
                    if (isSolidPhys(worldBlock(w, xt, yt, zt - 1)))      zd =  0.02f;
                    else if (isSolidPhys(worldBlock(w, xt, yt, zt + 1))) zd = -0.02f;
                }
            }
        }
    } else {

        xd = Mth::clamp(xd, -MAXSPEED, MAXSPEED);
        zd = Mth::clamp(zd, -MAXSPEED, MAXSPEED);
        if (onGround) { xd *= 0.5f; yd *= 0.5f; zd *= 0.5f; }
        move(xd, yd, zd);
        if (!onGround) { xd *= 0.95f; yd *= 0.95f; zd *= 0.95f; }
    }

    xRot = 0.0f;
    float dxo = xo - x, dzo = zo - z;
    if (dxo * dxo + dzo * dzo > 0.001f) {
        yRot = atan2f(dzo, dxo) * (180.0f / 3.14159265f);
        if (flipped) yRot += 180.0f;
    }
    float rotDiff = yRot - yRotO;
    while (rotDiff < -180.0f) rotDiff += 360.0f;
    while (rotDiff >= 180.0f) rotDiff -= 360.0f;
    if (rotDiff < -170.0f || rotDiff >= 170.0f) { yRot += 180.0f; flipped = !flipped; }

    yRot = fmodf(yRot, 360.0f);
    xRot = fmodf(xRot, 360.0f);

    static EntityList nearby;
    level->getEntities(this, bb.grow(0.2f, 0.0f, 0.2f), nearby);
    for (size_t i = 0; i < nearby.size(); i++) {
        Entity* e = nearby[i];
        if (e == rider || !e->isPushable()) continue;
        if (e->getEntityTypeId() != EntityTypes::IdMinecart) continue;
        Minecart* cart = (Minecart*)e;
        cart->pushedCartThisTick = false;
        cart->push(this);

        if (cart->pushedCartThisTick) break;
    }

    if (rider && rider->removed) { rider->riding = 0; rider = 0; }

    if (type == TNT && horizontalCollision && gameOption(HOST_TNT) && blast < 0.0f && xd * xd + zd * zd >= 0.01f) blast = xd * xd + zd * zd;

    if (fuel > 0) fuel--;
    if (fuel <= 0) xPush = zPush = 0.0f;
    setHasFuel(fuel > 0);
    }
    if (type == HOPPER) tickHopper();

    positionRider(false);
}

void Minecart::addAdditonalSaveData(CompoundTag* tag) {
    tag->putInt("Type", type);
    if (type == FURNACE) {
        tag->putDouble("PushX", xPush);
        tag->putDouble("PushZ", zPush);
        tag->putShort("Fuel", (short)fuel);
    } else if (type == TNT) {
        tag->putInt("TNTFuse", fuse);
    } else if (isContainer()) {
        if (type == HOPPER) tag->putInt("TransferCooldown", cooldown);
        ListTag* listTag = new ListTag("Items");
        for (int i = 0; i < getContainerSize(); i++) {
            ItemInstance* it = items.getItem(i);
            if (it && !it->isNull()) {
                CompoundTag* t = new CompoundTag();
                t->putByte("Slot", (char)i);
                it->save(t);
                listTag->add(t);
            }
        }
        tag->put("Items", listTag);
    }
}

void Minecart::readAdditionalSaveData(CompoundTag* tag) {
    type = tag->getInt("Type");
    if (type == FURNACE) {
        xPush = (float)tag->getDouble("PushX");
        zPush = (float)tag->getDouble("PushZ");
        fuel = tag->getShort("Fuel");
    } else if (type == TNT) {
        fuse = tag->contains("TNTFuse") ? tag->getInt("TNTFuse") : -1;
    } else if (isContainer()) {
        if (type == HOPPER) cooldown = tag->getInt("TransferCooldown");
        ListTag* inventoryList = tag->getList("Items");
        items.clearInventory();
        for (int i = 0; i < inventoryList->size(); i++) {
            CompoundTag* t = (CompoundTag*)inventoryList->get(i);
            if (!t) continue;
            int slot = (unsigned char)t->getByte("Slot");
            if (slot < 0 || slot >= getContainerSize()) continue;
            ItemInstance stack = ItemInstance::fromTag(t);
            items.setItem(slot, &stack);
        }
    }
}

Container* minecartSpawnChest(float x, float y, float z) {
    if (!Entity::hasFreeSlot()) return 0;
    Minecart* cart = new Minecart(&g_level, x, y, z, Minecart::CHEST);
    g_level.addEntity(cart);
    return cart;
}
