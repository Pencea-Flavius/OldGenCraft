
#pragma once

void aramRead(void* ram, unsigned int aram, unsigned int bytes);
void aramWrite(const void* ram, unsigned int aram, unsigned int bytes);

bool aramMount(unsigned int keep);

unsigned int aramAlloc(unsigned int bytes);

unsigned int aramDiskFree();

enum { GC_CARD_OK, GC_CARD_NONE, GC_CARD_FULL, GC_CARD_ERROR };
int cardMount();

bool cardFlush();

void cardFlushSoon();
bool cardBusy();
bool cardFailed();
void cardFlushIdle();
const unsigned int CARD_ARAM = 64 * 8192;

bool fatFormat(unsigned int sectors, bool (*write)(unsigned int sector, unsigned int n, const void* data));

const char* gcAssetBase();
const char* gcSaveBase();
bool gcCanSave();
unsigned int gcSaveFree();

void gcWriteLater(const char* path, char* text, unsigned int size);
