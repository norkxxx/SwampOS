#pragma once
#include <stddef.h>
#include <stdint.h>
#define PKG_LIMIT 65536u
#define PKG_MAX 32u
enum archive_type {ARCH_NONE,ARCH_DEB,ARCH_TAR,ARCH_PACMAN,ARCH_ZIP};
enum stage_result {STAGE_NONE,STAGE_OK,STAGE_DEST,STAGE_PATH,STAGE_SIZE,STAGE_CORRUPT,
 STAGE_SPACE,STAGE_KIND,STAGE_NO_RECORD,STAGE_CHANGED,STAGE_UNDONE};
struct piece {char name[96];size_t offset,size,packed;unsigned method,crc;};
struct package {
 const char *format,*info;
 unsigned count,selected,archive;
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

#define PKG_STAGE 23
#define PKG_UNDO 24
int package_stage_data(const struct package *,const struct package_data *,size_t,const char *);
int package_stage(struct package *,const uint8_t *,size_t,const char *);
int package_undo(struct package_data *,const char *);
int package_revert(const char *);
const char *package_last(unsigned *,size_t *);
const char *package_result(int);
