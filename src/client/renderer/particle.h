
#pragma once

struct World;
struct Texture;

void particlesReset();

void particlesTick(World* w, float px, float py, float pz);

void particlesRender(World* w, float yawDeg, float pitchDeg, float alpha,
                     const Texture* terrain, const Texture* misc, const Texture* items,
                     const Texture* explosion);

void particlesDestroyBlock(World* w, int x, int y, int z, unsigned char id, unsigned char data);

void particlesTileCrack(float x, float y, float z, unsigned char id, unsigned char data,
                        float xa, float ya, float za);
void particlesCrackHit(World* w, int x, int y, int z, unsigned char id, unsigned char data, int face);

void particlesEat(float px, float py, float pz, float yawDeg, float pitchDeg, int iconCell, int count);

void particlesThrowPoof(float x, float y, float z, int iconCell);

void particlesBreakingItem(float x, float y, float z, int iconCell, float xa = 0, float ya = 0, float za = 0);
void particlesExplosion(World* w, float x, float y, float z);
void particlesLargeExplode(float x, float y, float z);

void particlesExplodeBlast(float x, float y, float z, float xa, float ya, float za);

void particlesHeart(float x, float y, float z, float xa, float ya, float za);
void particlesAngryVillager(float x, float y, float z, float xa, float ya, float za);
void particlesHappyVillager(float x, float y, float z, float xa, float ya, float za);
void particlesMobSpell(float x, float y, float z, float r, float g, float b);
void particlesPotionSplash(float x, float y, float z, int bottleIcon, unsigned int rgb);
void particlesNote(float x, float y, float z, float noteFrac);

void particlesHeartBurst(float x, float feetY, float z, float w, float h);

void particlesMobDeath(float x, float y, float z, float w, float h);

void particlesRedstonePoof(World* w, int x, int y, int z);

void particlesSuspended(float x, float y, float z);
void particlesBubble(float x, float y, float z, float xa, float ya, float za);

void particlesEnder(float x, float y, float z, float xa, float ya, float za);

void particlesSplash(float x, float y, float z, float xa, float ya, float za);

void particlesDripWater(float x, float y, float z);

void particlesCrit(float x, float y, float z, float xa, float ya, float za);
void particlesMagicCrit(float x, float y, float z, float xa, float ya, float za);

void particlesCritEmitter(int entityId, bool magic);

void particlesTorchAnimate(World* w, int x, int y, int z, unsigned char dir);
void particlesRedstoneAnimate(World* w, int x, int y, int z, int id);
void particlesPortalAnimate(World* w, int x, int y, int z);
void particlesLava(float x, float y, float z);

void particlesEnchantmentTable(float x, float y, float z, float xa, float ya, float za);

void particlesEntityFlame(int entityId, float x, float feetY, float z,
                          float w, float h, float xd, float zd);
void particlesSmoke(float x, float y, float z, float xa = 0, float ya = 0, float za = 0);
void particlesEndPortal(float x, float y, float z);

void particlesFireworkTrail(float x, float y, float z, float xa, float ya, float za);
class ItemExtra;
void particlesFirework(float x, float y, float z, float xd, float yd, float zd, const ItemExtra& firework);
int  particlesSparkCount();
void particlesDragonBreath(float x, float y, float z, float xa, float ya, float za, float power = 1.0f);

void particlesFlameSmoke(float x, float y, float z);

void particlesFlame(float x, float y, float z, float xa = 0, float ya = 0, float za = 0);

void particlesMobTileSpawn(int x, int y, int z);

void particlesLargeSmoke(float x, float y, float z);
void particlesSnowShovel(float x, float y, float z, float xa, float ya, float za);

void particlesFurnaceFire(int x, int y, int z, unsigned char dir);
