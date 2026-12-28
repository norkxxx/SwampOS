#include "files.h"
#include "engines.h"
#include "../../kernel/lineedit.h"

static unsigned text(char *to,const char *from){
 unsigned i=0;
 while(from[i]&&i+1<RAMFS_NAME){to[i]=from[i];i++;}
 to[i]=0;return i;
}
static void copy(void *dst,const void *src,size_t n){
 uint8_t *d=dst;const uint8_t *s=src;while(n--)*d++=*s++;
}
static int same(const char *a,const char *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static int notify(struct file_browser *b,int notice){b->status=notice;return 0;}
unsigned files_kind(const char *name,const uint8_t *p,size_t n){
 if(n>=4&&p[0]=='S'&&p[1]=='W'&&p[2]=='P'&&p[3]=='2')return FILE_ART;
 if(n>=54&&p[0]=='B'&&p[1]=='M'&&!p[6]&&!p[7]&&!p[8]&&!p[9])return FILE_BMP;
 if(n==PAINT_W*PAINT_H&&same(name,"paint.swpaint"))return FILE_QUICK;
 if(npp_valid_text((const char*)p,n))return FILE_TEXT;
 return FILE_BINARY;
}
int files_begin(struct file_browser *b,const struct tools_state *t,int cmd){
 b->confirm=b->status=b->length=0;b->draft[0]=0;
 if(cmd==FILE_CANCEL){b->edit=0;return 0;}
 if(cmd==FILE_RESTORE){
  if(!b->count)return notify(b,F_EMPTY);
  b->edit=cmd;b->slot=b->count-1;
  b->length=text(b->draft,b->trash[b->slot].path);return 0;
 }
 if(cmd==FILE_NEW||cmd==FILE_FOLDER){
  if(t->folder[0]){
   b->length=text(b->draft,t->folder);
   if(b->length<RAMFS_NAME-1)b->draft[b->length++]='/';
   b->draft[b->length]=0;
  }
  b->edit=cmd;return 0;
 }
 if(t->selected>=t->count)return notify(b,F_STALE);
 if(cmd==FILE_TRASH&&b->count==TRASH_LIMIT)return notify(b,F_NONEMPTY);
 if(cmd!=FILE_RENAME&&cmd!=FILE_COPY&&cmd!=FILE_TRASH)return 0;
 if(t->length>RAMFS_BYTES||t->length!=t->sizes[t->selected])return notify(b,F_STALE);
 b->edit=cmd;
 text(b->original.path,t->names[t->selected]);
 b->original.n=t->length;copy(b->original.data,t->bytes,t->length);
 b->length=text(b->draft,b->original.path);
 return 0;
}
int files_key(struct file_browser *b,int key){
 if(key==27||key==FILE_CANCEL){b->edit=b->confirm=b->status=0;return 0;}
 if(!b->edit)return 0;
 b->status=0;
 if(key==FILE_ERASE&&b->edit==FILE_RESTORE){
  if(b->confirm)return TRANSFER_FILES;
  b->confirm=1;return 0;
 }
 b->confirm=0;
 if(key==13||key==10||key==FILE_APPLY)return TRANSFER_FILES;
 if(key>=FILE_PICK&&key<FILE_LAST&&b->edit==FILE_RESTORE&&(unsigned)(key-FILE_PICK)<b->count){
  b->slot=key-FILE_PICK;b->length=text(b->draft,b->trash[b->slot].path);return 0;
 }
 if(b->edit==FILE_TRASH)return 0;
 if(key==8&&b->length)b->length--;
 if(key==KEY_DELETE)b->length=0;
 if(key>=32&&key<=126&&b->length<RAMFS_NAME-1)b->draft[b->length++]=(char)key;
 b->draft[b->length]=0;return 0;
}
static int original_matches(const struct ramfs *fs,const struct file_copy *source){
 for(unsigned i=0;i<RAMFS_FILES;i++){
  const struct ramfs_entry *entry=&fs->entries[i];
  if(!entry->used||!same(entry->name,source->path))continue;
  if(entry->length!=source->n)return 0;
  for(size_t j=0;j<source->n;j++)if(entry->data[j]!=source->data[j])return 0;
  return 1;
 }
 return 0;
}
static void remove_slot(struct file_browser *b){
 for(unsigned i=b->slot;i+1<b->count;i++)copy(&b->trash[i],&b->trash[i+1],sizeof b->trash[0]);
 volatile uint8_t *tail=(void*)&b->trash[--b->count];
 for(size_t i=0;i<sizeof b->trash[0];i++)tail[i]=0;
}
int files_commit(struct file_browser *b,struct ramfs *fs){
 int op=b->edit,result=RAMFS_OK;
 if(!op)return 0;
 if(op==FILE_RESTORE&&b->slot>=b->count)return notify(b,F_STALE);
 if(op>=FILE_RENAME&&op<=FILE_TRASH&&!original_matches(fs,&b->original))return notify(b,F_STALE);
 if(op==FILE_TRASH){
  if(b->count==TRASH_LIMIT)return notify(b,F_NONEMPTY);
  if(ramfs_remove(fs,b->original.path))return notify(b,F_STALE);
  struct file_copy *slot=&b->trash[b->count++];
  text(slot->path,b->original.path);slot->n=b->original.n;copy(slot->data,b->original.data,slot->n);
  b->status=F_STORED;
 }else if(op==FILE_RESTORE&&b->confirm){
  remove_slot(b);b->status=F_DONE;
 }else{
  size_t n;
  int probe=ramfs_read_at(fs,b->draft,0,0,0,&n);
  if(probe==RAMFS_INVALID)return notify(b,F_INVALID);
  if(probe!=RAMFS_NOT_FOUND||ramfs_is_dir(fs,b->draft))return notify(b,F_EXISTS);
  if(op==FILE_NEW)result=ramfs_write(fs,b->draft,0,0);
  else if(op==FILE_FOLDER)result=ramfs_mkdir(fs,b->draft);
  else if(op==FILE_COPY)result=ramfs_copy(fs,b->original.path,b->draft);
  else if(op==FILE_RENAME)result=ramfs_rename(fs,b->original.path,b->draft);
  else if(op==FILE_RESTORE){
   struct file_copy *slot=&b->trash[b->slot];
   result=ramfs_write(fs,b->draft,slot->data,slot->n);
   if(!result)remove_slot(b);
  }else return notify(b,F_INVALID);
  if(result)return notify(b,result==RAMFS_FULL?F_FULL:result==RAMFS_NOT_FOUND?F_PARENT:F_INVALID);
  if(op!=FILE_FOLDER)text(b->select,b->draft);
  b->status=op==FILE_RESTORE?F_RESTORED:F_DONE;
 }
 b->edit=b->confirm=0;return 1;
}
void files_refresh(struct file_browser *b,struct tools_state *t){
 if(!b->select[0])return;
 for(unsigned i=0;i<t->count;i++)if(same(t->names[i],b->select)){
  t->selected=i;t->offset=0;break;
 }
 b->select[0]=0;
}
