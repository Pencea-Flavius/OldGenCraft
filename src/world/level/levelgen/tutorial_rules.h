
#pragma once

struct World;

namespace tutorial {

void open(const char* worldDir);

void setDataPath(const char* path);
bool active();

void setTutorialMode(bool on);
bool tutorialMode();
long long seed();
void spawn(int* x, int* y, int* z);

bool intersects(int x0, int y0, int z0, int x1, int y1, int z1);

enum { FEATURE_TEMPLES = 2 };
bool isFeatureChunk(int cx, int cz, int feature);

void applyChunk(World* w, int cx, int cz);

void releaseIdle(unsigned int nowUs);

}
