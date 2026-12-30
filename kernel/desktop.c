#include "live.h"
#include "../desktop/compositor.h"
#include "../filesystem/ramfs/ramfs.h"
#include "bootinfo.h"
#include "vm.h"
#include "core.h"
#include "storage.h"
#include "policy.h"
#include "virtio_net.h"
#include "net_apps.h"
#include "guard_ui.h"
#include "user.h"
static struct live_state state;
static struct compositor display;
static unsigned active,windowed,pending,contents;
static struct live_stats monitor;
static void changed(unsigned id){if(id<WM_COUNT)contents|=1u<<id;pending=1;}
static struct wm_state wm;
static struct login_view login;
static int locked,login_full;
unsigned desktop_scale(void){return (unsigned)(display.zoom*display.factor*25);}
int desktop_theme(unsigned n){
 if(!active||locked||n>=UI_THEMES)return 0;
 wm.tools.theme=state.theme=n;changed(TOOL_SETTINGS);changed(state.view);
 return 1;
}
static void refresh_network(void);
int desktop_open(unsigned id){
 if(!active||!windowed||locked||id>=WM_COUNT)return 0;
 if(id==TOOL_SETTINGS)refresh_network();
 wm_open(&wm,id);changed(id);return 1;
}
static void sync_apps(void){
 wm.app_revision=catalog_revision();
 for(unsigned i=0;i<CATALOG_COUNT;i++){
  const struct swp_entry *entry=catalog_installed(i);
  wm.app_version[i]=entry?entry->meta.id.version:0;
  wm.app_granted[i]=entry?entry->grant:0;
 }
}
int desktop_apps(void){
 if(!desktop_open(4))return 0;
 wm.apps=1;wm.app_confirm=0;wm.app_note=0;wm.app_result=-1;sync_apps();return 1;
}
int desktop_settings(void){return desktop_open(TOOL_SETTINGS);}
int desktop_terminal_open(void){return !active||!windowed||wm.windows[0].open;}
void desktop_session(const struct login_view *v,unsigned root){
 if(!active)return;
 if(v){
  if(!locked){
   wm.browser.confirm=wm.browser.edit=wm.last_file=wm.inspecting=wm.staging=wm.stage_confirm=0;wm.confirm=0;wm.popup.kind=wm.tip=wm.menu=0;
   display.theme=wm.tools.theme;display.solid=wm.tools.solid;
   if(windowed)compositor_layout(&display,&wm);
   login_full=1;display.presented=0;
   display.login_pointer=(struct pointer_state){0};display.login_buttons=0;
  }
  login=*v;
 }else if(locked){
  login=(struct login_view){0};
  display.presented=0;
  wm.drag=wm.resize=WM_NONE;art_end(&wm.art);wm.sliding=wm.brush=wm.selecting=0;wm.confirm=0;wm.buttons=display.login_buttons;
  wm.mouse_visible=display.login_pointer.visible;
  wm.mouse_x=display.login_pointer.x;wm.mouse_y=display.login_pointer.y;
  state.mouse_visible=state.mouse_buttons=state.view=0;
  wm_open(&wm,0);
 }
 locked=v!=0;
 if(root!=state.admin||v){wm.app_confirm=0;wm.pref_status=wm.net_cursor=0;wm.peer=(struct peer_editor){0};}
 state.admin=root;state.denied=0;
 changed(0);changed(TOOL_GUARD);changed(TOOL_SETTINGS);
}

int desktop_active(void){return active;}
void desktop_start(void){if(!boot_uefi)return;const struct swamp_bootinfo*b=(const void*)SWAMP_UEFI_INFO;if(b->reserved!=1||b->live_option==2)return;uint64_t bytes;
 if(!live_fb_validate(b->fb,b->fb_size,b->width,b->height,b->stride,b->pixel_format,&bytes)||!vm_map_live_fb(b->fb,bytes))return;
 struct surface fb=(struct surface){(uint32_t*)LIVE_FB_VA,(size_t)(bytes/4),b->width,b->height,b->stride};
 windowed=b->live_option==0;
 unsigned scale=fb.width>=1280&&fb.height>=720?2:1;
 size_t count=windowed?(size_t)fb.width*fb.height:SCENE_PIXELS*scale*scale;
 /* A console boot needs no desktop. Reserve scene pages only for a
    graphical session, falling back to the original 640 x 360 scene. */
 if(count>4096u*1024)count=SCENE_PIXELS;
 uint64_t base=pmm_keep_run(&frames,(unsigned)((count*4+4095)/4096));
 if(!base&&count>SCENE_PIXELS){
  count=SCENE_PIXELS;
  base=pmm_keep_run(&frames,(unsigned)((count*4+4095)/4096));
 }
 if(!base||!compositor_init(&display,fb,b->pixel_format,(uint32_t *)(uintptr_t)base,count))return;
 pending=1;live_init(&state);state.network=net_snapshot();wm_init(&wm);
 if(windowed&&display.scene.capacity>=(size_t)fb.width*fb.height)wm_display(&wm,fb.width,fb.height);
 else wm_layout(&wm,display.width,display.height);
 if(windowed&&!compositor_layout(&display,&wm))return;
 unsigned pages=(unsigned)((display.scene.capacity*4+4095)/4096);
 if(frames.free>pages+2048){
  uint64_t cache=pmm_keep_run(&frames,pages);
  if(cache)ui_sky_cache((uint32_t *)(uintptr_t)cache,display.scene.capacity);
 }
 state.width=fb.width;state.height=fb.height;state.scale=display.scale;
 active=1;}
void desktop_put(char c){if(active){live_put(&state,c);changed(0);}}
void desktop_clear(void){if(active){live_clear(&state);changed(0);}}
static unsigned split_canvas;
static uint64_t gui_tick;
static void stop_paint(void){
 for(unsigned slot=0;slot<GUI_CLIENTS;slot++)user_gui_cancel(slot);
 wm.tools.status=6;
}
static void start_paint(unsigned slot){
 wm.art.enabled=0;art_end(&wm.art);wm.brush=0;
 if(user_gui_active(slot))return;
 if(!storage_gui_start(slot)){wm.tools.status=3;return;}
 split_canvas=user_gui_active(1-slot);
 if(!split_canvas)gui_tick=ticks();
 if(split_canvas)for(unsigned i=0;i<sizeof wm.tools.canvas;i++)wm.tools.canvas[i]=0;
 wm.tools.status=5;
}
static unsigned char snapshot[RAMFS_BYTES];
static size_t snapshot_length;
static void open_ram_file(void){
 struct tools_state *t=&wm.tools;
 wm.action=0;wm.last_file=0;wm.browser.status=0;
 if(t->selected>=t->count)return;
 const char *path=t->names[t->selected];
 if(ramfs_read(&live_ramfs,path,snapshot,sizeof snapshot,&snapshot_length)){
  wm.browser.status=F_STALE;changed(TOOL_RAM);return;
 }
 switch(files_kind(path,snapshot,snapshot_length)){
  case FILE_TEXT:
   wm_open(&wm,1);wm.action=22;break;
  case FILE_BMP:case FILE_ART:
   wm_open(&wm,TOOL_PAINT);wm.art.enabled=1;
   art_io(&wm.art,&live_ramfs,snapshot[0]=='B'?ART_IMPORT:ART_READ,path);
   changed(TOOL_PAINT);break;
  case FILE_QUICK:
   wm_open(&wm,TOOL_PAINT);wm.art.enabled=0;tools_load(t,&live_ramfs);
   changed(TOOL_PAINT);break;
  default:
   if(package_preview(&wm.pkg,snapshot,snapshot_length)){
    wm.inspecting=1;wm.export_status=wm.staging=wm.stage_result=wm.stage_confirm=wm.stage_len=0;
    wm.stage_note=0;changed(TOOL_RAM);
   }else{wm_open(&wm,TOOL_HEX);changed(TOOL_HEX);}
 }
}
static void refresh_network(void){
 state.network=net_snapshot();
 if(wm.settings_page==NET_SETTINGS_TAB)net_apps_snapshot(&state.network);
}
static void tool_action(void){
 if(wm.action==NET_SAVE_PEER||wm.action==NET_DROP_PEER){
  wm.peer.result=net_apps_edit(&wm.peer,wm.action,state.admin);
  wm.action=0;refresh_network();
  if(wm.peer.result==PEER_SAVED||wm.peer.result==PEER_REMOVED){
   wm.peer.revision=state.network.revision;
   wm.peer.length=0;wm.peer.address[0]=0;
  }
  changed(TOOL_SETTINGS);changed(3);return;
 }
 if(wm.action>=NET_LOCK_ENABLE&&wm.action<NET_POLICY_END){
  wm.pref_status=net_apps_policy(wm.action,state.admin)?1:2;
  state.denied=!state.admin;
  wm.action=0;refresh_network();changed(TOOL_SETTINGS);changed(3);return;
 }
 if(wm.action>=APP_ACTION&&wm.action<=APP_ACTION+CA_RUN){
  unsigned op=wm.action-APP_ACTION;wm.action=0;
  int status=-1,rc=catalog_action(wm.app_row,op,state.admin,&status);
  wm.app_note=rc?catalog_message(rc):op==CA_VERIFY?"Ed25519 signature and file hashes verified.":
    op==CA_RUN?"Finished. Console output is in Terminal.":op==CA_ROLLBACK?"Previous set restored. Grants cleared.":
    op==CA_GRANT?"Console access allowed.":op==CA_REVOKE?"Console access revoked.":"Live package set updated.";
  wm.app_result=rc?-1:status;sync_apps();changed(4);return;
 }
 if(wm.action==FILE_OPEN)open_ram_file();
 if(wm.action==FILE_RENAME||wm.action==FILE_COPY||wm.action==FILE_TRASH){
  tools_sync(&wm.tools,&live_ramfs,&kernel_audit);
  files_begin(&wm.browser,&wm.tools,wm.action);
  wm.action=0;changed(TOOL_RAM);return;
 }
 if(wm.action==TRANSFER_FILES){
  unsigned op=wm.browser.edit;
  if(files_commit(&wm.browser,&live_ramfs)){
   if(op==FILE_RENAME)editor_moved(&wm.editor,wm.browser.original.path,wm.browser.draft);
   if(op==FILE_FOLDER)tools_directory(&wm.tools,wm.browser.draft);
   else if(wm.browser.select[0]){
    char parent[RAMFS_NAME];unsigned end=0;
    for(unsigned i=0;wm.browser.select[i];i++){
     parent[i]=wm.browser.select[i];
     if(parent[i]=='/')end=i;
    }
    parent[end]=0;tools_directory(&wm.tools,parent);
   }
   tools_sync(&wm.tools,&live_ramfs,&kernel_audit);
   files_refresh(&wm.browser,&wm.tools);
   wm.last_file=0;changed(TOOL_HEX);changed(1);
  }
  wm.action=0;changed(TOOL_RAM);return;
 }
 if(wm.action>=ART_WRITE&&wm.action<=ART_IMPORT){
  art_io(&wm.art,&live_ramfs,wm.action,0);
  wm.action=0;changed(TOOL_PAINT);changed(TOOL_RAM);changed(TOOL_HEX);return;
 }
 if(wm.action==1||wm.action==2||(wm.action>=20&&wm.action<=22)){
  const char *path=wm.action==22?wm.tools.names[wm.tools.selected]:0;
  editor_io(&wm.editor,&live_ramfs,wm.action,path);
  editor_mirror(&wm.editor,state.note,&state.note_len);
  wm.action=0;changed(1);changed(TOOL_RAM);changed(TOOL_HEX);return;
 }
 if(wm.action==PREF_SAVE||wm.action==PREF_LOAD){
  int save=wm.action==PREF_SAVE;
  wm.pref_status=wm_preferences(&wm,&live_ramfs,save)?save?1:2:3;
  changed(TOOL_SETTINGS);
 }
 if(wm.action==PKG_INSPECT&&wm.tools.count){
  if(ramfs_read(&live_ramfs,wm.tools.names[wm.tools.selected],snapshot,sizeof snapshot,&snapshot_length))
   snapshot_length=0;
  package_preview(&wm.pkg,snapshot,snapshot_length);
  wm.inspecting=1;wm.export_status=0;
  wm.staging=wm.stage_result=wm.stage_confirm=wm.stage_len=0;wm.stage_note=0;
 }
 if((wm.action==PKG_STAGE||wm.action==PKG_UNDO)&&wm.inspecting&&wm.staging){
  wm.stage_result=wm.action==PKG_STAGE?package_stage(&wm.pkg,snapshot,snapshot_length,wm.stage_dir):package_revert(wm.stage_dir);
  wm.stage_note=package_result(wm.stage_result);changed(TOOL_RAM);changed(TOOL_HEX);
 }
 if(wm.action==PKG_EXPORT&&wm.inspecting){
  wm.export_status=package_save(&wm.pkg,snapshot,snapshot_length,wm.pkg.selected,"extracted.bin")?1:2;
 }

 if(!state.admin&&(wm.action==GUARD_UI_APPLY||wm.action==NET_UI_ON||wm.action==NET_UI_OFF)){
  state.denied=1;wm.action=0;changed(TOOL_GUARD);changed(TOOL_SETTINGS);return;
 }
 if(wm.action==3)tools_save(&wm.tools,&live_ramfs);else if(wm.action==4)tools_load(&wm.tools,&live_ramfs);else if(wm.action==5||wm.action==9)start_paint(wm.action==9);else if(wm.action==8)stop_paint();else if(wm.action==GUARD_UI_READ||wm.action==GUARD_UI_APPLY)guard_editor_execute(&wm.tools.guard,wm.action);
 if(wm.action==NET_UI_ON||wm.action==NET_UI_OFF){
  int ok=net_toggle(wm.action==NET_UI_ON);
  if(wm.settings_page==NET_SETTINGS_TAB)wm.pref_status=ok?1:2;
  state.denied=0;refresh_network();changed(TOOL_SETTINGS);changed(3);
 }
 if(wm.action>=JOB_PAUSE&&wm.action<=JOB_END){
  wm.job_status=jobs_control(wm.target,wm.action)?wm.action:1;
  wm.confirm=0;changed(3);
  if(wm.action==JOB_END&&wm.job_status!=1&&!user_gui_active(0)&&!user_gui_active(1)&&wm.tools.status==5)
   wm.tools.status=6;
 }
 if(wm.action>=3&&wm.action<=9)changed(TOOL_PAINT);
 if(wm.action>=3)wm.action=0;}
int desktop_key(int k){
 if(!active)return 0;
 unsigned page=wm.settings_page;
 int handled=windowed?wm_key(&wm,&state,k):live_key(&state,k);
 if(windowed&&page!=wm.settings_page&&wm.settings_page==NET_SETTINGS_TAB)refresh_network();
 if(windowed)tool_action();
 if(handled)changed(windowed?wm.focus:state.view);
 return handled;
}
static unsigned visible(unsigned id){return wm.windows[id].open&&!wm.windows[id].minimized;}
void desktop_refresh(void){
 if(!active)return;
 uint64_t t=ticks();
 if(locked){
  if(pending&&compositor_due(&display,t)){
   compositor_login(&display,&login,login_full);
   login_full=pending=0;display.last_tick=ticks();display.presented=1;
  }
  return;
 }
 if(wm.tools.status==5&&!user_gui_active(0)&&!user_gui_active(1)){
  wm.tools.status=6;changed(TOOL_PAINT);
 }
 unsigned phase=windowed&&wm.tools.motion?1+(unsigned)((t/10)%120):0;
 if(phase!=wm.phase){wm.phase=phase;pending=1;}
 if(user_gui_active(0)||user_gui_active(1)){
  if(!wm.windows[TOOL_PAINT].open){
   stop_paint();changed(TOOL_PAINT);
  }else if(t-gui_tick>=GUI_TICKS){
   /* Preserve the client clock when a costly window repaint spans several
    * quanta. Bound catch-up, and recheck grants through storage on every
    * resume. Only the newest published canvas needs to reach scanout. */
   unsigned steps=gui_quanta(t,&gui_tick);
   int failed=0,published_any=0;
   for(unsigned frame_no=0;frame_no<steps;frame_no++)for(unsigned slot=0;slot<GUI_CLIENTS;slot++){
    if(!user_gui_active(slot))continue;
    unsigned char frame[GUI_FRAME_BYTES];int published=0;
    if(storage_gui_poll(slot,frame,sizeof frame,&published)<0)failed=1;
    unsigned width=split_canvas?PAINT_W/2:PAINT_W;
    unsigned left=split_canvas?width*slot:0;
    published_any|=published;
    if(published)for(unsigned y=0;y<PAINT_H;y++)for(unsigned x=0;x<width;x++)
     wm.tools.canvas[y*PAINT_W+left+x]=frame[(y*8/PAINT_H)*16+x*16/width];
   }
   unsigned previous=wm.tools.status;
   wm.tools.status=failed?3:(user_gui_active(0)||user_gui_active(1))?5:4;
   if(published_any||previous!=wm.tools.status){contents|=PAINT_FRAME;pending=1;}
  }
 }
 /* The status strip remains visible even when both monitoring windows
  * are closed. Poll only the lightweight device state in that case. */
 static uint64_t link_tick;
 if(windowed&&!visible(3)&&!visible(TOOL_SETTINGS)&&t-link_tick>=25){
  link_tick=t;
  struct net_summary now=net_snapshot();
  if(net_link_state(&state.network)!=net_link_state(&now))pending=1;
  state.network.active=now.active;state.network.locked=now.locked;
  state.network.blocked=now.blocked;state.network.profile=now.profile;
  state.network.dns=now.dns;
 }
 if((windowed?(visible(3)||visible(TOOL_SETTINGS)):state.view==3)&&(!monitor.total||t-monitor.ticks>=100)){
  refresh_network();if(windowed&&visible(TOOL_SETTINGS))changed(TOOL_SETTINGS);
  monitor=(struct live_stats){t,frames.free,frames.total};changed(3);
 }
 if(!pending||!compositor_due(&display,t))return;
 if(windowed&&visible(4)&&wm.apps)sync_apps();
 if(windowed&&visible(3)&&(contents&(1u<<3))){
  wm.job_count=jobs_snapshot(wm.jobs);
  wm_job_update(&wm,t);
 }
 unsigned dirty=contents;
 static uint64_t audit_seq;
 if(windowed&&((dirty&~PAINT_FRAME)||audit_seq!=kernel_audit.next)){
  unsigned tools=(1u<<TOOL_RAM)|(1u<<TOOL_HEX)|(1u<<TOOL_GUARD);
  if(visible(TOOL_RAM)||visible(TOOL_HEX)||visible(TOOL_GUARD)){
   tools_sync(&wm.tools,&live_ramfs,&kernel_audit);dirty|=tools;audit_seq=kernel_audit.next;
  }
 }
 if((windowed?visible(4):state.view==4)&&(dirty&((1u<<4)|1u))){
  storage_live_preview(state.file,state.files_text,sizeof state.files_text);dirty|=1u<<4;
 }
 if(compositor_present(&display,&wm,&state,monitor,t,windowed,dirty)){
  if(display.writes)display.last_tick=ticks();
  contents=pending=state.dirty=wm.dirty=0;
 }
}
int desktop_login_mouse(int dx,int dy,unsigned buttons){
 if(!active||!locked||!windowed)return 0;
 pending=1;
 return compositor_login_mouse(&display,&login,dx,dy,buttons);
}
void desktop_mouse(int dx,int dy,unsigned buttons){
 if(!active)return;
 pending=1;
 if(!windowed){
  live_mouse(&state,display.front.width,display.front.height,dx,dy,buttons);
  if(state.dirty)changed(state.view);
  return;
 }
 unsigned press=(buttons&3)&~wm.buttons,painting=wm.brush;
 unsigned page=wm.settings_page;
 wm.pointer_tick=ticks();
 wm_mouse(&wm,&state,display.front.width,display.front.height,dx,dy,buttons);
 if(press&&wm.focus==TOOL_SETTINGS&&wm.settings_page==NET_SETTINGS_TAB&&
    (page!=wm.settings_page||!wm.action))refresh_network();
 if(press||painting||wm.sliding||wm.brush||wm.selecting)changed(wm.focus);
 if((press&2)&&wm.popup.app<WM_COUNT)changed(wm.popup.app);
 tool_action();wm.action=0;
}
