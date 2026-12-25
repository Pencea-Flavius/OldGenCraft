
#include "client/texture_pack.h"
#include "client/renderer/water_anim.h"

#include "client/gui/screens/lce/lce_assets.h"
#include "gpu/texture.h"
#include "platform/fs.h"
#include "platform/path.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern bool    g_haveTerrain;
extern Texture g_terrain;

namespace {

const int MAX_PACKS = 16;
TexturePack s_packs[MAX_PACKS];
int s_count = 0;
bool s_scanned = false;

Texture s_icon[MAX_PACKS];
signed char s_iconState[MAX_PACKS];
Texture s_compare;
int s_compareOf = -1;
bool s_haveCompare = false;

char s_live[40] = "";

void readKey(const char* text, const char* key, char* out, int cap) {
    const size_t kn = strlen(key);
    for (const char* p = text; p && *p;) {
        if (strncmp(p, key, kn) == 0 && p[kn] == '=') {
            p += kn + 1;
            int n = 0;
            while (*p && *p != '\n' && *p != '\r' && n < cap - 1) out[n++] = *p++;
            out[n] = '\0';
            return;
        }
        p = strchr(p, '\n');
        if (p) p++;
    }
}

void scan() {
    s_scanned = true;
    s_count = 1;
    memset(&s_packs[0], 0, sizeof s_packs[0]);
    snprintf(s_packs[0].name, sizeof s_packs[0].name, "Minecraft");
    snprintf(s_packs[0].desc, sizeof s_packs[0].desc, "The classic Minecraft textures, icons and user interface!");

    char dirPath[320];
    snprintf(dirPath, sizeof dirPath, "%s", assetPath("data/texturepacks"));
    DIR* d = opendir(dirPath);
    if (!d) return;
    for (struct dirent* e; (e = readdir(d)) != 0 && s_count < MAX_PACKS;) {
        if (e->d_name[0] == '.' || strlen(e->d_name) >= sizeof s_packs[0].folder) continue;
        char path[400];
        snprintf(path, sizeof path, "%s/%s", dirPath, e->d_name);
        if (!fsIsDir(e, path)) continue;
        char txtPath[440];
        snprintf(txtPath, sizeof txtPath, "%s/pack.txt", path);
        FILE* f = fopen(txtPath, "rb");
        if (!f) continue;
        char text[512];
        const size_t n = fread(text, 1, sizeof text - 1, f);
        fclose(f);
        text[n] = '\0';
        TexturePack& p = s_packs[s_count];
        memset(&p, 0, sizeof p);
        snprintf(p.folder, sizeof p.folder, "%s", e->d_name);
        readKey(text, "name", p.name, sizeof p.name);
        readKey(text, "desc", p.desc, sizeof p.desc);
        if (!p.name[0]) memcpy(p.name, p.folder, sizeof p.name);
        s_count++;
    }
    closedir(d);

    for (int i = 2; i < s_count; i++)
        for (int j = i; j > 1 && strcmp(s_packs[j - 1].name, s_packs[j].name) > 0; j--) {
            TexturePack t = s_packs[j]; s_packs[j] = s_packs[j - 1]; s_packs[j - 1] = t;
        }
}

void ensure() { if (!s_scanned) scan(); }

const char* packFile(int i, const char* file) {
    static char buf[400];
    char rel[160];
    snprintf(rel, sizeof rel, "data/texturepacks/%s/%s", s_packs[i].folder, file);
    snprintf(buf, sizeof buf, "%s", assetPath(rel));
    return buf;
}

}

int texturePackCount() { ensure(); return s_count; }

const TexturePack* texturePackAt(int i) {
    ensure();
    return (i >= 0 && i < s_count) ? &s_packs[i] : &s_packs[0];
}

void texturePackRescan() {
    texturePackArtFree();
    scan();
}

int texturePackFind(const char* folder) {
    ensure();
    if (!folder || !folder[0]) return 0;
    for (int i = 1; i < s_count; i++)
        if (strcmp(s_packs[i].folder, folder) == 0) return i;
    return 0;
}

const Texture* texturePackIcon(int i) {
    ensure();
    if (i <= 0 || i >= s_count) return lcePackIcon();
    if (s_iconState[i] == 0)
        s_iconState[i] = textureLoad16Optional(packFile(i, "icon.png"), &s_icon[i], TEX_FMT_8888) ? 1 : -1;
    return s_iconState[i] > 0 ? &s_icon[i] : lcePackIcon();
}

const Texture* texturePackCompare(int i) {
    ensure();
    if (i <= 0 || i >= s_count) return lcePackCompare();
    if (s_compareOf != i) {
        if (s_haveCompare) textureFree(&s_compare);

        s_haveCompare = textureLoad16Optional(packFile(i, "comparison.png"), &s_compare, TEX_FMT_5650);
        s_compareOf = i;
    }
    return s_haveCompare ? &s_compare : lcePackCompare();
}

void texturePackArtFree() {
    for (int i = 0; i < MAX_PACKS; i++) {
        if (s_iconState[i] > 0) textureFree(&s_icon[i]);
        s_iconState[i] = 0;
    }
    if (s_haveCompare) textureFree(&s_compare);
    s_haveCompare = false;
    s_compareOf = -1;
}

void texturePackForWorld(const char* worldFolder, char* out, int cap) {
    out[0] = '\0';
    char rel[200];
    snprintf(rel, sizeof rel, "saves/%s/texturepack.txt", worldFolder);
    FILE* f = fopen(savePath(rel), "rb");
    if (!f) return;
    int n = (int)fread(out, 1, (size_t)cap - 1, f);
    fclose(f);
    if (n < 0) n = 0;
    out[n] = '\0';
    for (char* p = out; *p; p++)
        if (*p == '\n' || *p == '\r') { *p = '\0'; break; }
}

void texturePackSetForWorld(const char* worldFolder, const char* packFolder) {
    char rel[200];
    snprintf(rel, sizeof rel, "saves/%s/texturepack.txt", worldFolder);
    const char* path = savePath(rel);
    if (!packFolder || !packFolder[0]) { remove(path); return; }
    FILE* f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "%s\n", packFolder);
    fclose(f);
}

int texturePackLive() { return texturePackFind(s_live); }

void texturePackApply(const char* packFolder) {
    if (getenv("MCPSP_TEXTURE_PACK")) {
        static bool liquids = false;
        if (!liquids) { liquids = true; liquidsReloadPack(); }
        return;
    }
    ensure();
    const char* want = (packFolder && texturePackFind(packFolder) > 0) ? packFolder : "";
    if (strcmp(want, s_live) == 0) return;
    snprintf(s_live, sizeof s_live, "%s", want);
    if (want[0]) {
        char rel[160];
        snprintf(rel, sizeof rel, "data/texturepacks/%s", want);
        textureSetPack(assetPath(rel));
    } else {
        textureSetPack("");
    }
    if (textureReloadForPack() && g_haveTerrain)
        textureBleedTransparent(&g_terrain, 16);
    liquidsReloadPack();
}

static FILE* s_testLog = 0;
static void testLog(const char* line) {
    printf("[PACKTEST] %s\n", line);
    if (s_testLog) { fprintf(s_testLog, "%s\n", line); fflush(s_testLog); }
}

static int testStep(const char* what, bool wantPack) {
    int fromPack = 0, checked = 0;
    const int bad = textureVerifyLoaded(&fromPack, &checked, testLog);
    const bool ok = bad == 0 && (wantPack ? fromPack > 0 : fromPack == 0);
    char msg[160];
    snprintf(msg, sizeof msg, "%s %s: %d textures checked, %d from the pack, %d wrong",
             ok ? "PASS" : "FAIL", what, checked, fromPack, bad);
    testLog(msg);
    return ok ? 0 : 1;
}

void texturePackSelfTest() {
    char pack[40] = "";
    FILE* f = fopen(assetPath("data/packtest.txt"), "rb");
    if (!f) return;
    if (!fgets(pack, sizeof pack, f)) pack[0] = 0;
    fclose(f);
    pack[strcspn(pack, "\r\n")] = 0;
    s_testLog = fopen(savePath("saves/packtest_result.txt"), "w");
    char msg[160];
    snprintf(msg, sizeof msg, "packs found: %d, testing \"%s\" (index %d)", texturePackCount(), pack,
             texturePackFind(pack));
    testLog(msg);
    int fails = texturePackFind(pack) > 0 ? 0 : 1;
    if (fails) testLog("FAIL the pack is not in the list");

    static Texture terrain, clouds, pig, creeper;
    textureLoadVram(assetPath("data/images/terrain.png"), &terrain, TEX_FMT_8888);
    textureLoadMipLevel(&terrain, 0, assetPath("data/images/terrainMipMapLevel2.png"));
    textureLoadMipLevel(&terrain, 1, assetPath("data/images/terrainMipMapLevel3.png"));
    textureBleedTransparent(&terrain, 16);
    textureLoad16(assetPath("data/images/environment/clouds.png"), &clouds, TEX_FMT_5551);
    textureLoad16(assetPath("data/images/mob/pig.png"), &pig, TEX_FMT_5551);

    fails += testStep("default, at boot", false);
    for (int round = 1; round <= 2; round++) {
        texturePackApply(pack);
        if (round == 1) textureLoad16(assetPath("data/images/mob/creeper.png"), &creeper, TEX_FMT_5551);
        snprintf(msg, sizeof msg, "pack, switch %d", round);
        fails += testStep(msg, true);
        texturePackApply("");
        snprintf(msg, sizeof msg, "default, switch %d", round);
        fails += testStep(msg, false);
    }
    textureFree(&terrain); textureFree(&clouds);
    textureFree(&pig); textureFree(&creeper);
    testLog(fails ? "RESULT: FAIL" : "RESULT: ALL PASS");
    if (s_testLog) { fclose(s_testLog); s_testLog = 0; }
}
