#pragma once

#define SWING_DURATION 8
extern bool  g_swinging;
extern int   g_swingTime;
extern float g_attackAnim, g_oAttackAnim;

void playerSwing(void);
void loadCharIfNeeded(void);
void itemHandLoadMapAssets(void);
struct Texture;
const Texture* itemHandMapBg(void);
void itemHandTick(void);
void itemHandSnapEquip(void);
void itemHandItemUsed(void);
void itemHandDraw(float a, float bs, float bc);

extern bool  g_rodTipValid;
extern float g_rodTipEye[3];
float handFov();

struct ChunkVertex;
struct Texture;
int  itemBuildBlockMesh(short id, unsigned char data, ChunkVertex* out);
int  itemBuildFlatMesh (short id, short data, ChunkVertex* out, int bowStage, int cap = 100000, int color = -1);
int  bowStageIcon(float ticks);
bool itemIsFlat2D(short id);
const Texture* itemFlatTexture(short id, short data);
const Texture* itemFlatIconUV(short id, short data,
                            float* u0, float* v0, float* u1, float* v1,
                              unsigned int* tint = 0);
