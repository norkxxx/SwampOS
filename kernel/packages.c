#include "packages.h"
#include "storage.h"
#include "../filesystem/ramfs/ramfs.h"
extern void console_number(uint64_t);
extern void console_write(const char *,size_t);
static void say(const char*s){size_t n=0;while(s[n])n++;console_write(s,n);}

/* Single kernel seat. Reparse the same immutable snapshot at export because
 * shell commands can use the decoding workspace between GUI clicks. */
static struct package_data scratch;
static uint8_t ram_source[RAMFS_BYTES],exported[RAMFS_BYTES];
int package_preview(struct package *v,const uint8_t *source,size_t n){
 scratch.input=source;
 return package_read(v,&scratch,n);
}
int package_extract(const struct package *v,const struct package_data *d,unsigned i,const char *name){
 size_t n;
 if(ramfs_read_at(&live_ramfs,name,0,0,0,&n)!=RAMFS_NOT_FOUND)return 0;
 if(!package_copy(v,d,i,exported,sizeof exported,&n))return 0;
 return !ramfs_write(&live_ramfs,name,exported,n);
}
int package_save(struct package *v,const uint8_t *source,size_t n,unsigned i,const char *name){
 if(!package_preview(v,source,n)||i>=v->count)return 0;
 v->selected=i;
 return package_extract(v,&scratch,i,name);
}
int package_stage(struct package *pkg,const uint8_t *p,size_t n,const char *root){
 if(!p||!package_preview(pkg,p,n))return STAGE_KIND;
 return package_stage_data(pkg,&scratch,n,root);
}
int package_revert(const char *root){return package_undo(&scratch,root);}
static const char *word(const char *s,char *buf,size_t cap){
 while(*s==' ')s++;
 unsigned i=0;
 while(*s&&*s!=' '&&i+1<cap)buf[i++]=*s++;
 buf[i]=0;return s;
}
static int eq(const char *s,const char *t){
 while(*s&&*s==*t){s++;t++;}
 return *s==*t;
}
int package_command(const char *s){
 if(s[0]!='s'||s[1]!='w'||s[2]!='p'||(s[3]&&s[3]!=' '))return 0;
 char op[16],name[128];
 static struct package pkg;
 s=word(s+3,op,sizeof op);
 s=word(s,name,sizeof name);
 if(eq(op,"status")&&!*name&&!*s){
  unsigned count;size_t bytes;
  const char *root=package_last(&count,&bytes);
  if(!root)say("No staged directory with undo.\n");
  else{
   say("Last RAM stage: ");say(root);say("  files ");console_number(count);
   say("  bytes ");console_number(bytes);say("\n");
  }
  return 1;
 }
 if(eq(op,"undo")&&*name&&!*s){say(package_result(package_revert(name)));say("\n");return 1;}
 int save=eq(op,"extract"),stage=eq(op,"stage");
 if((!stage&&!save&&(!eq(op,"inspect")||*s))||!*name||(*s&&*s!=' ')){
  say("swp inspect FILE | swp extract FILE INDEX NEW_RAM_NAME\nswp stage FILE NEW_DIR | swp status | swp undo DIR\n");return 1;
 }
 size_t n=0;
 const uint8_t *source=name[0]=='/'?storage_package_source(name,&n):
   ramfs_read(&live_ramfs,name,ram_source,sizeof ram_source,&n)?0:ram_source;
 if(!source||!package_preview(&pkg,source,n)){
  say("Unavailable, invalid or unsupported file.\n");return 1;
 }
 if(stage){
  while(*s==' ')s++;
  say(package_result(package_stage_data(&pkg,&scratch,n,s)));say("\n");return 1;
 }
 if(save){
  while(*s==' ')s++;
  unsigned i=0;
  while(*s>='0'&&*s<='9'&&i<=PKG_MAX)i=i*10+(*s++-'0');
  if(*s!=' '||!i||i>pkg.count){say("Expected a member number from swp inspect.\n");return 1;}
  while(*s==' ')s++;
  if(!package_extract(&pkg,&scratch,i-1,s))say("Export refused. Check CRC, size and unused RAM name.\n");
  else say("Extracted to RAM.\n");
  return 1;
 }
 say(pkg.format);say("  ");say(pkg.info);say("\n");
 for(unsigned i=0;i<pkg.count;i++){
  console_number(i+1);say("  ");say(pkg.items[i].name);say("  ");console_number(pkg.items[i].size);say(" bytes\n");
 }
 say("Inspection only. No package installed or executed.\n");return 1;
}
