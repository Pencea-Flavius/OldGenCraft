
#pragma once
enum { CTR_TOP = 0, CTR_BOTTOM = 1 };

struct CtrPlace { int screen; float x, y, k; };
CtrPlace ctrUi(int screen, float x, float y, float k);
void ctrUi3d(bool on);
void ctrMeasure(float* box);

void ctrFrameStart();

void ctrMenuBegin(const void* key);
void ctrMenuEnd();
bool ctrMenuOn();
bool ctrItemsOn();
void ctrWholeScreen();
void ctrItemsScreen();
struct MenuState;
void ctrMenuBottom(MenuState& s);
void ctrGameBottom(MenuState& s);
void ctrGameLook(float* x, float* y);
bool ctrPlaying();
bool ctrMenuJump();
int  ctrDragRows(float* x, float* y);
void ctrDragTake();
bool ctrTapped();
unsigned int ctrGameTaps();

struct CtrTop {
    CtrPlace was;
    explicit CtrTop(float dy = 0) { was = ctrUi(CTR_TOP, -40, -16 + dy, 1); }
    ~CtrTop() { ctrUi(was.screen, was.x, was.y, was.k); }
};
