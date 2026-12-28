#include "packages.h"
#include "unpack.h"
#include "../filesystem/ramfs/ramfs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct ramfs live_ramfs;
static uint8_t input[PKG_LIMIT],out[PKG_LIMIT];
static size_t size;
static char logbuf[8192];
static size_t used;
void console_write(const char *p,size_t n){
 assert(n<sizeof logbuf-used);
 memcpy(logbuf+used,p,n);used+=n;logbuf[used]=0;
}
void console_number(uint64_t n){(void)n;}
const uint8_t *storage_package_source(const char *s,size_t *n){
 *n=size;return !strcmp(s,"/test")?input:0;
}
static void command(const char *line,const char *expected){
 used=0;assert(package_command(line)&&strstr(logbuf,expected));
}
int main(int argc,char **argv){
 assert(argc>=3);
 FILE *f=fopen(argv[1],"rb");assert(f);
 size=fread(input,1,sizeof input,f);
 assert(fgetc(f)==EOF);fclose(f);
 struct package_data data={.input=input};
 struct package v;
 int ok=package_read(&v,&data,size);
 if(!strcmp(argv[2],"reject")){assert(!ok&&!v.count);return 0;}
 assert(ok&&v.count&&v.count<=PKG_MAX&&!strcmp(v.format,argv[2]));
 size_t n;
 int copied=package_copy(&v,&data,0,out,sizeof out,&n);
 if(argc==4&&!strncmp(argv[3],"stage-",6)){
  const char *test=argv[3]+6;
  assert(!ramfs_write(&live_ramfs,"keep","x",1));
  assert(package_stage(&v,input,size,"keep")!=STAGE_OK);
  assert(package_stage(&v,input,size,"../outside")!=STAGE_OK);
  if(!strcmp(test,"ok")){
   command("swp stage /test sample","Unpacked");
   command("swp status","sample");
   assert(ramfs_is_dir(&live_ramfs,"sample"));
   assert(ramfs_count(&live_ramfs)==v.count+1);
   size_t len;uint8_t actual[32];
   assert(!ramfs_read(&live_ramfs,"sample/usr/bin/demo",actual,sizeof actual,&len));
   assert(len==4&&!memcmp(actual,"demo",4));
   if(v.archive==ARCH_PACMAN)
    assert(!ramfs_read(&live_ramfs,"sample/_PKGINFO",actual,sizeof actual,&len));
   command("swp stage /test sample","new RAM directory");
   command("swp undo different","No matching");
   assert(!ramfs_write(&live_ramfs,"sample/usr/bin/demo","edit",4));
   command("swp undo sample","changed.");
   assert(!ramfs_write(&live_ramfs,"sample/usr/bin/demo","demo",4));
   assert(!ramfs_mkdir(&live_ramfs,"sample/user"));
   command("swp undo sample","changed.");
   assert(!ramfs_rmdir(&live_ramfs,"sample/user"));
   assert(!ramfs_write(&live_ramfs,"sample/keep","abc",3));
   command("swp undo sample","changed.");
   assert(!ramfs_remove(&live_ramfs,"sample/keep"));
   command("swp undo sample","Removed unchanged");
   command("swp status","No staged");
   command("swp undo sample","No matching");
  }else if(!strcmp(test,"capacity")){
   for(unsigned i=0;i<RAMFS_FILES-2;i++){
    char name[32];snprintf(name,sizeof name,"item%u",i);
    assert(!ramfs_write(&live_ramfs,name,"x",1));
   }
   assert(package_stage(&v,input,size,"sample")==STAGE_SPACE);
   assert(ramfs_count(&live_ramfs)==RAMFS_FILES-1&&!ramfs_is_dir(&live_ramfs,"sample"));
   return 0;
  }else{
   int code=!strcmp(test,"path")?STAGE_PATH:!strcmp(test,"kind")?STAGE_KIND:
    !strcmp(test,"large")?STAGE_SIZE:STAGE_CORRUPT;
   assert(package_stage(&v,input,size,"sample")==code);
  }
  assert(ramfs_count(&live_ramfs)==1);
  for(unsigned i=0;i<RAMFS_DIRS;i++)assert(!live_ramfs.dirs[i][0]);
  return 0;
 }
 if(argc==4&&!strcmp(argv[3],"crc")){
  assert(!copied&&!n);
  command("swp extract /test 1 output","refused");assert(!ramfs_count(&live_ramfs));return 0;
 }
 assert(copied&&n);
 if(argc==4)assert(n==strlen(argv[3])&&!memcmp(out,argv[3],n));
 command("swp inspect /test",argv[2]);
 command("swp extract /test 0 output","Expected");
 command("swp extract /test 1 ../bad","refused");
 command("swp extract /test 1 output","Extracted");
 command("swp extract /test 1 output","refused");
 assert(ramfs_count(&live_ramfs)==1);
 uint8_t readback[RAMFS_BYTES];size_t len;
 assert(!ramfs_read(&live_ramfs,"output",readback,sizeof readback,&len)&&len==n&&!memcmp(readback,out,n));
 if(size<=RAMFS_BYTES){
  assert(!ramfs_write(&live_ramfs,"not-an-app.txt",input,size));
  command("swp inspect not-an-app.txt",argv[2]);
 }
 if(n)assert(!package_copy(&v,&data,0,out,n-1,&len));
 assert(!package_copy(&v,&data,v.count,out,sizeof out,&len));
 for(size_t i=0;i<size;i+=1+size/200){
  package_read(&v,&data,i);
  for(unsigned j=0;j<v.count;j++)package_copy(&v,&data,j,out,sizeof out,&len);
 }
 for(size_t i=0;i<size;i+=1+size/1024){
  input[i]^=0xff;
  if(package_read(&v,&data,size))for(unsigned j=0;j<v.count;j++)package_copy(&v,&data,j,out,sizeof out,&len);
  input[i]^=0xff;
 }
 printf("PASS %s, bounded export, collision, mutation and prefix checks\n",argv[2]);
}
