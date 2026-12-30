#include "storage.h"
#include "persist.h"
#include "ext4.h"
#include "elf.h"
#include "user.h"
#include "vm.h"
#include "policy.h"
#include "guard.h"
#include "app_socket.h"
#include "swampwall.h"
#include "vpn_policy.h"
#include "audit.h"
#include "gpt.h"
#include "vfs.h"
#include "session.h"
#include "process.h"
#include "ramdisk.h"
#include "../filesystem/ramfs/import.h"
#include "../security/onion/resource.h"
static struct ramdisk live_disk;
static int live_mode(void){return boot_uefi&&((const struct swamp_bootinfo*)SWAMP_UEFI_INFO)->reserved==1;}
extern void console_write(const char *,size_t),console_number(uint64_t);
static struct gpt partition_table;
static struct vfs mounted;
static struct guard_table launch_guard;
static uint64_t guard_revision=1;
/* A grant is valid only for this mount. Tokens never repeat across remounts. */
static struct wall endpoints;
static uint64_t net_revision=1;
uint64_t storage_net_revision(void){return net_revision;}
static int guard_lookup(const char *,struct fs_inode *);
static void forget_permit(uint32_t);
/* Route policy is bound to the executable inode for this mount. It lives
 * independently of endpoint replacement. Changing policy invalidates grants
 * so that a rapid block/direct sequence cannot resurrect a live flow. */
static struct {
    uint32_t inode;
    enum vpn_mode mode;
} routes[WALL_MAX];

static enum vpn_mode route_for(uint32_t inode){
    for(unsigned i=0;i<WALL_MAX;i++)
        if(routes[i].inode==inode)return routes[i].mode;
    return VPN_DIRECT;
}

int storage_net_route(const char *path,int requested){
    struct fs_inode inode;
    if(!guard_lookup(path,&inode))return -1;
    if(requested==-1)return (int)route_for(inode.number);
    if(requested<VPN_BLOCK||requested>VPN_DIRECT)return -1;
    if((int)route_for(inode.number)==requested)return requested;
    unsigned slot=WALL_MAX;
    for(unsigned i=0;i<WALL_MAX;i++){
        if(routes[i].inode==inode.number){slot=i;break;}
        if(!routes[i].inode)slot=i;
    }
    if(slot==WALL_MAX)return -1;
    routes[slot].inode=requested==VPN_DIRECT?0:inode.number;
    routes[slot].mode=(enum vpn_mode)requested;
    forget_permit(inode.number);
    audit_add(&kernel_audit,6,0,((uint64_t)inode.number<<32)|((uint32_t)requested<<16));
    return requested;
}

static void forget_permit(uint32_t inode){
 net_revision++;
 if(inode)wall_revoke(&endpoints,inode);
 else endpoints=(struct wall){.serial=endpoints.serial};
}

static struct wall_rule to_rule(uint32_t inode,struct net_target t){
 struct wall_rule rule={.app=inode,.proto=t.protocol,.port=t.port};
 for(unsigned i=0;i<4;i++)rule.ip[i]=(uint8_t)(t.ip>>(24-8*i));
 return rule;
}

/* A denied slice stays denied even if access is restored before the next poll. */
static struct gui_client {
 int revoked;
 unsigned frames;
 const char *outcome;
 uint32_t inode;
 uint8_t volume_id[16];
} clients[GUI_CLIENTS];
#define fs mounted.fs
#define ready mounted.mounted
static uint8_t file[FS_MAX_FILE];
/* Shell runs synchronously. Separate staging avoids large kernel-stack objects. */
static struct resource_snapshot selected_resource;
_Static_assert(SESSION_DATA_MAX == FS_MAX_FILE, "resource size contract");
static uint8_t group_code[PROC_MAX][4096],group_data[PROC_MAX][4096];
static void say(const char*s){size_t n=0;while(s[n])n++;console_write(s,n);}
static int eq(const char*a,const char*b){while(*a&&*a==*b){a++;b++;}return *a==*b;}
static const char*arg(const char*s,const char*p){while(*p&&*s==*p){s++;p++;}return !*p&&*s?s:0;}
static void safe(const char*s,size_t n){while(n--){unsigned char c=(unsigned char)*s++;char out=(c>=32&&c<=126)||c=='\n'||c=='\t'?(char)c:'.';console_write(&out,1);}}
static void detach_volume(void){
 for(unsigned slot=0;slot<GUI_CLIENTS;slot++)if(user_gui_active(slot))clients[slot].revoked=1;
 forget_permit(0);
 for(unsigned i=0;i<WALL_MAX;i++)routes[i].inode=0;
 guard_revision++;
 vfs_unmount(&mounted);
}
int storage_init(void){struct blockdev dev;detach_volume();return (live_mode()?ramdisk_boot(&live_disk,&dev,(const struct swamp_bootinfo*)SWAMP_UEFI_INFO):ata_secondary_master(&dev))&&vfs_mount_demo(&mounted,&dev);}
static int load(const char*path,struct fs_inode*i){return ready&&ext4_lookup(&fs,path,i)&&(i->mode&0xf000)==0x8000&&ext4_read(&fs,i,0,file,i->size);}
const uint8_t *storage_package_source(const char *name,size_t *size){
 struct fs_inode i;
 if(!load(name,&i))return 0;
 *size=i.size;return file;
}
/* Restrict explicit grants before creating a user process or copying its resource. */
static int grant_ok(uint32_t ino,uint64_t requested){
 if(ready&&guard_allows(&launch_guard,mounted.volume_id,ino,requested))return 1;
 audit_add(&kernel_audit,5,-1,((uint64_t)ino<<32)|requested);
 say("Launch denied by SwampGuard.\n");return 0;
}
static int guard_lookup(const char *path,struct fs_inode *i){struct elf_app a;return path&&load(path,i)&&elf_parse(file,i->size,&a);}
int storage_guard_read(const char *path,uint64_t *mask,uint64_t *revision){
 struct fs_inode i;if(!mask||!revision||!guard_lookup(path,&i))return 0;
 *mask=guard_ceiling(&launch_guard,mounted.volume_id,i.number);*revision=guard_revision;return 1;
}
static int guard_update(const uint8_t volume_id[16],uint32_t ino,uint64_t mask,int remove){
 if(!ready||!(remove?guard_remove(&launch_guard,volume_id,ino):guard_set(&launch_guard,volume_id,ino,mask)))return 0;
 for(unsigned slot=0;slot<GUI_CLIENTS;slot++){
  struct gui_client *client=&clients[slot];
  if(user_gui_active(slot)&&client->inode==ino&&!guard_allows(&launch_guard,client->volume_id,ino,CAP_GUI))
   client->revoked=1;
 }
 if(remove||!(mask&CAP_NET))forget_permit(ino);
 guard_revision++;audit_add(&kernel_audit,6,0,((uint64_t)ino<<32)|(remove?CAP_ALL:mask));return 1;
}
int storage_guard_apply(const char *path,uint64_t mask,uint64_t revision){
 struct fs_inode i;if(revision!=guard_revision||(mask&~CAP_ALL)||!guard_lookup(path,&i))return 0;
 return guard_update(mounted.volume_id,i.number,mask,0);
}
int storage_net_dns(int mode){
 if(mode<VPN_BLOCK||mode>VPN_DIRECT||!vpn_dns_set(&endpoints,(enum vpn_mode)mode))return 0;
 net_revision++;
 audit_add(&kernel_audit,6,0,((uint64_t)53<<16)|(unsigned)mode);
 return 1;
}

/* Read the configured endpoint, even when the global lock is active.
 * A snapshot is never a capability. Launch still revalidates the permit. */
int storage_net_info(const char *path,struct net_target *out){
 struct fs_inode inode;
 if(!out)return -1;
 *out=(struct net_target){0};
 if(!guard_lookup(path,&inode))return -1;
 for(size_t i=0;i<endpoints.count;i++){
  const struct wall_rule *r=&endpoints.rules[i];
  if(r->app!=inode.number)continue;
  out->protocol=r->proto;out->port=r->port;
  for(unsigned k=0;k<4;k++)out->ip=(out->ip<<8)|r->ip[k];
  break;
 }
 return (int)route_for(inode.number);
}

int storage_net_rule(const char *path,const struct net_target *peer){
 struct fs_inode inode;
 if(!guard_lookup(path,&inode))return 0;
 if(!peer){
  forget_permit(inode.number);
  audit_add(&kernel_audit,6,0,(uint64_t)inode.number<<32);
  return 1;
 }
 if(!net_target_valid(*peer)||!vpn_port_permitted(peer->port)||!grant_ok(inode.number,CAP_NET))return 0;
 struct wall_rule rule=to_rule(inode.number,*peer);
 if(wall_allow(&endpoints,rule.app,rule.ip,rule.proto,rule.port))return 1;
 /* A rejected replacement must leave any current grant intact. */
 struct wall next=endpoints;
 if(!wall_revoke(&next,inode.number)||!wall_grant(&next,&rule))return 0;
 endpoints=next;net_revision++;
 audit_add(&kernel_audit,6,0,((uint64_t)inode.number<<32)|CAP_NET);
 return 1;
}

int storage_net_valid(const struct net_permit *permit){
 if(!ready||!permit||!permit->token||!vpn_port_permitted(permit->peer.port)||
    !vpn_can_bypass(route_for(permit->inode))||!guard_allows(&launch_guard,mounted.volume_id,permit->inode,CAP_NET))return 0;
 struct wall_rule rule=to_rule(permit->inode,permit->peer);
 for(size_t i=0;i<endpoints.count;i++){
  if(endpoints.generation[i]==permit->token&&endpoints.rules[i].app==permit->inode)
   return wall_allow(&endpoints,rule.app,rule.ip,rule.proto,rule.port);
 }
 return 0;
}

int storage_net_image(const char *path,struct net_permit *permit,struct user_image *image){
 struct fs_inode inode;
 struct elf_app app;
 if(!load(path,&inode)||!elf_parse(file,inode.size,&app))return 0;
 *permit=(struct net_permit){.inode=inode.number};
 for(size_t i=0;i<endpoints.count;i++){
  const struct wall_rule *rule=&endpoints.rules[i];
  if(rule->app!=inode.number)continue;
  struct net_target peer={.protocol=rule->proto,.port=rule->port};
  for(unsigned k=0;k<4;k++)peer.ip=(peer.ip<<8)|rule->ip[k];
  struct net_permit match={endpoints.generation[i],inode.number,peer};
  if(storage_net_valid(&match))*permit=match;
  break;
 }
 *image=(struct user_image){.code=app.code,.size=app.size,.offset=app.entry-USER_CODE,
         .grants=permit->token?CAP_NET:0,.data=app.data,
         .data_files=app.data_files,.data_mem=app.data_mem};
 return 1;
}

static int guard_command(const char *s){
 const char *p;unsigned mode;
 if(eq(s,"guard-list")){static const char hex[]="0123456789abcdef";say("SwampGuard ceilings: console=1 data=2 IPC=4 scratch=8 GUI=32 network=64\n");for(unsigned j=0;j<GUARD_MAX;j++)if(launch_guard.entry[j].inode){say("volume=");for(unsigned k=0;k<16;k++){char b[2]={hex[launch_guard.entry[j].volume_id[k]>>4],hex[launch_guard.entry[j].volume_id[k]&15]};console_write(b,2);}say(" inode=");console_number(launch_guard.entry[j].inode);say(" ceiling=");console_number(launch_guard.entry[j].ceiling);say("\n");}return 1;}
 if((p=arg(s,"guard-set ")))mode=1;else if((p=arg(s,"guard-show ")))mode=2;else if((p=arg(s,"guard-reset ")))mode=3;else return 0;
 char path[128];size_t n=0;while(*p&&*p!=' '&&n+1<sizeof path)path[n++]=*p++;path[n]=0;
 uint64_t mask=0;int valid=n&& (mode==1?(*p==' '&&guard_parse_mask(p+1,&mask)):!*p);
 struct fs_inode i;
 if(!valid||!guard_lookup(path,&i)){say("Invalid guard request or ELF.\n");return 1;}
 if(mode==2){say("SwampGuard ceiling: ");console_number(guard_ceiling(&launch_guard,mounted.volume_id,i.number));say("\n");return 1;}
 if(guard_update(mounted.volume_id,i.number,mask,mode==3)){
  say("Guard policy updated.\n");
 }else say("Guard update rejected (full or absent).\n");return 1;
}
int storage_selftest(void){struct fs_inode i;struct elf_app a;if(!load("/pattern.bin",&i)||i.size!=9000)return 0;for(unsigned j=0;j<i.size;j++)if(file[j]!=(uint8_t)(j*31u+7u))return 0;if(!load("/bin/hello",&i)||!elf_parse(file,i.size,&a))return 0;return a.size>0;}
int storage_gui_demo(unsigned char*out,size_t n){struct fs_inode i;struct elf_app a;if(!out||n!=GUI_FRAME_BYTES||!load("/bin/gui-demo",&i)||!elf_parse(file,i.size,&a)||!grant_ok(i.number,CAP_GUI))return -1;struct user_image im={.code=a.code,.size=a.size,.offset=a.entry-USER_CODE,.grants=CAP_GUI,.data=a.data,.data_files=a.data_files,.data_mem=a.data_mem};return user_run_gui(&im,out,n);}
int storage_gui_start(unsigned slot){struct fs_inode i;struct elf_app a;
 if(slot>=GUI_CLIENTS)return 0;
 struct gui_client *client=&clients[slot];
 if(user_gui_active(slot)||!load(slot==0?"/bin/gui-demo":"/bin/gui-wave",&i)||!elf_parse(file,i.size,&a)||!grant_ok(i.number,CAP_GUI))return 0;
 struct user_image im={.code=a.code,.size=a.size,.offset=a.entry-USER_CODE,.grants=CAP_GUI,.data=a.data,.data_files=a.data_files,.data_mem=a.data_mem};
 if(!user_gui_start(slot,&im))return 0;
 client->inode=i.number;for(unsigned j=0;j<16;j++)client->volume_id[j]=mounted.volume_id[j];client->revoked=0;
 client->frames=0;client->outcome="stopped";return 1;
}
int storage_gui_poll(unsigned slot,unsigned char*out,size_t n,int*published){
 if(slot>=GUI_CLIENTS||!published)return -1;
 struct gui_client *client=&clients[slot];
 *published=0;
 if(!user_gui_active(slot))return -1;
 unsigned volume_diff=0;for(unsigned j=0;j<16;j++)volume_diff|=(unsigned)(client->volume_id[j]^mounted.volume_id[j]);
 if(client->revoked||!ready||volume_diff||!guard_allows(&launch_guard,client->volume_id,client->inode,CAP_GUI)){
  user_gui_cancel(slot);
  client->outcome="revoked";
  audit_add(&kernel_audit,5,-125,client->inode);
  return -1;
 }
 int rc=user_gui_step(slot,out,n,published);
 if(*published)client->frames++;
 if(!user_gui_active(slot))client->outcome=rc==1?"completed":"failed";
 return rc;
}
static int visit(void *ctx,const char*name,size_t n,uint32_t ino){(void)ctx;safe(name,n);say("  inode=");console_number(ino);say("\n");return 1;}
int storage_command(const char*s){const char*p=0;struct fs_inode i;
 if(persist_command(s))return 1;
 if(guard_command(s))return 1;
 if(eq(s,"mount-live")){say(live_mode()&&storage_init()?"Live EXT4 mounted read-only.\n":"Live volume unavailable.\n");return 1;}
 if(live_mode()&&(eq(s,"gpt")||arg(s,"mount-gpt "))){say("Physical disk access disabled in Live mode.\n");return 1;}
 if(eq(s,"ata-info")){if(live_mode()){say("Physical disk access disabled in Live mode.\n");return 1;}struct blockdev dev;if(!ata_secondary_master(&dev)){say("No supported secondary IDE disk.\n");return 1;}say("Read-only ATA sectors: ");console_number(dev.sectors);say(" (512 bytes each)\n");return 1;}
 if(eq(s,"gpt")){struct blockdev dev;if(!ata_secondary_master(&dev)||!gpt_read(&dev,&partition_table)){say("No validated GPT on secondary IDE disk.\n");return 1;}for(unsigned j=0;j<partition_table.count;j++){say("Partition LBA ");console_number(partition_table.parts[j].first);say(" - ");console_number(partition_table.parts[j].last);say("\n");}return 1;}
 if(eq(s,"umount")){detach_volume();say("Volume unmounted.\n");return 1;}
 if((p=arg(s,"mount-gpt "))){detach_volume();unsigned index=0,digits=0;while(*p>='0'&&*p<='9'&&digits<3){index=index*10+(unsigned)(*p++-'0');digits++;}struct blockdev dev;if(*p||!digits||!index||index>128||!ata_secondary_master(&dev)||!gpt_read(&dev,&partition_table)||!vfs_mount_partition(&mounted,&dev,&partition_table,index-1))say("Mount denied or unsupported.\n");else say("GPT EXT4 mounted read-only.\n");return 1;}
 if(eq(s,"storage")){say(ready?(live_mode()?"EXT4 mounted: read-only RAM volume\n":"EXT4 mounted: read-only, secondary IDE master, lab data\n"):"No supported EXT4 volume.\n");return 1;}
 if((p=arg(s,"ramimport "))){char src[128],dst[RAMFS_NAME];size_t n=0,m=0;while(*p&&*p!=' '&&n+1<sizeof src)src[n++]=*p++;src[n]=0;if(*p!=' '){say("Usage: ramimport /source destination\n");return 1;}while(*p==' ')p++;while(*p&&*p!=' '&&m+1<sizeof dst)dst[m++]=*p++;dst[m]=0;if(*p||!n||!m||!ready){say("Import rejected or no volume.\n");return 1;}int r=ramfs_import_ext4(&live_ramfs,&fs,src,dst,file,sizeof file);say(r==0?"RAMIMPORT_OK\n":r==RAMFS_TOO_LARGE?"Import file too large.\n":"Import rejected.\n");return 1;}
 if(eq(s,"gui-status")){
  for(unsigned slot=0;slot<GUI_CLIENTS;slot++){
   struct gui_client *client=&clients[slot];
   say(slot==0?"GUI client: ":"Wave client: ");
   say(user_gui_active(slot)?(client->revoked?"revoking":"active"):(client->outcome?client->outcome:"idle"));
   say(" frames=");console_number(client->frames);say("\n");
  }
  return 1;
 }
 if(eq(s,"gui-async-test")){unsigned char out[GUI_FRAME_BYTES];unsigned count=0;int rc=-1;
  if(!user_gui_active(0)&&!user_gui_active(1)&&storage_gui_start(0)){for(unsigned i=0;i<100;i++){int published=0;rc=storage_gui_poll(0,out,sizeof out,&published);count+=(unsigned)published;if(rc)break;}if(user_gui_active(0))user_gui_cancel(0);}
  say(rc==1&&count==24?"GUI_ASYNC_TEST_OK\n":"GUI_ASYNC_TEST_FAIL\n");return 1;}
 if(eq(s,"gui-demo")){unsigned char out[GUI_FRAME_BYTES];say(storage_gui_demo(out,sizeof out)==0?"GUI_DEMO_OK\n":"GUI_DEMO_FAIL\n");return 1;}
 if(eq(s,"fscheck")){say(storage_selftest()?"STORAGE_TEST_OK\n":"STORAGE_TEST_FAIL\n");return 1;}
 if(eq(s,"ls")||(p=arg(s,"ls "))){if(eq(s,"ls"))p="/";if(!ready||!ext4_lookup(&fs,p,&i)||!ext4_list(&fs,&i,visit,0))say("Directory unavailable or unsupported.\n");return 1;}
 if((p=arg(s,"cat "))){if(!load(p,&i))say("File unavailable or unsupported.\n");else {size_t n=i.size>4096?4096:i.size;safe((const char*)file,n);say(i.size>n?"\n[truncated]\n":"\n");}return 1;}
 if((p=arg(s,"run-group "))){
  struct user_image images[PROC_MAX];int results[PROC_MAX];unsigned count=0;int ok=1;
  /* Each token has an explicit per-slot grant prefix: n=none, c=console, i=IPC, s=scratch; a=all three. */
  while(*p&&count<PROC_MAX){char mode=*p++;if(*p!=':'){ok=0;break;}p++;char path[128];size_t n=0;while(*p&&*p!=' '&&n<sizeof path-1)path[n++]=*p++;path[n]=0;
   uint64_t cap=mode=='n'?0:mode=='c'?CAP_CONSOLE:mode=='i'?CAP_IPC:mode=='s'?CAP_SCRATCH:mode=='a'?(CAP_CONSOLE|CAP_IPC|CAP_SCRATCH):UINT64_MAX;
   struct elf_app a;if(!n||(*p&&*p!=' ')||cap==UINT64_MAX||!load(path,&i)||!elf_parse(file,i.size,&a)||!grant_ok(i.number,cap)){ok=0;break;}for(size_t j=0;j<a.size;j++)group_code[count][j]=a.code[j];for(size_t j=0;j<a.data_files;j++)group_data[count][j]=a.data[j];images[count]=(struct user_image){.code=group_code[count],.size=a.size,.offset=a.entry-USER_CODE,.grants=cap,.data=group_data[count],.data_files=a.data_files,.data_mem=a.data_mem};count++;while(*p==' ')p++;
  }
  if(!ok||*p||count<2||!user_run_images(images,count,results))say("Group rejected.\n");else {say("Group results:");for(unsigned j=0;j<count;j++){say(" ");console_number((uint64_t)results[j]);}say("\n");}
  for(unsigned j=0;j<PROC_MAX;j++)for(unsigned k=0;k<4096;k++){((volatile uint8_t*)group_code[j])[k]=0;((volatile uint8_t*)group_data[j])[k]=0;}
  return 1;
 }
 if((p=arg(s,"run-pair "))){struct elf_app a;int results[2];if(!load(p,&i)||!elf_parse(file,i.size,&a)||!grant_ok(i.number,CAP_CONSOLE|CAP_IPC|CAP_SCRATCH)){say("Group rejected.\n");return 1;}struct user_image one={.code=a.code,.size=a.size,.offset=a.entry-USER_CODE,.grants=CAP_CONSOLE|CAP_IPC|CAP_SCRATCH,.data=a.data,.data_files=a.data_files,.data_mem=a.data_mem};struct user_image pair[2]={one,one};if(!user_run_images(pair,2,results)){say("Group rejected.\n");return 1;}say("Group results: ");console_number((uint64_t)results[0]);say(" ");console_number((uint64_t)results[1]);say("\n");return 1;}
 int console=0;if((p=arg(s,"run-resource-console ")))console=1;else p=arg(s,"run-resource ");
 if(p){struct resource_request req;struct elf_app a;
  if(!resource_parse(p,&req)||!load(req.app,&i)||!elf_parse(file,i.size,&a)){say("Resource launch rejected.\n");return 1;}
  if(!grant_ok(i.number,CAP_DATA|(console?CAP_CONSOLE:0)))return 1;
  if(!resource_prepare(&req,&live_ramfs,ready?&fs:0,&selected_resource)){say("Resource unavailable or too large.\n");return 1;}
  struct user_image im={.code=a.code,.size=a.size,.offset=a.entry-USER_CODE,.grants=CAP_DATA|(console?CAP_CONSOLE:0),.data=a.data,.data_files=a.data_files,.data_mem=a.data_mem};
  int r=user_run_native(&im,selected_resource.bytes,selected_resource.length);resource_clear(&selected_resource);say("App result: ");if(r<0)say("allocation failed");else console_number((uint64_t)r);say("\n");return 1;
 }
 uint64_t grant=0;if((p=arg(s,"run-scratch ")))grant=CAP_SCRATCH|CAP_CONSOLE;else if((p=arg(s,"run-data ")))grant=CAP_DATA|CAP_CONSOLE;else if((p=arg(s,"run-console ")))grant=CAP_CONSOLE;else p=arg(s,"run ");if(p){struct elf_app a;if(!load(p,&i)||!elf_parse(file,i.size,&a)){say("Rejected ELF.\n");return 1;}if(!grant_ok(i.number,grant))return 1;unsigned char data[SESSION_READ_MAX];size_t len=0;if(grant&CAP_DATA){struct fs_inode resource;if(!ext4_lookup(&fs,"/welcome.txt",&resource)||(resource.mode&0xf000)!=0x8000||resource.size>sizeof data||!ext4_read(&fs,&resource,0,data,resource.size)){say("Resource unavailable.\n");return 1;}len=resource.size;}struct user_image im={.code=a.code,.size=a.size,.offset=a.entry-USER_CODE,.grants=grant,.data=a.data,.data_files=a.data_files,.data_mem=a.data_mem};int r=user_run_native(&im,data,len);for(size_t j=0;j<len;j++)((volatile unsigned char*)data)[j]=0;say("App result: ");if(r<0)say("allocation failed");else console_number((uint64_t)r);say("\n");return 1;}return 0;
}

struct preview {char *out;size_t cap,n;};
static void preview_char(struct preview*p,char c){if(p->n+1<p->cap){p->out[p->n++]=c;p->out[p->n]=0;}}
static void preview_str(struct preview*p,const char*s){while(*s)preview_char(p,*s++);}
static int preview_entry(void *ctx,const char*name,size_t n,uint32_t ino){(void)ino;struct preview*p=ctx;for(size_t i=0;i<n;i++)preview_char(p,name[i]>=32&&name[i]<=126?name[i]:'.');preview_char(p,'\n');return 1;}
void storage_live_preview(unsigned which,char*out,size_t cap){if(!out||!cap)return;struct preview p={out,cap,0};out[0]=0;struct fs_inode i;
 if(!live_mode()||!ready){preview_str(&p,"No mounted Live EXT4 volume.");return;}
 if(which==2){if(!ext4_lookup(&fs,"/bin",&i)||!ext4_list(&fs,&i,preview_entry,&p))preview_str(&p,"Directory unavailable.");return;}
 if(!load(which==1?"/pattern.bin":"/welcome.txt",&i)){preview_str(&p,"File unavailable.");return;}
 if(which==1){static const char hex[]="0123456789ABCDEF";preview_str(&p,"HEX PREVIEW / FIRST 64 BYTES\n");for(unsigned j=0;j<i.size&&j<64;j++){preview_char(&p,hex[file[j]>>4]);preview_char(&p,hex[file[j]&15]);preview_char(&p,j%16==15?'\n':' ');}}
 else for(unsigned j=0;j<i.size&&j<256;j++){unsigned c=file[j];preview_char(&p,(c>=32&&c<=126)||c=='\n'?(char)c:'.');}
}
