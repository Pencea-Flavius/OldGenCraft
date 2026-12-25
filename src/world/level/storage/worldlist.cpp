#include "platform/sys.h"
#include "world/level/storage/worldlist.h"
#include "world/level/levelgen/level_source.h"
#include "world/level/storage/level_storage.h"
#include "world/level/dimension.h"

#include "platform/path.h"

#include "platform/fs.h"
#include <fcntl.h>
#include <unistd.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <ctime>

long long worldSeedFromString(const char* str) {
    if (!str || str[0] == '\0') {
        unsigned int t = (unsigned int)time(NULL);
        if (t == 0 || t == (unsigned int)-1) {
            t = sysTimeUs();
        } else {
            t = t * 2654435761u + sysTimeUs();
        }
        return (long long)(int)t;
    }

    const char* p = str;
    if (*p == '-' || *p == '+') p++;
    bool numeric = (*p != '\0');
    for (const char* q = p; *q; q++)
        if (*q < '0' || *q > '9') { numeric = false; break; }
    if (numeric)
        return strtoll(str, NULL, 10);

    unsigned int h = 0;
    for (const char* q = str; *q; q++)
        h = h * 31u + (unsigned char)*q;
    return (long long)(int)h;
}

static long long createdTime(const char* folder) {
    char p[320], buf[24] = {0};
    snprintf(p, sizeof(p), "saves/%s/created", folder);
    int fd = open(savePath(p), O_RDONLY);
    if (fd < 0) return -1;
    const int n = (int)read(fd, buf, sizeof(buf) - 1);
    close(fd);
    return n > 0 ? strtoll(buf, 0, 10) : -1;
}

static const char kUnsavedMarker[] = "unsaved";
static void removeTree(const char* full);

void worldListScan(WorldList* out) {
    out->count = 0;

    char dir[320];
    snprintf(dir, sizeof(dir), "%s", savePath("saves"));
    mkdir(dir, 0777);

    DIR* d = opendir(dir);
    if (!d)
        return;

    char neverSaved[8][600];
    int nNever = 0;
    for (struct dirent* e; (e = readdir(d)) != 0 && out->count < MCPSP_MAX_WORLDS;) {
        const struct dirent& entry = *e;
        if (strcmp(entry.d_name, ".") == 0 || strcmp(entry.d_name, "..") == 0) continue;
        char entryPath[600];
        snprintf(entryPath, sizeof(entryPath), "%s/%s", dir, entry.d_name);
#if defined(PLATFORM_PC)
        if (LevelStorage::saveCutShort(entryPath)) LevelStorage::discardUnsaved(entryPath);
#endif
        {
            char mk[640];
            snprintf(mk, sizeof(mk), "%s/%s", entryPath, kUnsavedMarker);
            const int fd = open(mk, O_RDONLY);
            if (fd >= 0) {
                close(fd);
                if (nNever < 8) snprintf(neverSaved[nNever++], sizeof(neverSaved[0]), "%s", entryPath);
                continue;
            }
        }

        if (fsIsDir(e, entryPath)) {
            struct stat est;
            if (stat(entryPath, &est) != 0) {
                char lt[640];
                snprintf(lt, sizeof(lt), "%s/level.txt", entryPath);
                if (stat(lt, &est) != 0) memset(&est, 0, sizeof(est));
            }
            snprintf(out->names[out->count], sizeof(out->names[0]), "%.63s", entry.d_name);

            time_t mt = est.st_mtime;
            struct tm tmv = *localtime(&mt);
            struct { int year, month, day, hour, minute; } tv = {
                tmv.tm_year + 1900, tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min };
            const auto* t = &tv;

            snprintf(out->dates[out->count], sizeof(out->dates[0]), "%02d/%02d/%02d %02d:%02d",
                     t->month, t->day, t->year % 100, t->hour, t->minute);

            out->gameModes[out->count] = 0;
            out->seeds[out->count] = 0;

            out->worldTypes[out->count] = WORLD_TYPE_OLD;
            out->mapFeatures[out->count] = 1;
            out->bonusChest[out->count] = 0;
            out->hostOptions[out->count] = HOST_OPTIONS_DEFAULT;
            out->gameRules[out->count] = GAME_RULES_DEFAULT;
            snprintf(out->displayNames[out->count], sizeof(out->displayNames[0]), "%.63s", entry.d_name);

            char infoPath[320];
            snprintf(infoPath, sizeof(infoPath), "saves/%s/level.txt", entry.d_name);
            int fd = open(savePath(infoPath), O_RDONLY);
            if (fd < 0) {

                char dirRel[320];
                snprintf(dirRel, sizeof(dirRel), "saves/%s", entry.d_name);
                char dirAbs[320];
                snprintf(dirAbs, sizeof(dirAbs), "%s", savePath(dirRel));
                int gm = 0; long long sd = 0;
                if (LevelStorage::readInfo(dirAbs, out->displayNames[out->count],
                                           sizeof(out->displayNames[0]), &gm, &sd)) {
                    out->gameModes[out->count] = gm;
                    out->seeds[out->count] = sd;
                    if (out->displayNames[out->count][0] == '\0') {
                        snprintf(out->displayNames[out->count], sizeof(out->displayNames[0]), "%.63s", entry.d_name);
                    }
                }
            }
            if (fd >= 0) {
                char buf[256] = {0};
                int n = read(fd, buf, sizeof(buf) - 1);
                close(fd);
                if (n > 0) {
                    buf[n] = '\0';
                    out->gameModes[out->count] = atoi(buf);

                    char* nl = strchr(buf, '\n');
                    if (nl && *(nl + 1) != '\0') {
                        char* name = nl + 1;
                        char* end = strchr(name, '\n');
                        if (end && *(end + 1) != '\0') {
                            out->seeds[out->count] = strtoll(end + 1, NULL, 10);

                            char* end2 = strchr(end + 1, '\n');
                            if (end2 && *(end2 + 1) != '\0') {
                                out->worldTypes[out->count] = atoi(end2 + 1);

                                char* end3 = strchr(end2 + 1, '\n');
                                if (end3 && *(end3 + 1) != '\0') {
                                    out->mapFeatures[out->count] = atoi(end3 + 1);

                                    char* end4 = strchr(end3 + 1, '\n');
                                    if (end4 && *(end4 + 1) != '\0') {
                                        out->bonusChest[out->count] = atoi(end4 + 1);

                                        char* end5 = strchr(end4 + 1, '\n');
                                        if (end5 && *(end5 + 1) != '\0') {
                                            out->hostOptions[out->count] = atoi(end5 + 1);
                                            char* end6 = strchr(end5 + 1, '\n');
                                            if (end6 && *(end6 + 1) != '\0')
                                                out->gameRules[out->count] = atoi(end6 + 1);
                                        }
                                    }
                                }
                            }
                        }
                        if (end) *end = '\0';
                        if (name[0] != '\0') {
                            snprintf(out->displayNames[out->count], sizeof(out->displayNames[0]), "%s", name);
                        }
                    }
                }
            }

            out->count++;
        }
    }
    closedir(d);
    for (int k = 0; k < nNever; k++) removeTree(neverSaved[k]);

    unsigned long long keys[MCPSP_MAX_WORLDS];
    for (int i = 0; i < out->count; i++) {
        keys[i] = 0;
        long long when = createdTime(out->names[i]);
        if (when < 0) {
            struct stat st;
            char p[320];
            snprintf(p, sizeof(p), "saves/%s/level.dat", out->names[i]);
            if (stat(savePath(p), &st) == 0) when = (long long)st.st_mtime;
        }
        if (when >= 0) {

            time_t mt = (time_t)when;
            struct tm t = *localtime(&mt);
            unsigned long long yr = (t.tm_year + 1900 < 1980) ? 1980ull : (unsigned long long)(t.tm_year + 1900);
            keys[i] = ((((yr * 12ull + (t.tm_mon + 1)) * 31ull + t.tm_mday) * 24ull + t.tm_hour) * 3600ull
                      + t.tm_min * 60ull + t.tm_sec) + 1ull;
        }
    }
    for (int i = 1; i < out->count; i++)
        for (int j = i; j > 0 && keys[j] > keys[j - 1]; j--) {
            unsigned long long k = keys[j]; keys[j] = keys[j - 1]; keys[j - 1] = k;
            char tmp[64];
            memcpy(tmp, out->names[j], 64);        memcpy(out->names[j], out->names[j - 1], 64);               memcpy(out->names[j - 1], tmp, 64);
            memcpy(tmp, out->displayNames[j], 64); memcpy(out->displayNames[j], out->displayNames[j - 1], 64); memcpy(out->displayNames[j - 1], tmp, 64);
            memcpy(tmp, out->dates[j], 64);        memcpy(out->dates[j], out->dates[j - 1], 64);               memcpy(out->dates[j - 1], tmp, 64);
            int g = out->gameModes[j]; out->gameModes[j] = out->gameModes[j - 1]; out->gameModes[j - 1] = g;
            long long sd = out->seeds[j];   out->seeds[j] = out->seeds[j - 1];         out->seeds[j - 1] = sd;
            int wt = out->worldTypes[j]; out->worldTypes[j] = out->worldTypes[j - 1]; out->worldTypes[j - 1] = wt;
            int mf = out->mapFeatures[j]; out->mapFeatures[j] = out->mapFeatures[j - 1]; out->mapFeatures[j - 1] = mf;
            int bc = out->bonusChest[j];  out->bonusChest[j]  = out->bonusChest[j - 1];  out->bonusChest[j - 1]  = bc;
            int ho = out->hostOptions[j]; out->hostOptions[j] = out->hostOptions[j - 1]; out->hostOptions[j - 1] = ho;
            int gr = out->gameRules[j];   out->gameRules[j]   = out->gameRules[j - 1];   out->gameRules[j - 1]   = gr;
        }
}

static void writeLevelTxt(const char* folder, int gamemode, const char* displayName,
                          long long seed, int worldType, int mapFeatures, int bonusChest,
                          int hostOptions, int gameRules) {
    char infoPath[320];
    snprintf(infoPath, sizeof(infoPath), "saves/%s/level.txt", folder);
    char buf[192];
    snprintf(buf, sizeof(buf), "%d\n%s\n%lld\n%d\n%d\n%d\n%d\n%d\n", gamemode, displayName, seed, worldType,
             mapFeatures, bonusChest, hostOptions, gameRules);
    fsWriteSmall(savePath(infoPath), buf, (int)strlen(buf));
}

static void cleanDisplayName(char* s) {
    for (; *s; s++)
        if ((unsigned char)*s < 0x20) *s = ' ';
}

static void folderFromName(const char* name, char* out, int cap) {
    while (*name == ' ') name++;
    int n = 0;
    for (; *name && n < cap - 1; name++) {
        const unsigned char c = (unsigned char)*name;
        out[n++] = (c < 0x20 || c >= 0x7F || strchr("/`?*\\<>|\":", c)) ? '_' : (char)c;
    }
    while (n > 0 && (out[n - 1] == ' ' || out[n - 1] == '.')) n--;
    out[n] = '\0';
    if (n == 0) snprintf(out, cap, "World");
}

bool worldListCreate(WorldList* list, const char* inName, char* outName, int gamemode, long long seed,
                     int worldType, bool mapFeatures, bool bonusChest, int hostOptions, int gameRules) {
    if (list->count >= MCPSP_MAX_WORLDS)
        return false;

    char displayName[64];
    if (inName && inName[0] != '\0') {
        snprintf(displayName, sizeof(displayName), "%s", inName);
    } else {
        strcpy(displayName, "New world");
    }
    cleanDisplayName(displayName);

    char candidate[64];
    folderFromName(displayName, candidate, 33);
    char full[320];
    for (int suffix = 0; suffix < 30; suffix++) {
        if (suffix > 0)
            strcat(candidate, "-");

        bool taken = false;
        for (int i = 0; i < list->count; i++) {
            if (strcmp(list->names[i], candidate) == 0) {
                taken = true;
                break;
            }
        }
        if (!taken) {

            char chk[320];
            snprintf(chk, sizeof(chk), "saves/%s", candidate);
            if (DIR* cd = opendir(savePath(chk))) {
                closedir(cd);
                taken = true;
            }
        }
        if (!taken)
            break;
    }

    snprintf(full, sizeof(full), "saves/%s", candidate);
    mkdir(savePath(full), 0777);
    {
        char p[340], num[24];
        snprintf(p, sizeof(p), "%s/created", full);
        const int len = snprintf(num, sizeof(num), "%lld", (long long)time(0));
        int fd = open(savePath(p), O_WRONLY | O_CREAT | O_TRUNC, 0777);
        if (fd >= 0) { if (write(fd, num, len) < 0) {} close(fd); }
    }

    writeLevelTxt(candidate, gamemode, displayName, seed, worldType, mapFeatures ? 1 : 0, bonusChest ? 1 : 0,
                  hostOptions, gameRules);
    {
        char p[352];
        snprintf(p, sizeof(p), "%s/%s", full, kUnsavedMarker);
        int fd = open(savePath(p), O_WRONLY | O_CREAT | O_TRUNC, 0777);
        if (fd >= 0) close(fd);
    }

    snprintf(list->names[list->count], sizeof(list->names[0]), "%s", candidate);

    snprintf(list->displayNames[list->count], sizeof(list->displayNames[0]), "%s", displayName);

    snprintf(list->dates[list->count], sizeof(list->dates[0]), "Just now");
    list->gameModes[list->count] = gamemode;
    list->seeds[list->count] = seed;
    list->worldTypes[list->count] = worldType;
    list->mapFeatures[list->count] = mapFeatures ? 1 : 0;
    list->bonusChest[list->count] = bonusChest ? 1 : 0;
    list->hostOptions[list->count] = hostOptions;
    list->gameRules[list->count] = gameRules;

    strncpy(outName, candidate, 64);
    list->count++;
    return true;
}

static void removeTree(const char* full) {
    DIR* d = opendir(full);
    if (d) {
        for (struct dirent* e; (e = readdir(d)) != 0;) {
            if (strcmp(e->d_name, ".") != 0 && strcmp(e->d_name, "..") != 0) {
                char child[640];
                snprintf(child, sizeof(child), "%s/%s", full, e->d_name);
                if (fsIsDir(e, child)) removeTree(child);
                else unlink(child);
            }
        }
        closedir(d);
    }
    rmdir(full);
}

bool worldListResetDimension(WorldList* list, int index, int dim) {
    if (index < 0 || index >= list->count) return false;
    char dirRel[320];
    snprintf(dirRel, sizeof(dirRel), "saves/%s", list->names[index]);
    char dirFull[320];
    snprintf(dirFull, sizeof(dirFull), "%s", savePath(dirRel));
    char dimDir[400];
    dimensionChunkDir(dimDir, sizeof(dimDir), dirFull, dim);
    removeTree(dimDir);
    return LevelStorage::resetDimensionPlayerPositions(dirFull, dim);
}

bool worldListDelete(WorldList* list, int index) {
    if (index < 0 || index >= list->count)
        return false;

    char dirRel[320];
    snprintf(dirRel, sizeof(dirRel), "saves/%s", list->names[index]);
    char dirFull[320];
    snprintf(dirFull, sizeof(dirFull), "%s", savePath(dirRel));

    removeTree(dirFull);

    for (int i = index; i < list->count - 1; i++) {
        strcpy(list->names[i], list->names[i + 1]);
        strcpy(list->displayNames[i], list->displayNames[i + 1]);
        strcpy(list->dates[i], list->dates[i + 1]);
        list->gameModes[i] = list->gameModes[i + 1];

        list->seeds[i] = list->seeds[i + 1];
        list->worldTypes[i] = list->worldTypes[i + 1];
        list->mapFeatures[i] = list->mapFeatures[i + 1];
        list->bonusChest[i] = list->bonusChest[i + 1];
        list->hostOptions[i] = list->hostOptions[i + 1];
        list->gameRules[i] = list->gameRules[i + 1];
    }
    list->count--;
    return true;
}

bool worldListSetGameMode(WorldList* list, int index, int gamemode) {
    if (index < 0 || index >= list->count) return false;
    list->gameModes[index] = gamemode;
    return true;
}

bool worldListCommit(WorldList* list, int index) {
    if (index < 0 || index >= list->count) return false;
    writeLevelTxt(list->names[index], list->gameModes[index], list->displayNames[index],
                  list->seeds[index], list->worldTypes[index], list->mapFeatures[index], list->bonusChest[index],
                  list->hostOptions[index], list->gameRules[index]);
    char p[352];
    snprintf(p, sizeof(p), "saves/%s/%s", list->names[index], kUnsavedMarker);
    remove(savePath(p));
    return true;
}

bool worldListSetSeed(WorldList* list, int index, long long seed) {
    if (index < 0 || index >= list->count) return false;
    list->seeds[index] = seed;
    writeLevelTxt(list->names[index], list->gameModes[index], list->displayNames[index],
                  seed, list->worldTypes[index], list->mapFeatures[index], list->bonusChest[index],
                  list->hostOptions[index], list->gameRules[index]);
    return true;
}

bool worldListRename(WorldList* list, int index, const char* name) {
    if (index < 0 || index >= list->count || !name || !name[0]) return false;
    snprintf(list->displayNames[index], sizeof(list->displayNames[0]), "%s", name);
    cleanDisplayName(list->displayNames[index]);
    writeLevelTxt(list->names[index], list->gameModes[index], list->displayNames[index],
                  list->seeds[index], list->worldTypes[index], list->mapFeatures[index], list->bonusChest[index],
                  list->hostOptions[index], list->gameRules[index]);
    return true;
}

bool worldListSetOptions(WorldList* list, int index, int hostOptions, int gameRules) {
    if (index < 0 || index >= list->count) return false;
    list->hostOptions[index] = hostOptions;
    list->gameRules[index] = gameRules;
    return true;
}
