#pragma once
#include <stddef.h>
#include <stdint.h>
#define PKG_LIMIT 65536u
#define PKG_MAX 32u
struct piece {char name[96];size_t offset,size,packed;unsigned method,crc;};
struct package {
 const char *format,*info;
 unsigned count,selected;
 struct piece items[PKG_MAX];
};
struct package_data {const uint8_t *input;uint8_t decoded[PKG_LIMIT];};
int package_read(struct package *,struct package_data *,size_t);
int package_copy(const struct package *,const struct package_data *,unsigned,uint8_t *,size_t,size_t *);
int package_extract(const struct package *,const struct package_data *,unsigned,const char *);
int package_command(const char *);
#define PKG_INSPECT 16
#define PKG_EXPORT 17
int package_preview(struct package *,const uint8_t *,size_t);
int package_save(struct package *,const uint8_t *,size_t,unsigned,const char *);
