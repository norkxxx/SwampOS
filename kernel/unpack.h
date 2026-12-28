#pragma once
#include <stddef.h>
#include <stdint.h>
enum wrapper {RAW_STREAM,GZIP_STREAM,ZLIB_STREAM};
uint32_t unpack_crc(const uint8_t *,size_t);
int unpack(const uint8_t *,size_t,enum wrapper,uint8_t *,size_t,size_t *);
