
#ifndef LCE_ASSETS_H
#define LCE_ASSETS_H

struct Texture;
struct Font;

const Texture* lceGui(void);
const Font*    lceFont(void);

bool lceHowtoLoad(const char* name);
void lceHowtoFree(void);
const Texture* lceHowtoImage(void);

const Texture* lcePackIcon(void);
const Texture* lcePackCompare(void);
void lcePackArtFree(void);

const Texture* lcePlayerIcon(void);

void lceSaveIcon(float x, float y, int scale, float timeSec);
const float LCE_SAVE_ICON_W = 16.0f, LCE_SAVE_ICON_H = 24.0f;

#endif
