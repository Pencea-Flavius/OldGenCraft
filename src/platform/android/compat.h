
#pragma once
#include <cstdio>
FILE* androidMemOpen(const void* p, size_t n);
#define fmemopen(p, n, mode) androidMemOpen(p, n)

FILE* androidOpen(const char* path, const char* mode);
#define fopen(path, mode) androidOpen(path, mode)
