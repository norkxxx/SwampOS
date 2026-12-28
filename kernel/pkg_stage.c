/* Data-only extraction into a fresh RAM subtree. All RAMFS commands execute
 * synchronously on the Live seat. No reader can run inside this transaction.
 * Hold one exact source snapshot for conflict-checked undo. */
#include "packages.h"
#include "../filesystem/ramfs/ramfs.h"
struct journal {
 unsigned files,dirs;
 char file[PKG_MAX][RAMFS_NAME],dir[RAMFS_DIRS][RAMFS_NAME];
 size_t bytes;
};
static struct journal last,work;
static struct package view;
static uint8_t prior[PKG_LIMIT],block[RAMFS_BYTES];
static size_t prior_size;
static int same(const char *a,const char *b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static void copy(void *dst,const void *src,size_t n){
 const uint8_t *s=src;uint8_t *d=dst;while(n--)*d++=*s++;
}
static int join(char *out,const char *base,const char *child){
 unsigned i=0;
 while(base[i]){if(i+1>=RAMFS_NAME)return 0;out[i]=base[i];i++;}
 if(child){
  if(i+1>=RAMFS_NAME)return 0;
  out[i++]='/';
  for(;*child;child++){if(i+1>=RAMFS_NAME)return 0;out[i++]=*child;}
 }
 out[i]=0;return i!=0;
}
static void revert(struct ramfs *fs,struct journal *j){
 while(j->files)ramfs_remove(fs,j->file[--j->files]);
 while(j->dirs)ramfs_rmdir(fs,j->dir[--j->dirs]);
}
static int directory(struct ramfs *fs,const char *path){
 if(work.dirs>=RAMFS_DIRS||!join(work.dir[work.dirs],path,0))return 0;
 if(ramfs_mkdir(fs,path))return 0;
 work.dirs++;return 1;
}
static int assemble(struct ramfs *fs,const struct package *v,const struct package_data *data,const char *root){
 if(!directory(fs,root))return STAGE_DEST;
 for(unsigned i=0;i<v->count;i++){
  const char *path=v->items[i].name;
  if(path[0]=='.'&&path[1]=='/')path+=2;
  if(v->archive==ARCH_PACMAN){
   if(same(path,".PKGINFO"))path="_PKGINFO";
   if(same(path,".BUILDINFO"))path="_BUILDINFO";
   if(same(path,".MTREE"))path="_MTREE";
   if(same(path,".INSTALL"))path="_INSTALL";
  }
  char *out=work.file[work.files];
  if(!*path||!join(out,root,path))return STAGE_PATH;
  size_t n;
  /* The RAMFS validator rejects empty components, absolute or dotted
   * traversal, noncanonical characters, overlong names and excess depth. */
  if(ramfs_read_at(fs,out,0,0,0,&n)!=RAMFS_NOT_FOUND||ramfs_is_dir(fs,out))return STAGE_PATH;
  unsigned j=0;while(root[j])j++;
  for(j++;out[j];j++)if(out[j]=='/'){
   out[j]=0;
   int ok=ramfs_is_dir(fs,out)||directory(fs,out);
   out[j]='/';if(!ok)return STAGE_PATH;
  }
  if(v->items[i].size>sizeof block)return STAGE_SIZE;
  if(!package_copy(v,data,i,block,sizeof block,&n))return STAGE_CORRUPT;
  if(ramfs_write(fs,out,block,n))return STAGE_SPACE;
  work.files++;work.bytes+=n;
 }
 return STAGE_OK;
}
int package_stage_data(const struct package *v,const struct package_data *data,size_t size,const char *root){
 if(!root||!*root||!v->archive||!v->count||v->count>PKG_MAX||size>PKG_LIMIT)return STAGE_KIND;
 for(unsigned j=0;root[j];j++)if(root[j]=='/'||j>=RAMFS_COMPONENT)return STAGE_DEST;
 work.files=work.dirs=0;work.bytes=0;
 int r=assemble(&live_ramfs,v,data,root);
 if(r!=STAGE_OK){revert(&live_ramfs,&work);return r;}
 copy(&last,&work,sizeof last);copy(prior,data->input,size);prior_size=size;
 return STAGE_OK;
}
static int below(const char *s,const char *base){
 while(*base&&*s==*base){s++;base++;}return !*base&&*s=='/';
}
static int unchanged(const struct package_data *data){
 const struct ramfs *fs=&live_ramfs;
 const char *root=last.dir[0];
 unsigned dirs=0,files=0;
 for(unsigned i=0;i<RAMFS_DIRS;i++){
  const char *name=fs->dirs[i];if(same(name,root)||below(name,root))dirs++;
 }
 for(unsigned i=0;i<RAMFS_FILES;i++)if(fs->entries[i].used&&below(fs->entries[i].name,root))files++;
 if(last.dirs!=dirs||last.files!=files||view.count!=files)return 0;
 for(unsigned i=0;i<dirs;i++)if(!ramfs_is_dir(fs,last.dir[i]))return 0;
 for(unsigned i=0;i<files;i++){
  size_t n;
  if(!package_copy(&view,data,i,block,sizeof block,&n))return 0;
  unsigned j=0;
  while(j<RAMFS_FILES&&(!fs->entries[j].used||!same(last.file[i],fs->entries[j].name)))j++;
  if(j==RAMFS_FILES||n!=fs->entries[j].length)return 0;
  for(size_t k=0;k<n;k++)if(block[k]!=fs->entries[j].data[k])return 0;
 }
 return 1;
}
int package_undo(struct package_data *scratch,const char *root){
 if(!last.dirs||!root||!same(root,last.dir[0]))return STAGE_NO_RECORD;
 scratch->input=prior;
 if(!package_read(&view,scratch,prior_size)||!unchanged(scratch))return STAGE_CHANGED;
 revert(&live_ramfs,&last);last.bytes=0;
 for(size_t i=0;i<prior_size;i++)prior[i]=0;
 prior_size=0;return STAGE_UNDONE;
}
const char *package_last(unsigned *count,size_t *size){
 *count=last.files;*size=last.bytes;
 return last.dirs?last.dir[0]:0;
}
const char *package_result(int r){
 static const char *const labels[]={
 "No operation","Unpacked to RAM. No code ran.","Choose a new RAM directory.",
 "Unsafe path, duplicate or directory limit.","A file exceeds 8 KiB.",
 "Invalid data or CRC. Changes rolled back.","RAM full. Changes rolled back.",
 "Unsupported archive or special file.","No matching undo record.",
 "Files changed. Keeping the entire directory.","Removed unchanged RAM tree."
 };
 return (unsigned)r<sizeof labels/sizeof *labels?labels[r]:labels[0];
}
