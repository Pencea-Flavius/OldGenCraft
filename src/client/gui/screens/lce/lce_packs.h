
#ifndef LCE_PACKS_H
#define LCE_PACKS_H

int lcePackCount(void);
int lcePackVisible(float w);

void lcePackStrip(float x, float y, float w, float stripH, int sel,
                  bool focused);

void lcePackDetails(float x, float y, float h, int sel);

#endif
