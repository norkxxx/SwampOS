#pragma once
#include "tools.h"
#define TRANSFER_FILES 25
#define TRASH_LIMIT 4
enum file_command {
 FILE_NEW=650,FILE_FOLDER,FILE_RENAME,FILE_COPY,FILE_TRASH,FILE_RESTORE,FILE_OPEN,
 FILE_APPLY,FILE_CANCEL,FILE_ERASE,FILE_PICK,FILE_LAST=FILE_PICK+TRASH_LIMIT,FILE_INSPECT,
 DIR_SHOW,DIR_ALL,DIR_BACK,DIR_OPEN=1300
};
enum file_kind {FILE_BINARY,FILE_TEXT,FILE_ART,FILE_BMP,FILE_QUICK};
enum file_notice {F_NONE,F_DONE,F_STALE,F_INVALID,F_FULL,F_EXISTS,F_PARENT,F_STORED,F_RESTORED,F_NONEMPTY,F_EMPTY};
struct file_copy {char path[RAMFS_NAME];size_t n;uint8_t data[RAMFS_BYTES];};
struct file_browser {
 struct file_copy original,trash[TRASH_LIMIT];
 char draft[RAMFS_NAME],select[RAMFS_NAME];
 unsigned edit,length,status,count,slot,confirm;
};
unsigned files_kind(const char *,const uint8_t *,size_t);
int files_begin(struct file_browser *,const struct tools_state *,int);
int files_key(struct file_browser *,int);
int files_commit(struct file_browser *,struct ramfs *);
void files_refresh(struct file_browser *,struct tools_state *);
