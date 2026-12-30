#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../kernel/guard.h"
#include "../desktop/window.h"
#include "../kernel/guard_ui.h"
#include "../kernel/policy.h"
#include "../kernel/storage.h"
#include "../kernel/vpn_policy.h"
#include "../kernel/net_apps.h"
#include "../kernel/virtio_net.h"
#include "../kernel/fixture_disk.h"
#include "../kernel/ramdisk.h"
#include "../kernel/user.h"
#include "../kernel/audit.h"
#include "../filesystem/ramfs/ramfs.h"
unsigned boot_uefi;
const char *fixture_open(void){return "fixture absent";}
void fixture_close(void){}
int fixture_io(enum fixture_op op,unsigned lba,void *p){(void)op;(void)lba;(void)p;return 0;}
struct ramfs live_ramfs;
static unsigned char disk[8*1024*1024];
static struct ramdisk rd;
static unsigned native_runs,group_runs,gui_runs;
static uint64_t last_grants;
static char output[4096];static size_t used;
void console_write(const char *p,size_t n){assert(n<sizeof output-used);memcpy(output+used,p,n);used+=n;output[used]=0;}
void console_number(uint64_t n){char b[32];int l=snprintf(b,sizeof b,"%llu",(unsigned long long)n);console_write(b,(size_t)l);}
int ata_secondary_master(struct blockdev *d){return ramdisk_bind(&rd,d,disk,sizeof disk);}
int user_run_native(const struct user_image *a,const void *p,size_t n){assert(a&&a->code&&(!n||p));native_runs++;last_grants=a->grants;return 0;}
int user_run_images(const struct user_image *a,unsigned n,int *out){assert(a&&n>=2);group_runs++;for(unsigned i=0;i<n;i++)out[i]=0;return 1;}
int user_run_gui(const struct user_image *a,unsigned char *out,size_t n){assert(a->grants==CAP_GUI&&n==GUI_FRAME_BYTES);gui_runs++;memset(out,1,n);return 0;}
static unsigned async_live,async_steps,async_cancel;
int user_gui_active(unsigned slot){return slot==0&&async_live;}
int user_gui_start(unsigned slot,const struct user_image*a){assert(slot==0&&!async_live&&a->grants==CAP_GUI&&a->code);async_live=1;return 1;}
void user_gui_cancel(unsigned slot){assert(slot==0&&async_live);async_live=0;async_cancel++;}
int user_gui_step(unsigned slot,unsigned char*out,size_t n,int*published){assert(slot==0&&async_live&&n==GUI_FRAME_BYTES);async_steps++;memset(out,2,n);*published=1;return 0;}
static void cmd(const char*s,const char*expected){used=0;output[0]=0;assert(storage_command(s));if(!strstr(output,expected)){fprintf(stderr,"%s => %s, expected %s\n",s,output,expected);abort();}}
static void unit(void){struct guard_table t={0};uint64_t x=99;uint8_t volume[16]={1},other[16]={2},zero[16]={0};
 assert(!guard_parse_mask("16",&x)&&x==99);assert(!guard_parse_mask("-1",&x));assert(!guard_parse_mask("18446744073709551615",&x));assert(!guard_parse_mask("",&x));assert(!guard_parse_mask("1 ",&x));assert(guard_parse_mask("47",&x)&&x==47);assert(guard_parse_mask("111",&x)&&x==CAP_ALL);
 assert(!guard_allows(&t,zero,1,0)&&!guard_allows(&t,volume,0,0)&&!guard_allows(0,volume,1,0));
 for(unsigned i=1;i<=GUARD_MAX;i++)assert(guard_set(&t,volume,i,i&CAP_ALL));
 assert(!guard_set(&t,volume,GUARD_MAX+1,0));assert(!guard_set(&t,volume,1,16));assert(guard_set(&t,volume,1,0));assert(guard_remove(&t,volume,2));assert(guard_set(&t,volume,GUARD_MAX+1,0));
 for(unsigned i=0;i<100000;i++){uint32_t ino=1+i%GUARD_MAX;uint64_t mask=(i*313u)&CAP_ALL;uint64_t requested=(i*73u)&63u; if(!guard_set(&t,volume,ino,mask)){assert(ino==2);assert(guard_remove(&t,volume,GUARD_MAX+1));assert(guard_set(&t,volume,ino,mask));}assert(guard_ceiling(&t,volume,ino)==mask);assert(guard_allows(&t,volume,ino,requested)==(!(requested&~mask)));}
 /* The same inode number on a different EXT4 UUID must not inherit a profile. */
 struct guard_table isolated={0};assert(guard_set(&isolated,volume,42,CAP_CONSOLE));assert(guard_set(&isolated,other,42,CAP_DATA));
 assert(guard_ceiling(&isolated,volume,42)==CAP_CONSOLE);assert(guard_ceiling(&isolated,other,42)==CAP_DATA);
 assert(guard_allows(&isolated,volume,42,CAP_CONSOLE)&&!guard_allows(&isolated,volume,42,CAP_DATA));
 assert(guard_allows(&isolated,other,42,CAP_DATA)&&!guard_allows(&isolated,other,42,CAP_CONSOLE));
 assert(guard_remove(&isolated,volume,42));assert(guard_ceiling(&isolated,volume,42)==CAP_ALL&&guard_ceiling(&isolated,other,42)==CAP_DATA);
}
static uint32_t pixels[640*360+2];
static void editor_action(struct wm_state *w){if(w->action)assert(guard_editor_execute(&w->tools.guard,w->action));w->action=0;}
static void editor_key(struct wm_state*w,struct live_state*d,int k){assert(wm_key(w,d,k));editor_action(w);}
static void editor(void){
 struct wm_state w;struct live_state d;wm_init(&w);live_init(&d);wm_open(&w,TOOL_GUARD);struct guard_editor*g=&w.tools.guard;
 editor_key(&w,&d,'p');assert(g->editing&&g->valid&&g->actual==CAP_ALL);
 editor_key(&w,&d,'0');assert(!g->draft&&g->actual==CAP_ALL);uint64_t m=0,r=0;assert(storage_guard_read("/bin/hello",&m,&r)&&m==CAP_ALL);
 editor_key(&w,&d,'a');assert(g->valid&&g->status==1&&!g->actual);cmd("run-console /bin/hello","denied");
 editor_key(&w,&d,'1');cmd("guard-set /bin/hello 2","updated");editor_key(&w,&d,'a');assert(g->status==2&&!g->valid);cmd("guard-show /bin/hello","ceiling: 2");
 editor_key(&w,&d,'r');assert(g->actual==2&&g->valid);editor_key(&w,&d,'1');uint64_t prior=g->revision;cmd("umount","unmounted");assert(storage_init());assert(!storage_guard_apply("/bin/hello",3,prior));editor_key(&w,&d,'a');assert(!g->valid&&g->status==2);editor_key(&w,&d,'r');assert(g->actual==2);
 assert(!storage_guard_read("/welcome.txt",&m,&r));assert(!storage_guard_apply("/bin/hello",16,g->revision));
 cmd("guard-reset /bin/hello","updated");editor_key(&w,&d,'r');assert(g->actual==CAP_ALL);
 for(unsigned i=0;i<GUARD_UI_APPS;i++){assert(g->app==i&&g->valid);editor_key(&w,&d,'j');}assert(!g->app);
 // The graphical ceiling invalidates an existing endpoint token immediately.
 struct net_target peer={0x0a000202,4242,17,0};
 struct net_permit before,after;
 struct user_image image;
 editor_key(&w,&d,'k');
 assert(!strcmp(tools_guard_path(g->app),"/bin/http"));
 editor_key(&w,&d,'k');
 assert(!strcmp(tools_guard_path(g->app),"/bin/net-stream"));
 editor_key(&w,&d,'k');
 assert(!strcmp(tools_guard_path(g->app),"/bin/net-tcp"));
 editor_key(&w,&d,'k');
 assert(!strcmp(tools_guard_path(g->app),"/bin/net-udp"));
 assert(storage_net_rule("/bin/net-udp",&peer));
 assert(storage_net_image("/bin/net-udp",&before,&image)&&image.grants==CAP_NET);
 assert(storage_net_valid(&before));
 editor_key(&w,&d,'6');editor_key(&w,&d,'a');
 assert(!storage_net_valid(&before)&&!storage_net_rule("/bin/net-udp",&peer));
 editor_key(&w,&d,'6');editor_key(&w,&d,'a');
 assert(storage_net_image("/bin/net-udp",&after,&image)&&!image.grants&&!after.token);
 assert(storage_net_rule("/bin/net-udp",&peer));
 assert(storage_net_image("/bin/net-udp",&after,&image)&&after.token!=before.token);
 assert(!storage_net_valid(&before)&&storage_net_valid(&after));
 peer.port++;
 assert(storage_net_rule("/bin/net-udp",&peer)&&!storage_net_valid(&after));
 cmd("guard-reset /bin/net-udp","updated");
 for(int n=0;n<4;n++)editor_key(&w,&d,'j');
 assert(g->app==0);
 // Mouse row toggles and applies only after a distinct click; right half denies all without applying.
 struct wm_rect q=w.windows[TOOL_GUARD].rect;w.mouse_visible=1;w.mouse_x=q.x+25;w.mouse_y=q.y+78;
 wm_mouse(&w,&d,640,360,0,0,1);editor_action(&w);assert(g->draft==(CAP_ALL^CAP_CONSOLE));wm_mouse(&w,&d,640,360,0,0,0);
 w.mouse_x=q.x+q.w-15;w.mouse_y=q.y+q.h-39;wm_mouse(&w,&d,640,360,0,0,1);editor_action(&w);assert(!g->draft&&g->actual==CAP_ALL);wm_mouse(&w,&d,640,360,0,0,0);
 w.mouse_x=q.x+23;wm_mouse(&w,&d,640,360,0,0,1);editor_action(&w);assert(!g->actual&&g->status==1);wm_mouse(&w,&d,640,360,0,0,0);
 cmd("guard-reset /bin/hello","updated");editor_key(&w,&d,'r');editor_key(&w,&d,'2');
 struct surface surf={pixels+1,640*360,640,360,640};pixels[0]=pixels[640*360+1]=0x12345678;
 unsigned seed=17;for(unsigned i=0;i<50000;i++){seed=seed*1664525u+1013904223u;const char *keys="1234560jkrpa";struct guard_editor t=*g;unsigned action=tools_guard_key(&t,keys[(seed>>8)%12]);assert(t.app<GUARD_UI_APPS&&!(t.draft&~CAP_ALL)&&!(t.actual&~CAP_ALL));if(action==GUARD_UI_APPLY)assert(t.valid&&t.draft!=t.actual);if(action==GUARD_UI_READ)assert(!t.valid);if(i%500==0){struct wm_rect old=w.windows[TOOL_GUARD].rect;w.windows[TOOL_GUARD].rect=(struct wm_rect){0,0,160,100};assert(wm_render(&surf,&w,&d,(struct live_stats){0},1));w.windows[TOOL_GUARD].rect=old;}}
 assert(pixels[0]==0x12345678&&pixels[640*360+1]==0x12345678);assert(wm_render(&surf,&w,&d,(struct live_stats){0},1));FILE*f=fopen("build/awakens-guard.ppm","wb");assert(f);fprintf(f,"P6\n640 360\n255\n");for(unsigned i=1;i<=640*360;i++){uint32_t c=pixels[i];fputc(c>>16,f);fputc(c>>8,f);fputc(c,f);}assert(!fclose(f));
 wm_close(&w,TOOL_GUARD);assert(!g->editing&&!g->valid);puts("PASS: graphical policy editor, staged edits, key and mouse, stale shell/remount protection, 50000 UI transitions, framebuffer canaries");
}
/* The host test owns no ring-3 dispatcher or NIC. Count both boundaries to
 * detect an extra turn or a stale socket after revocation. */
static unsigned net_running,net_turns[NET_CLIENTS],net_cancels;
static uint64_t latest_pid;
uint64_t user_net_start(unsigned slot,const struct user_image *image,struct socket_set *set){
 assert(slot<NET_CLIENTS&&!(net_running&(1u<<slot)));
 assert(image->grants==CAP_NET&&set->request.peer.port);
 net_running|=1u<<slot;
 return ++latest_pid;
}
void user_net_cancel(unsigned slot){
 assert(slot<NET_CLIENTS&&(net_running&(1u<<slot)));
 net_running&=~(1u<<slot);
}
int user_net_step(unsigned slot){
 assert(slot<NET_CLIENTS&&(net_running&(1u<<slot)));
 net_turns[slot]++;return 0;
}
int net_device_begin(struct app_socket *s){(void)s;assert(0);return -1;}
void net_device_cancel(struct app_socket *s){assert(s);net_cancels++;}
void net_device_status(void){assert(0);}
void net_device_poll(void){}
static void netcmd(const char *s,const char *message){
 used=0;output[0]=0;
 assert(net_apps_command(s));
 if(!strstr(output,message)){fprintf(stderr,"%s => %s, expected %s\n",s,output,message);abort();}
}
static void network_policy_ui(void){
 struct net_summary n={0};
 net_apps_snapshot(&n);
 for(unsigned i=0;i<NET_RULE_CLIENTS;i++)assert(n.route[i]==VPN_DIRECT);
 for(unsigned action=NET_LOCK_ENABLE;action<NET_POLICY_END;action++){
  assert(!net_apps_policy(action,0)&&!net_apps_policy(action,2));
 }
 assert(!net_apps_policy(NET_POLICY_END,1)&&!net_apps_policy(NET_LOCK_ENABLE-1,1));
 netcmd("vpn-dns","DNS direct.");
 netcmd("net-allow /bin/net-udp udp 10.0.2.3 53","Endpoint granted");
 netcmd("net-allow /bin/net-tcp tcp 10.0.2.2 4243","Endpoint granted");
 netcmd("net-run /bin/net-udp query","client slot=0");
 netcmd("net-run /bin/net-tcp other","client slot=1");
 net_apps_poll();
 assert(net_running==3&&net_turns[0]==1&&net_turns[1]==1);
 assert(net_apps_policy(NET_DNS_BASE+VPN_REQUIRED,1));
 assert(net_running==2&&net_cancels==SOCKET_LIMIT);
 netcmd("vpn-dns","DNS requires VPN");
 netcmd("vpn-dns direct extra","Usage");
 netcmd("vpn-dns","DNS requires VPN");
 netcmd("net-allow /bin/net-udp udp 10.0.2.3 53","Grant refused");
 netcmd("vpn-dns direct","DNS direct.");
 netcmd("net-show /bin/net-udp","Network denied");
 net_apps_poll();
 assert(net_running==2&&net_turns[0]==1&&net_turns[1]==2);
 assert(net_apps_policy(NET_ROUTE_BASE+3+VPN_BLOCK,1));
 net_apps_snapshot(&n);assert(n.route[1]==VPN_BLOCK&&n.route[0]==VPN_DIRECT);
 assert(net_apps_policy(NET_ROUTE_BASE+3+VPN_DIRECT,1));
 net_apps_poll();
 assert(!net_running&&net_turns[1]==2&&net_cancels==2*SOCKET_LIMIT);
 netcmd("net-allow /bin/net-udp udp 10.0.2.2 4242","Endpoint granted");
 netcmd("net-run /bin/net-udp other","client slot=0");
 assert(net_apps_policy(NET_LOCK_ENABLE,1)&&vpn_locked()&&!net_running);
 netcmd("vpn-dns","blocked by VPN lock");
 netcmd("vpn-lock off","VPN lock OFF");
 netcmd("net-revoke /bin/net-udp","Endpoint revoked");
 assert(!vpn_locked()&&net_cancels==3*SOCKET_LIMIT);
 puts("PASS: UI and shell share authority, routes and grants. Selective cancellation precedes another user step.");
}
static void endpoint_editing(void){
 struct net_summary n={0};
 net_apps_snapshot(&n);
 struct peer_editor e={.client=1,.revision=n.revision,.address="10.0.2.2 4242"};
 e.length=strlen(e.address);
 assert(net_apps_edit(&e,NET_SAVE_PEER,0)==PEER_DENIED);
 assert(net_apps_edit(&e,NET_DROP_PEER,0)==PEER_DENIED);
 assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_SAVED);
 netcmd("net-show /bin/net-udp","udp 10.0.2.2 4242");
 assert(net_apps_edit(&e,NET_DROP_PEER,1)==PEER_STALE);
 net_apps_snapshot(&n);
 assert(n.peer[0].port==4242&&n.peer[0].protocol==SWP_UDP);
 e.revision=n.revision;
 const char *bad[]={"","0.2.3.4 53","10.0.2.2 0","127.0.0.1 8080","10.0.2.2 65536","10.0.2.2 7abc","10.0.2.2 08"};
 for(unsigned i=0;i<sizeof bad/sizeof bad[0];i++){
  strcpy(e.address,bad[i]);e.length=strlen(e.address);
  assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_INVALID);
 }
 e.length=sizeof e.address;assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_INVALID);
 e.length=3;e.address[0]=0;e.address[3]=0;
 assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_INVALID);
 netcmd("net-show /bin/net-udp","udp 10.0.2.2 4242");
 assert(net_apps_edit(&e,NET_DROP_PEER,1)==PEER_REMOVED);
 netcmd("net-show /bin/net-udp","Network denied");
 for(unsigned i=2;i<=NET_RULE_CLIENTS;i++){
  e.client=i;e.revision=storage_net_revision();
  strcpy(e.address,"192.168.111.111 65535");e.length=strlen(e.address);
  e.result=PEER_TOOLONG;assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_TOOLONG);
  e.result=PEER_DRAFT;assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_SAVED);
  net_apps_snapshot(&n);assert(n.peer[i-1].protocol==SWP_TCP&&n.peer[i-1].port==65535);
  e.revision=n.revision;
  assert(net_apps_edit(&e,NET_DROP_PEER,1)==PEER_REMOVED);
 }
 e.client=NET_RULE_CLIENTS+1;
 assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_DENIED);
 e.client=1;e.revision=storage_net_revision();
 assert(net_apps_policy(NET_DNS_BASE+VPN_BLOCK,1));
 assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_STALE);
 e.revision=storage_net_revision();strcpy(e.address,"10.0.2.3 53");e.length=strlen(e.address);
 assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_DENIED);
 assert(net_apps_policy(NET_DNS_BASE+VPN_DIRECT,1));
 e.revision=storage_net_revision();cmd("umount","unmounted");assert(storage_init());
 assert(net_apps_edit(&e,NET_SAVE_PEER,1)==PEER_STALE);
 puts("PASS: exact endpoint editing, denial, invalid and overlong input, DNS enforcement, stale drafts after policy changes and remount");
}
static void dns_grants(void){
 const char *udp="/bin/net-udp",*tcp="/bin/net-tcp",*http="/bin/http";
 struct net_target dns={0x0a000203,53,SWP_UDP,0},tcpdns=dns,other={0x0a000202,8080,SWP_TCP,0};
 tcpdns.protocol=SWP_TCP;
 struct user_image img;
 struct net_permit old_u,old_t,kept,current;
 assert(vpn_dns_mode()==VPN_DIRECT);
 assert(storage_net_rule(udp,&dns)&&storage_net_rule(http,&other)&&storage_net_rule(tcp,&tcpdns));
 assert(storage_net_image(udp,&old_u,&img)&&storage_net_valid(&old_u));
 assert(storage_net_image(tcp,&old_t,&img)&&storage_net_valid(&old_t));
 assert(storage_net_image(http,&kept,&img)&&storage_net_valid(&kept));
 assert(!storage_net_dns(3)&&!storage_net_dns(-1)&&storage_net_valid(&old_u));
 assert(storage_net_dns(VPN_REQUIRED)&&!storage_net_valid(&old_u)&&!storage_net_valid(&old_t));
 assert(!storage_net_rule(udp,&dns)&&!storage_net_rule(tcp,&tcpdns));
 assert(!storage_net_rule(http,&tcpdns)&&storage_net_valid(&kept));
 assert(storage_net_dns(VPN_BLOCK)&&storage_net_valid(&kept));
 assert(storage_net_dns(VPN_DIRECT)&&storage_net_valid(&kept));
 assert(storage_net_image(udp,&current,&img)&&!current.token&&!img.grants);
 assert(storage_net_image(tcp,&current,&img)&&!current.token&&!img.grants);
 assert(storage_net_rule(udp,&dns)&&storage_net_image(udp,&current,&img));
 assert(storage_net_valid(&current)&&current.token!=old_u.token&&!storage_net_valid(&old_u));
 assert(storage_net_dns(VPN_BLOCK)&&!storage_net_valid(&current));
 assert(storage_net_dns(VPN_DIRECT)&&!storage_net_valid(&current));
 assert(storage_net_rule(http,NULL));
 puts("PASS: DNS grants on EXT4, UDP/TCP revocation, fresh grants only, HTTP grant preserved");
}
int main(void){unit();FILE*f=fopen("build/vault.ext4","rb");assert(f&&fread(disk,1,sizeof disk,f)==sizeof disk);fclose(f);ramfs_init(&live_ramfs);assert(storage_init());dns_grants();network_policy_ui();endpoint_editing();
 cmd("guard-set /bin/hello 0","updated");cmd("guard-show /bin/hello","ceiling: 0");cmd("run-console /bin/hello","denied");cmd("run-data /bin/hello","denied");cmd("run-scratch /bin/hello","denied");cmd("run-resource /bin/hello ext:/welcome.txt","denied");cmd("run-resource-console /bin/hello ext:/welcome.txt","denied");cmd("run-pair /bin/hello","denied");cmd("run-group n:/bin/sdk-demo c:/bin/hello","denied");assert(!native_runs&&!group_runs);
 cmd("run /bin/hello","App result");assert(native_runs==1&&last_grants==0);cmd("guard-set /bin/hello 2","updated");cmd("run-resource /bin/hello ext:/welcome.txt","App result");assert(native_runs==2&&last_grants==CAP_DATA);cmd("run-resource-console /bin/hello ext:/welcome.txt","denied");assert(native_runs==2);
 cmd("guard-set /bin/gui-demo 0","updated");unsigned char frame[GUI_FRAME_BYTES];assert(storage_gui_demo(frame,sizeof frame)<0&&!gui_runs);cmd("guard-set /bin/gui-demo 32","updated");assert(storage_gui_demo(frame,sizeof frame)==0&&gui_runs==1);
 cmd("guard-set /bin/hello 16","Invalid");cmd("guard-set /bin/hello/ 1","Invalid");cmd("guard-set /bin/../bin/hello 1","Invalid");cmd("guard-show /bin/hello","ceiling: 2");cmd("umount","unmounted");assert(storage_init());cmd("run-console /bin/hello","denied");cmd("guard-reset /bin/hello","updated");cmd("run-console /bin/hello","App result");assert(native_runs==3&&last_grants==CAP_CONSOLE);cmd("run-group n:/bin/hello c:/bin/sdk-demo","Group results");assert(group_runs==1);
 struct audit_event e;int deny=0,change=0;for(unsigned i=0;audit_get(&kernel_audit,i,&e);i++){deny+=e.kind==5&&e.result==-1;change+=e.kind==6&&e.result==0;}assert(deny>=10&&change>=5);
 editor();
 int published=0;assert(storage_gui_start(0)&&!storage_gui_start(0));assert(storage_gui_poll(0,frame,sizeof frame,&published)==0&&published&&async_steps==1);
 cmd("guard-set /bin/hello 0","updated");
 cmd("guard-set /bin/gui-demo 33","updated");cmd("guard-reset /bin/gui-demo","updated");
 assert(storage_gui_poll(0,frame,sizeof frame,&published)==0&&published&&async_steps==2);
 cmd("gui-status","active frames=2");
 cmd("guard-set /bin/gui-demo 0","updated");
 cmd("guard-set /bin/gui-demo 32","updated");cmd("gui-status","revoking frames=2");
 memset(frame,0xac,sizeof frame);assert(storage_gui_poll(0,frame,sizeof frame,&published)<0&&!async_live&&async_cancel==1&&async_steps==2&&!published);
 for(size_t j=0;j<sizeof frame;j++)assert(frame[j]==0xac);
 cmd("gui-status","revoked frames=2");
 cmd("guard-set /bin/gui-demo 0","updated");assert(!storage_gui_start(0));
 cmd("guard-set /bin/gui-demo 32","updated");assert(storage_gui_start(0));cmd("umount","unmounted");assert(storage_init());assert(storage_gui_poll(0,frame,sizeof frame,&published)<0&&!async_live&&async_cancel==2);assert(storage_init());
 puts("PASS: per-app revocation, unrelated edits, rapid regrant and same-volume remount before next slice");puts("PASS: 100000 capability ceiling cases; actual storage shell + EXT4, denied launches, no grant escalation, group atomic denial, GUI, remount, audit (mock CPU)");return 0;}
