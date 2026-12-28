#pragma once
#include "../../filesystem/ramfs/ramfs.h"
#include "../../kernel/lineedit.h"
#include "engines.h"
#define ED_TABS 4
#define ED_VERSIONS 7
enum editor_action {
 ED_FIND=800,ED_REPLACE,ED_CASE,ED_NEXT,ED_ALL,ED_ONCE,ED_COPY,ED_CUT,ED_PASTE,
 ED_SELECT,ED_UNDO,ED_REDO,ED_AS,ED_NAME,ED_ACCEPT,ED_CANCEL,ED_LANGUAGE,
 ED_TAB,ED_FROM_FILES=ED_TAB+ED_TABS,ED_INDENT,ED_RELOAD,ED_SAVE,ED_OPEN_PATH
};
enum editor_result { ED_OK,ED_SAVED,ED_LOADED,ED_MISSING,ED_FULL,ED_NOT_TEXT,ED_NO_MATCH,
 ED_MATCH,ED_REPLACED,ED_CONFIRM,ED_CONFLICT,ED_COPIED,ED_BAD_NAME,ED_EMPTY,ED_IN_USE };
struct ed_buffer {
 char data[RAMFS_BYTES+1];
 unsigned len,cursor,anchor,revision;
};
struct document {
 struct ed_buffer versions[ED_VERSIONS];
 unsigned index,undo,redo,serial,saved,language,crlf;
 char path[RAMFS_NAME],original[RAMFS_BYTES+1];
 unsigned bound,original_len;
};
struct editor {
 struct document tabs[ED_TABS];
 unsigned tab,field,status,sensitive,group,count,indent;
 char find[RAMFS_NAME],replace[RAMFS_NAME],name[RAMFS_NAME];
 char scratch[RAMFS_BYTES+1],clip[RAMFS_BYTES+1];
 unsigned copied;
};
static inline const struct ed_buffer *editor_buffer(const struct editor *e){
 const struct document *d=&e->tabs[e->tab];return d->versions+d->index;
}
void editor_init(struct editor *);
int editor_input(struct editor *,int);
void editor_moved(struct editor *,const char *,const char *);
void editor_io(struct editor *,struct ramfs *,unsigned,const char *);
unsigned editor_line(const struct ed_buffer *,unsigned);
unsigned editor_position(const struct ed_buffer *,unsigned,unsigned);
void editor_coord(const struct ed_buffer *,unsigned *,unsigned *);
void editor_point(struct editor *,unsigned,unsigned,int);
void editor_mirror(const struct editor *,char *,unsigned *);
