/* Offline qualification of actual files from a completed Live volume. */
#include "../kernel/depot.h"
#include "../kernel/ext4.h"
#include "../kernel/elf.h"
#include "../kernel/foreign.h"
#include "../applications/catalog/trust.h"
#include "../filesystem/ramfs/ramfs.h"
#include <stdio.h>
#include <assert.h>
#include <string.h>
static unsigned char image[8*1024*1024],raw[PKG_LIMIT],other[PKG_LIMIT];
static struct ext4 volume;
static struct depot depot;
static struct package view;
static struct package_data work;
static struct foreign app;
struct ramfs live_ramfs;

static int read_blocks(void *ctx,uint64_t lba,unsigned count,void *out){
 (void)ctx;assert(lba<=sizeof image/512&&count<=sizeof image/512-lba);
 memcpy(out,image+lba*512,count*512);return 1;
}
static size_t load(const char *path,uint8_t *dest){
 struct fs_inode node;
 assert(ext4_lookup(&volume,path,&node)&&node.size>0&&node.size<=PKG_LIMIT);
 assert(ext4_read(&volume,&node,0,dest,node.size));return node.size;
}
static void install(const char *path,const char *name){
 size_t size=load(path,raw);const struct swp_meta *meta;
 assert(depot_put(&depot,raw,size,&meta)==SWP_OK);
 assert(!strcmp(meta->id.name,name));
}
static void compare(const char *name,const char *entry,const char *file,enum abi expected){
 const struct swp_entry *e=depot_lookup(&depot,name);
 size_t n;const uint8_t *p=depot_member(e,entry,&n);
 assert(e&&p&&!depot_recheck(&depot,e));
 if(file)assert(n==load(file,raw)&&!memcmp(raw,p,n));
 assert(foreign_init(&app));
 assert(foreign_load(&app,p,n,1,&name)&&app.abi==expected);
 foreign_destroy(&app);
}
int main(int argc,char **argv){
 assert(argc==2);
 FILE *f=fopen(argv[1],"rb");assert(f&&fread(image,1,sizeof image,f)==sizeof image&&fgetc(f)==EOF);fclose(f);
 struct blockdev dev={0,sizeof image/512,read_blocks};
 assert(ext4_mount(&volume,&dev));
 depot_init(&depot,live_trust);depot_begin(&depot);
 install("/pkg/hello.swp","hello");install("/pkg/base.swp","base");
 install("/pkg/linux.swp","linux");install("/pkg/win.swp","win");
 install("/pkg/mac.swp","mac");install("/pkg/count.swp","count");
 assert(depot_commit(&depot,0)==SWP_OK);
 compare("linux","bin/linux","/pkg/linux.elf",ABI_LINUX);
 compare("win","bin/win","/pkg/win.exe",ABI_PE);
 compare("mac","bin/mac","/pkg/mac.macho",ABI_DARWIN);
 compare("count","bin/count",0,ABI_LINUX);
 size_t n;struct elf_app native;
 const uint8_t *p=depot_member(depot_lookup(&depot,"hello"),"bin/hello",&n);
 assert(elf_parse(p,n,&native));
 depot_begin(&depot);install("/pkg/hello2.swp","hello");
 assert(!depot_commit(&depot,0));
 p=depot_member(depot_lookup(&depot,"hello"),"bin/hello",&n);
 assert(elf_parse(p,n,&native));assert(!depot_rollback(&depot));
 assert(!strcmp(depot_lookup(&depot,"hello")->meta.id.version,"1.0.0"));
 size_t len=load("/pkg/count.deb",raw);
 work.input=raw;assert(package_read(&view,&work,len)&&view.archive==ARCH_DEB);
 assert(package_stage_data(&view,&work,len,"wc")==STAGE_OK);
 assert(!ramfs_read(&live_ramfs,"wc/usr/bin/count",other,sizeof other,&len));
 p=depot_member(depot_lookup(&depot,"count"),"bin/count",&n);
 assert(p&&n==len&&!memcmp(p,other,len));
 assert(package_undo(&work,"wc")==STAGE_UNDONE&&!ramfs_count(&live_ramfs));
 puts("PASS: Live EXT4, seven verified SWPs, 4 loader profiles, upgrade, rollback, signed/DEB executable equality and undo");
}
