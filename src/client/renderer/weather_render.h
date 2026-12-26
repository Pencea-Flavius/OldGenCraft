
#ifndef MCPSP_CLIENT_WEATHER_RENDER_H
#define MCPSP_CLIENT_WEATHER_RENDER_H

struct Texture;

void renderSnowAndRain(float a, float px, float py, float pz, const Texture* rainTex, const Texture* snowTex);
void weatherRenderFree();

#endif
