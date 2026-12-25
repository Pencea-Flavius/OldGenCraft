
#pragma once
#include <cstddef>
struct mpg123_handle;
enum { MPG123_OK = 0, MPG123_DONE = -12, MPG123_NEW_FORMAT = -11, MPG123_ERR = -1 };
enum { MPG123_FLAGS, MPG123_FORCE_STEREO = 0, MPG123_QUIET = 0, MPG123_STEREO = 2, MPG123_ENC_SIGNED_16 = 0 };
static inline int mpg123_init() { return 0; }
mpg123_handle* mpg123_new(const char*, int*);
static inline int mpg123_param(mpg123_handle*, int, long, double) { return 0; }
static inline int mpg123_format_none(mpg123_handle*) { return 0; }
static inline int mpg123_format(mpg123_handle*, long, int, int) { return 0; }
int  mpg123_open_feed(mpg123_handle*);
int  mpg123_feed(mpg123_handle*, const unsigned char*, size_t);
int  mpg123_read(mpg123_handle*, unsigned char* out, size_t cap, size_t* done);
static inline int mpg123_close(mpg123_handle*) { return 0; }
void mpg123_delete(mpg123_handle*);
