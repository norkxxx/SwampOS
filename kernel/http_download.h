#pragma once
#include "../filesystem/ramfs/ramfs.h"
#define HTTP_HEADER_BYTES 2048u
struct http_capture {
    uint8_t bytes[HTTP_HEADER_BYTES+RAMFS_BYTES];
    size_t used;
    int overflow;
    char name[RAMFS_NAME];
};
int http_save(struct ramfs *,const struct http_capture *);
