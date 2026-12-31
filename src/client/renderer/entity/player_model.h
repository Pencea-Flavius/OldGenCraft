
#ifndef MCPSP_CLIENT_PLAYER_MODEL_H
#define MCPSP_CLIENT_PLAYER_MODEL_H

class LocalPlayer;
void playerNameTagRender(const LocalPlayer* p, const char* name, unsigned int colour, float a);
void playerModelRender(float a);

void playerModelRenderPreview(float sx, float sy, float scale);

void playerModelRenderInventory(int bx, int by, int bw, int bh, float cx, float feetY,
                                float ss, float xd, float yd, float dist, float a);

void playerModelRenderPaperDoll(float a, bool displayGui);

void beginGuiModel(int x0, int y0, int w, int h);
void endGuiModel(bool alphaTest);
extern int g_animatedCharacter;

struct Texture;
struct SkinBox;
struct MobVertex;

struct SkinDraw {
    Texture* tex;
    const MobVertex (*boxMesh)[36];
    const unsigned char* boxPart;
    int boxCount;
    unsigned int anim;
    Texture* cape;
    float helmetY;
};

int playerModelBuildSkinBoxes(const SkinBox* boxes, int n, MobVertex (*out)[36],
                              unsigned char* part, int max, float texH = 32.0f);

enum { SKIN_POSE_WALK = 0, SKIN_POSE_SNEAK, SKIN_POSE_ATTACK, SKIN_POSE_COUNT };

void playerModelRenderSkinPreview(const SkinDraw& d, float x, float y, float w, float h,
                                  float yRotDeg, float walkPos, float walkSpeed,
                                  int pose = SKIN_POSE_WALK, float swing = 0.0f);

void playerModelRenderWornPreview(float x, float y, float w, float h, float yRotDeg);

void playerModelDrawSkinBoxes(int part, unsigned int brCol, const float* toWorld);

class ItemInstance;
void mobDrawWornGear(ItemInstance* const worn[4], const float* const pose[6], unsigned int brCol,
                     float helmetY, float glintTime, bool baby);

#endif
