#include "live.h"
#include "../desktop/compositor.h"
#include "../filesystem/ramfs/ramfs.h"
#include "bootinfo.h"
#include "vm.h"
#include "core.h"
#include "storage.h"
#include "policy.h"
#include "virtio_net.h"
#include "guard_ui.h"
#include "user.h"
static struct live_state state;
static uint32_t scene_pixels[SCENE_PIXELS];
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
int desktop_open(unsigned id){
 if(!active||!windowed||locked||id>=WM_COUNT)return 0;
 wm_open(&wm,id);changed(id);return 1;
}
int desktop_settings(void){return desktop_open(TOOL_SETTINGS);}
int desktop_terminal_open(void){return !active||!windowed||wm.windows[0].open;}
void desktop_session(const struct login_view *v,unsigned root){
 if(!active)return;
 if(v){
  if(!locked){
   wm.inspecting=0;wm.confirm=0;
   display.theme=wm.tools.theme;display.solid=wm.tools.solid;
   if(windowed)compositor_layout(&display,&wm);
   login_full=1;display.presented=0;
   display.login_pointer=(struct pointer_state){0};display.login_buttons=0;
  }
  login=*v;
 }else if(locked){
  login=(struct login_view){0};
  display.presented=0;
  wm.drag=wm.resize=WM_NONE;wm.sliding=wm.brush=0;wm.confirm=0;wm.buttons=display.login_buttons;
  wm.mouse_visible=display.login_pointer.visible;
  wm.mouse_x=display.login_pointer.x;wm.mouse_y=display.login_pointer.y;
  state.mouse_visible=state.mouse_buttons=state.view=0;
  wm_open(&wm,0);
 }
 locked=v!=0;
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
 uint32_t *back=scene_pixels;
 if(count>SCENE_PIXELS&&count<=4096u*1024){
  uint64_t base=pmm_keep_run(&frames,(unsigned)((count*4+4095)/4096));
  if(base)back=(uint32_t *)(uintptr_t)base;
 }
 if(!compositor_init(&display,fb,b->pixel_format,back,back==scene_pixels?SCENE_PIXELS:count))return;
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
 if(user_gui_active(slot))return;
 if(!storage_gui_start(slot)){wm.tools.status=3;return;}
 split_canvas=user_gui_active(1-slot);
 if(!split_canvas)gui_tick=ticks();
 if(split_canvas)for(unsigned i=0;i<sizeof wm.tools.canvas;i++)wm.tools.canvas[i]=0;
 wm.tools.status=5;
}
static unsigned char snapshot[RAMFS_BYTES];
static size_t snapshot_length;
static void tool_action(void){
 if(wm.action==PKG_INSPECT&&wm.tools.count){
  if(ramfs_read(&live_ramfs,wm.tools.names[wm.tools.selected],snapshot,sizeof snapshot,&snapshot_length))
   snapshot_length=0;
  package_preview(&wm.pkg,snapshot,snapshot_length);
  wm.inspecting=1;wm.export_status=0;
 }
 if(wm.action==PKG_EXPORT&&wm.inspecting){
  wm.export_status=package_save(&wm.pkg,snapshot,snapshot_length,wm.pkg.selected,"extracted.bin")?1:2;
 }

 if(!state.admin&&(wm.action==GUARD_UI_APPLY||wm.action==NET_UI_ON||wm.action==NET_UI_OFF)){
  state.denied=1;wm.action=0;changed(TOOL_GUARD);changed(TOOL_SETTINGS);return;
 }
 if(wm.action==3)tools_save(&wm.tools,&live_ramfs);else if(wm.action==4)tools_load(&wm.tools,&live_ramfs);else if(wm.action==5||wm.action==9)start_paint(wm.action==9);else if(wm.action==8)stop_paint();else if(wm.action==GUARD_UI_READ||wm.action==GUARD_UI_APPLY)guard_editor_execute(&wm.tools.guard,wm.action);
 if(wm.action==NET_UI_ON||wm.action==NET_UI_OFF){
  net_toggle(wm.action==NET_UI_ON);state.network=net_snapshot();changed(TOOL_SETTINGS);changed(3);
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
 int handled=windowed?wm_key(&wm,&state,k):live_key(&state,k);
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
 if((windowed?(visible(3)||visible(TOOL_SETTINGS)):state.view==3)&&(!monitor.total||t-monitor.ticks>=100)){
  state.network=net_snapshot();if(windowed&&visible(TOOL_SETTINGS))changed(TOOL_SETTINGS);
  monitor=(struct live_stats){t,frames.free,frames.total};changed(3);
 }
 if(!pending||!compositor_due(&display,t))return;
 if(windowed&&visible(3)&&(contents&(1u<<3))){
  wm.job_count=jobs_snapshot(wm.jobs);
  unsigned valid=0;
  for(unsigned i=0;i<wm.job_count;i++)if(wm.jobs[i].pid==wm.confirm)valid=1;
  if(!valid)wm.confirm=0;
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
void desktop_mouse(int dx,int dy,unsigned buttons){if(active){pending=1;if(windowed){unsigned press=(buttons&1)&&!(wm.buttons&1);wm_mouse(&wm,&state,display.front.width,display.front.height,dx,dy,buttons);if(press||wm.sliding||wm.brush)changed(wm.focus);if(wm.action==1){wm.note_status=ramfs_write(&live_ramfs,"notes.txt",state.note,state.note_len)==0?1:3;}else if(wm.action==2){size_t n;if(!ramfs_read(&live_ramfs,"notes.txt",state.note,512,&n)){for(size_t i=0;i<n;i++)if(((unsigned char)state.note[i]<32&&state.note[i]!='\n')||(unsigned char)state.note[i]>126)state.note[i]='.';state.note_len=(unsigned)n;state.note[n]=0;wm.note_status=2;}else wm.note_status=3;}tool_action();wm.action=0;}else {live_mouse(&state,display.front.width,display.front.height,dx,dy,buttons);if(state.dirty)changed(state.view);}}}
