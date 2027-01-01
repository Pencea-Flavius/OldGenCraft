
#ifndef MCPSP_WORLD_STORAGE_REGION_FILE_H
#define MCPSP_WORLD_STORAGE_REGION_FILE_H

#include <cstdio>

#if defined(PLATFORM_GC)

#define RF_SECTOR_BYTES 1024
#define RF_MAX_SECTORS (32 * 1024)
#else
#define RF_SECTOR_BYTES 4096
#define RF_MAX_SECTORS (1024 * 255 + 1)
#endif

class RegionFile {
public:

    RegionFile(const char* path);
    ~RegionFile();

    bool open();
    bool isOpen() const { return file != 0; }

    bool readChunk(int x, int z, unsigned char** dest, int* destLen);

    bool readChunkInto(int x, int z, unsigned char* buf, int cap,
                       const unsigned char** data, int* dataLen);
    bool writeChunk(int x, int z, const unsigned char* data, int len);

    bool has(int x, int z) const { return file && offsets[(x & 31) + (z & 31) * 32] != 0; }
    bool ioFailed() const { return shortRead || !file || ferror(file); }

    int reservedBytes(int x, int z) const;
#if defined(PLATFORM_WII) || defined(PLATFORM_PC) || defined(PLATFORM_3DS) || defined(PLATFORM_XBOX)
    bool sync();
#endif
#if defined(PLATFORM_PC)

    void forgetAllIn(const RegionFile& src);
#endif
#if defined(PLATFORM_GC)
    void forgetChunk(int x, int z);
#endif

    static bool s_many;
    void writeTable();

private:
    bool write(int sector, const unsigned char* data, int len);
    void close();

    bool sectorKnown(int i) const { return i >= 0 && i < knownSectors; }
    bool sectorIsFree(int i) const {
        return sectorKnown(i) && (freeBits[i >> 3] & (1 << (i & 7))) != 0;
    }
    void sectorSetFree(int i, bool f) {
        if (i < 0 || i >= RF_MAX_SECTORS) return;
        if (i >= knownSectors) knownSectors = i + 1;
        if (f) freeBits[i >> 3] |=  (unsigned char)(1 << (i & 7));
        else   freeBits[i >> 3] &= (unsigned char)~(1 << (i & 7));
    }

    mutable long at = -1;
    bool  shortRead = false;
    bool  tableOld = false;
    FILE* file;
    char  filename[320];
    int*  offsets;
    int*  emptyChunk;
    unsigned char* freeBits;
    int   knownSectors;
};

#endif
