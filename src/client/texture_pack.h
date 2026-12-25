
#ifndef MCPSP_CLIENT_TEXTURE_PACK_H
#define MCPSP_CLIENT_TEXTURE_PACK_H

struct Texture;

struct TexturePack {
    char folder[40];
    char name[40];
    char desc[64];
};

int texturePackCount();
const TexturePack* texturePackAt(int i);
void texturePackRescan();

int texturePackFind(const char* folder);

const Texture* texturePackIcon(int i);
const Texture* texturePackCompare(int i);
void texturePackArtFree();

void texturePackForWorld(const char* worldFolder, char* out, int cap);
void texturePackSetForWorld(const char* worldFolder, const char* packFolder);

void texturePackApply(const char* packFolder);

int texturePackLive();

void texturePackSelfTest();

#endif
