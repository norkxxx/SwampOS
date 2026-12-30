#include "depot.h"
#include "storage.h"
#include "foreign.h"
#include "vm.h"
#include "elf.h"
#include "policy.h"
#include "audit.h"
#include "../applications/catalog/trust.h"
#include "../filesystem/ramfs/ramfs.h"
#include <string.h>
extern void console_number(uint64_t);
extern void console_write(const char *,size_t);
static void say(const char *s){console_write(s,strlen(s));}
static void line(const char *s){say(s);say("\n");}
static struct depot *store;
static uint8_t source[RAMFS_BYTES],stdin_bytes[RAMFS_BYTES];
static struct swp_meta details;
static const struct {const char *name,*file;} catalog[CATALOG_COUNT]={
 {"base","/pkg/base.swp"},{"hello","/pkg/hello.swp"},{"linux","/pkg/linux.swp"},
 {"win","/pkg/win.swp"},{"mac","/pkg/mac.swp"},{"count","/pkg/count.swp"}
};
static int ready(void){
 if(!store){
  store=(struct depot *)(uintptr_t)pmm_keep_run(&frames,(sizeof *store+4095)/4096);
  if(!store)return 0;
  depot_init(store,live_trust);
 }
 return 1;
}
static const uint8_t *load(const char *file,size_t *n){
 *n=0;
 if(*file=='/')return storage_package_source(file,n);
 return ramfs_read(&live_ramfs,file,source,sizeof source,n)?0:source;
}
static int put_file(const char *file,const char *expected){
 size_t n;const uint8_t *data=load(file,&n);
 if(!data){depot_abort(store);return CA_UNAVAILABLE;}
 const struct swp_meta *m=0;
 int rc=depot_put(store,data,n,&m);
 if(!rc&&expected&&strcmp(m->id.name,expected)){depot_abort(store);return CA_BAD_ITEM;}
 return rc;
}
static int execute(const uint8_t *data,size_t n,unsigned argc,const char *const *argv,int grant,int installed){
 struct elf_app a;
 const char *kind="SwampOS";
 int rc;
 if(elf_parse(data,n,&a)){
  if(!installed||argc!=1)return EXEC_PROFILE;
  struct user_image image={.code=a.code,.size=a.size,.offset=a.entry-USER_CODE,.grants=grant?CAP_CONSOLE:0,
                           .data=a.data,.data_files=a.data_files,.data_mem=a.data_mem};
  rc=user_run_native(&image,0,0);
 }else{
  enum abi profile;
  size_t bytes=0;
  if(argc>1&&argv[argc-1][0]=='<'){
   const char *path=argv[--argc]+1;
   if(!*path||ramfs_read(&live_ramfs,path,stdin_bytes,sizeof stdin_bytes,&bytes)){
    line("Cannot open input RAM file.");return EXEC_BAD;
   }
  }
  rc=foreign_run(data,n,argc,argv,grant,stdin_bytes,bytes,&profile);
  memset(stdin_bytes,0,bytes);
  kind=profile==ABI_LINUX?"Linux":profile==ABI_PE?"Win64":profile==ABI_DARWIN?"Darwin":"unknown";
 }
 say("ABI ");say(kind);
 if(rc<0)line(rc==EXEC_BUSY?" busy":rc==EXEC_PROFILE?" unsupported call":rc==EXEC_LIMIT?" execution limit":
              rc==EXEC_CPU?" CPU lacks SYSCALL":" unsupported image");
 else if(rc>=256){say(" fault ");console_number(rc-256);say("\n");}
 else{say(" exit ");console_number(rc);say("\n");}
 return rc;
}
static int run_installed(const struct swp_entry *e,unsigned argc,const char *const *argv,int *status){
 int rc=depot_recheck(store,e);if(rc)return rc;
 char path[STORE_NAME+4]="bin/";
 memcpy(path+4,e->meta.id.name,strlen(e->meta.id.name)+1);
 size_t n;const uint8_t *data=depot_member(e,path,&n);
 if(!data)return CA_BAD_ITEM;
 *status=execute(data,n,argc,argv,e->grant,1);
 return *status<0||*status>=256?CA_RUN_FAILED:0;
}
const char *catalog_name(unsigned index){return index<CATALOG_COUNT?catalog[index].name:0;}
const struct swp_entry *catalog_installed(unsigned index){
 return store&&index<CATALOG_COUNT?depot_lookup(store,catalog[index].name):0;
}
unsigned catalog_revision(void){return store?(unsigned)store->revision:0;}
const char *catalog_message(int code){
 if(code==CA_NEED_ROOT)return "Permission denied. Use su or sudo.";
 if(code==CA_UNAVAILABLE)return "Package source unavailable.";
 if(code==CA_BAD_ITEM)return "Wrong catalog item or missing entry point.";
 if(code==CA_RUN_FAILED)return "Application could not finish.";
 return depot_result(code);
}
static int verify(const char *file){
 size_t n;const uint8_t *p=load(file,&n);
 return p?swp_verify(&details,p,n,live_trust):CA_UNAVAILABLE;
}
static int log_change(int code){
 audit_add(&kernel_audit,30,code,catalog_revision());return code;
}
int catalog_action(unsigned i,enum catalog_action action,int root,int *status){
 if(i>=CATALOG_COUNT)return CA_BAD_ITEM;
 if(action!=CA_VERIFY&&action!=CA_RUN&&!root)return CA_NEED_ROOT;
 const char *name=catalog[i].name;
 int rc;
 if(action==CA_VERIFY){
  rc=verify(catalog[i].file);
  return !rc&&strcmp(details.id.name,name)?CA_BAD_ITEM:rc;
 }
 if(!ready())return SWP_NO_SPACE;
 if(action==CA_RUN)return run_installed(catalog_installed(i),1,&name,status);
 if(action==CA_ROLLBACK)return log_change(depot_rollback(store));
 if(action==CA_GRANT||action==CA_REVOKE)return log_change(depot_grant(store,name,action==CA_GRANT));
 if(action!=CA_ADD&&action!=CA_REMOVE&&action!=CA_UPDATE)return CA_BAD_ITEM;
 if(action==CA_UPDATE&&!catalog_installed(i))return SWP_NOT_FOUND;
 depot_begin(store);
 if(action==CA_REMOVE)rc=depot_delete(store,name);
 else{
  rc=i&&!catalog_installed(0)?put_file(catalog[0].file,"base"):0;
  if(!rc)rc=put_file(action==CA_UPDATE&&i==1?"/pkg/hello2.swp":catalog[i].file,name);
 }
 return log_change(rc?rc:depot_commit(store,0));
}
static void describe(const struct swp_meta *m,int verbose){
 say(m->id.name);say(" ");say(m->id.version);
 if(m->console)say(" requests console");
 say("\n");
 if(verbose){
  for(unsigned i=0;i<m->depends;i++){say("  needs ");say(m->dependencies[i].name);say("=");line(m->dependencies[i].version);}
  for(unsigned i=0;i<m->files;i++){say("  ");say(m->member[i].path);say(" bytes ");console_number(m->member[i].length);say("\n");}
 }
}
static void help(void){
 line("swp catalog | search NAME | verify FILE | plan FILE... | install NAME | install FILE... | add NAME | upgrade NAME");
 line("Use <RAMFILE as the last argument to bind stdin for a foreign program.");
 line("swp list | show NAME | remove NAME... | rollback | grant NAME console | revoke NAME");
 line("swp run NAME [args] | export NAME MEMBER NEW_RAM_NAME | exec FILE [args] | exec-console FILE [args]");
 line("Live RAM only. Files in /pkg or RAM. Use sudo for changes and exec-console.");
}
static int eq(const char *a,const char *b){return !strcmp(a,b);}
int depot_command(const char *s,int root){
 if(s[0]!='s'||s[1]!='w'||s[2]!='p'||(s[3]&&s[3]!=' '))return 0;
 char buf[192];const char *v[F_ARGUMENTS+1];
 if(strlen(s)>=sizeof buf){line("Line too long.");return 1;}
 memcpy(buf,s,strlen(s)+1);unsigned count=0;
 char *p=buf+3;
 while(*p){
  while(*p==' ')p++;
  if(!*p)break;
  if(count>=F_ARGUMENTS+1){line("Too many arguments.");return 1;}
  v[count++]=p;while(*p&&*p!=' ')p++;
  if(*p)*p++=0;
 }
 if(!count){help();return 0;}
 const char *op=v[0],*name=count>1?v[1]:"";
 if(eq(op,"inspect")||eq(op,"extract")||eq(op,"stage")||eq(op,"status")||eq(op,"undo"))return 0;
 if(eq(op,"help")){help();return 0;}
 int install=eq(op,"install"),remove=eq(op,"remove"),plan=eq(op,"plan");
 int grant=eq(op,"grant"),revoke=eq(op,"revoke"),add=eq(op,"add"),upgrade=eq(op,"upgrade");
 int rollback=eq(op,"rollback"),console=eq(op,"exec-console");
 if(!root&&(install||remove||grant||revoke||add||upgrade||rollback||console)){
  line(catalog_message(CA_NEED_ROOT));return 1;
 }
 int rc=0,status=0;
 if((eq(op,"catalog")&&count==1)||(eq(op,"search")&&count==2)){
  unsigned hits=0;
  for(unsigned i=0;i<CATALOG_COUNT;i++){
   if(count==2){
    const char *item=catalog_name(i);unsigned j=0;
    while(item[j]&&name[j]&&item[j]==name[j])j++;
    if(name[j])continue;
   }
   hits++;
   rc=catalog_action(i,CA_VERIFY,0,0);
   if(rc){say(catalog_name(i));say(" ");line(catalog_message(rc));}
   else{say(catalog_installed(i)?"[installed] ":"[available] ");describe(&details,0);}
  }
  if(!hits)line("No matching catalog entries.");
  return 1;
 }
 if(install&&count==2){
  for(unsigned i=0;i<CATALOG_COUNT;i++)if(eq(name,catalog_name(i))){install=0;add=1;break;}
 }
 if(eq(op,"verify")&&count==2){
  rc=verify(name);if(!rc){say("Signature and hashes OK: ");describe(&details,1);}
 }else if((eq(op,"exec")||console)&&count>=2){
  size_t n;const uint8_t *data=load(name,&n);
  if(!data)rc=CA_UNAVAILABLE;
  else if(execute(data,n,count-1,v+1,console,0)==EXEC_PROFILE)rc=CA_BAD_ITEM;
 }else if(!ready())rc=SWP_NO_SPACE;
 else if((install||plan||remove)&&count>1&&count<=STORE_SLOTS+1){
  depot_begin(store);
  for(unsigned i=1;i<count&&!rc;i++)rc=remove?depot_delete(store,v[i]):put_file(v[i],0);
  if(!rc)rc=depot_commit(store,plan);
  if(!plan)log_change(rc);
  if(!rc)line(plan?"Plan OK, no changes.":"Transaction committed.");
 }else if((add||upgrade)&&count==2){
  unsigned i=0;while(i<CATALOG_COUNT&&!eq(name,catalog_name(i)))i++;
  rc=catalog_action(i,add?CA_ADD:CA_UPDATE,root,&status);
  if(!rc)line("Transaction committed.");
 }else if(rollback&&count==1){
  rc=log_change(depot_rollback(store));if(!rc)line("Rolled back. Grants cleared.");
 }else if((grant&&count==3&&eq(v[2],"console"))||(revoke&&count==2)){
  rc=log_change(depot_grant(store,name,grant));if(!rc)line(grant?"Console granted.":"Console revoked.");
 }else if(eq(op,"list")&&count==1){
  say("Live generation ");console_number(store->revision);say("\n");
  for(unsigned i=0;i<STORE_SLOTS;i++){
   const struct swp_entry *e=depot_at(store,i);if(!e)continue;
   say(e->grant?"[console] ":"[-] ");describe(&e->meta,0);
  }
 }else if(eq(op,"run")&&count>=2)rc=run_installed(depot_lookup(store,name),count-1,v+1,&status);
 else if((eq(op,"show")&&count==2)||(eq(op,"export")&&count==4)){
  const struct swp_entry *e=depot_lookup(store,name);rc=depot_recheck(store,e);
  if(!rc&&count==2)describe(&e->meta,1);
  else if(!rc){
   size_t len,old;const uint8_t *data=depot_member(e,v[2],&len);
   if(!data||ramfs_read_at(&live_ramfs,v[3],0,0,0,&old)!=RAMFS_NOT_FOUND||ramfs_write(&live_ramfs,v[3],data,len))
    line("Export refused. Check member, size and destination.");
   else line("Exported to RAM.");
  }
 }else help();
 if(rc)line(catalog_message(rc));
 return 1;
}
