#include "../desktop/compositor.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

#define CANARY 0xdeadbeefu
struct fixture {
 struct compositor c;
 struct wm_state w;
 struct live_state d;
 struct surface target, reference;
 uint32_t *front,*expected,*scene;
 unsigned windowed;
 size_t capacity;
 uint64_t tick;
};
static const struct live_stats sample={12345,1777,2024};

static void check_frame(struct fixture *f,unsigned content){
 assert(compositor_present(&f->c,&f->w,&f->d,sample,f->tick,f->windowed,content));
 int ok=f->windowed?wm_render(&f->reference,&f->w,&f->d,sample,f->c.format):
                     live_render(&f->reference,&f->d,sample,f->c.format);
 assert(ok);
 for(unsigned y=0;y<f->target.height;y++){
  size_t start=(size_t)y*f->target.stride;
  if(memcmp(f->front+1+start,f->expected+1+start,f->target.width*4)){
   fprintf(stderr,"pixel mismatch at row %u, tick %llu, mode %u, focus %u\n",
           y,(unsigned long long)f->tick,f->windowed,f->w.focus);abort();
  }
  for(unsigned x=f->target.width;x<f->target.stride;x++)assert(f->front[start+x+1]==CANARY);
 }
 assert(f->front[0]==CANARY&&f->front[f->target.capacity+1]==CANARY);
 assert(f->scene[0]==CANARY&&f->scene[f->capacity+1]==CANARY);
 f->tick+=PRESENT_TICKS;
}
static void move(struct fixture *f,int x,int y,unsigned buttons){
 wm_mouse(&f->w,&f->d,f->target.width,f->target.height,x-f->w.mouse_x,y-f->w.mouse_y,buttons);
}
static void sequence(unsigned width,unsigned height,unsigned format){
 struct fixture f={0};size_t size=(size_t)(width+7)*height;
 f.capacity=SCENE_PIXELS*(width>=1280&&height>=720?4:1);
 f.front=malloc((size+2)*4);f.expected=calloc(size+2,4);f.scene=malloc((f.capacity+2)*4);
 assert(f.front&&f.scene&&f.expected);
 for(size_t i=0;i<size+2;i++)f.front[i]=CANARY;
 f.scene[0]=f.scene[f.capacity+1]=CANARY;
 f.target=(struct surface){f.front+1,size,width,height,width+7};
 f.reference=(struct surface){f.expected+1,size,width,height,width+7};
 assert(!compositor_init(&f.c,f.target,format,f.scene+1,SCENE_PIXELS-1));
 assert(!compositor_due(&f.c,0));
 assert(!compositor_init(&f.c,f.target,format,f.front+1,size));
 assert(!compositor_init(&f.c,f.target,2,f.scene+1,SCENE_PIXELS));
 struct surface short_row=f.target;short_row.capacity-=8;
 assert(!compositor_init(&f.c,short_row,format,f.scene+1,SCENE_PIXELS));
 assert(compositor_init(&f.c,f.target,format,f.scene+1,f.capacity));
 wm_init(&f.w);live_init(&f.d);f.windowed=1;
 assert(compositor_due(&f.c,0));check_frame(&f,0);
 assert(f.c.writes==(uint64_t)width*height&&!compositor_due(&f.c,1)&&compositor_due(&f.c,2));
 wm_mouse(&f.w,&f.d,width,height,0,0,0);check_frame(&f,0);
 assert(f.c.writes==104&&!f.c.paint_pixels);
 move(&f,20,20,0);check_frame(&f,0);
 assert(f.c.writes==208&&!f.c.paint_pixels);
 for(unsigned i=0;i<10000;i++)wm_mouse(&f.w,&f.d,width,height,(i&1)?2:-1,0,0);
 check_frame(&f,0);assert(!f.c.paint_pixels&&f.c.writes<=208);
 check_frame(&f,0);assert(!f.c.writes&&!f.c.paint_pixels);
 int z=(int)f.c.scale, ox=f.c.left,oy=f.c.top;
 wm_open(&f.w,1);check_frame(&f,0);
 struct wm_rect r=f.w.windows[1].rect;
 int x=ox+(r.x+84)*z,y=oy+(r.y+8)*z;
 move(&f,x,y,0);move(&f,x,y,1);move(&f,x+24*z,y+12*z,1);move(&f,x+24*z,y+12*z,0);
 /* No presentation between press, motion and release. */
 assert(f.w.drag==WM_NONE&&f.w.windows[1].rect.x==r.x+24);
 check_frame(&f,0);assert(f.c.paint_pixels<f.capacity);
 r=f.w.windows[1].rect;x=ox+(r.x+r.w-4)*z;y=oy+(r.y+r.h-4)*z;
 move(&f,x,y,0);move(&f,x,y,1);move(&f,x-45*z,y-20*z,1);move(&f,x-45*z,y-20*z,0);
 assert(f.w.resize==WM_NONE&&f.w.windows[1].rect.w==r.w-45);
 check_frame(&f,0);
 wm_key(&f.w,&f.d,'A');wm_key(&f.w,&f.d,'B');assert(!strcmp(f.d.note,"AB"));check_frame(&f,1u<<1);
 wm_key(&f.w,&f.d,KEY_CTRL('f'));wm_key(&f.w,&f.d,'a');wm_key(&f.w,&f.d,13);
 assert(f.w.editor.status==ED_MATCH);check_frame(&f,1u<<1);
 wm_key(&f.w,&f.d,27);check_frame(&f,1u<<1);
 move(&f,ox+(r.x+100)*z,oy+(r.y+87)*z,2);assert(f.w.popup.kind);
 move(&f,ox+(r.x+100)*z,oy+(r.y+87)*z,0);check_frame(&f,0);
 wm_key(&f.w,&f.d,KEY_DOWN);check_frame(&f,0);
 wm_key(&f.w,&f.d,27);check_frame(&f,0);
 for(unsigned i=0;i<WM_COUNT;i++){wm_open(&f.w,i);check_frame(&f,0);}
 wm_open(&f.w,TOOL_PAINT);check_frame(&f,0);
 wm_key(&f.w,&f.d,'T');assert(f.w.art.enabled);check_frame(&f,1u<<TOOL_PAINT);
 art_input(&f.w.art,ART_OVAL);art_begin(&f.w.art,7,10);art_move(&f.w.art,68,31);
 art_end(&f.w.art);check_frame(&f,1u<<TOOL_PAINT);
 wm_key(&f.w,&f.d,'T');check_frame(&f,1u<<TOOL_PAINT);
 f.w.tools.status=5;
 for(unsigned k=0;k<PAINT_W*PAINT_H;k++)f.w.tools.canvas[k]=(unsigned char)(k%6);
 check_frame(&f,PAINT_FRAME);assert(f.c.paint_pixels<=244u*139*f.c.scale*f.c.scale);
 wm_open(&f.w,0);check_frame(&f,0);
 f.w.tools.status=4;f.w.tools.canvas[PAINT_W*PAINT_H-1]=1;
 check_frame(&f,PAINT_FRAME);assert(f.c.paint_pixels<=244u*139*f.c.scale*f.c.scale);
 wm_open(&f.w,TOOL_GUARD);check_frame(&f,0);
 wm_maximize(&f.w,TOOL_GUARD);check_frame(&f,0);
 wm_minimize(&f.w,TOOL_GUARD);check_frame(&f,0);
 wm_close(&f.w,TOOL_GUARD);check_frame(&f,0);
 f.w.tools.theme=2;check_frame(&f,0);assert(f.c.paint_pixels==f.capacity);
 f.w.menu=1;check_frame(&f,0);f.w.menu=0;check_frame(&f,0);
 /* Several raises inside the same PIT interval, including an unfocused overlap. */
 wm_open(&f.w,2);wm_open(&f.w,0);wm_open(&f.w,3);check_frame(&f,0);
 move(&f,(int)width-1,(int)height-1,0);check_frame(&f,0);
 assert(f.c.writes<=208);
 f.w.phase=3;check_frame(&f,0);assert(f.c.paint_pixels<f.capacity/10);
 f.w.phase=0;check_frame(&f,0);
 f.windowed=0;check_frame(&f,0);
 for(unsigned i=0;i<5;i++){live_key(&f.d,9);check_frame(&f,0);}
 f.d.view=0;live_put(&f.d,'q');check_frame(&f,1);
 live_mouse(&f.d,width,height,INT_MIN,INT_MAX,0);check_frame(&f,0);
 live_mouse(&f.d,width,height,INT_MAX,INT_MIN,0);check_frame(&f,0);assert(!f.c.paint_pixels);
 f.c.last_tick=UINT64_MAX;assert(!compositor_due(&f.c,0)&&compositor_due(&f.c,1));
 printf("PASS %ux%u format %u: full %u pixels, disjoint cursor 208 writes, 0 scene pixels; 10000 motion events coalesced\n",width,height,format,width*height);
 free(f.front);free(f.expected);free(f.scene);
}
static void expanded(unsigned width,unsigned height){
 unsigned scale=width>=1280&&height>=720?2:1,sw=width/scale,sh=height/scale;
 size_t count=(size_t)width*height,words=(size_t)(width+7)*height;
 struct fixture f={0};
 f.front=malloc((words+2)*4);f.scene=malloc((count+2)*4);
 f.expected=calloc(words+2,4);assert(f.front&&f.scene&&f.expected);
 for(size_t i=0;i<words+2;i++)f.front[i]=CANARY;
 f.scene[0]=f.scene[count+1]=CANARY;
 f.target=(struct surface){f.front+1,words,width,height,width+7};
 f.reference=(struct surface){f.expected+1,words,width,height,width+7};
 assert(compositor_init(&f.c,f.target,1,f.scene+1,count));
 wm_init(&f.w);wm_layout(&f.w,(int)sw,(int)sh);live_init(&f.d);
 struct login_view view={.user="swamp",.count=5};
 compositor_login(&f.c,&view,1);
 view.password=1;view.count=8;compositor_login(&f.c,&view,0);
 memcpy(f.expected,f.front,(words+2)*4);compositor_login(&f.c,&view,1);
 assert(!memcmp(f.expected,f.front,(words+2)*4));
 assert(f.c.scene.width==sw*scale&&f.c.scene.height==sh*scale);
 int x=(int)((sw-264)/2+130)*scale,y=(int)((sh-264)/2+213)*scale;
 assert(compositor_login_mouse(&f.c,&view,x-(int)width/2,y-(int)height/2,1)==13);
 assert(!compositor_login_mouse(&f.c,&view,0,0,1));
 compositor_login(&f.c,&view,0);
 assert(f.front[1+(size_t)y*f.target.stride+x]==0x06100a);
 assert(!compositor_login_mouse(&f.c,&view,INT_MAX,INT_MAX,0));
 compositor_login(&f.c,&view,0);
 assert(f.front[1+(size_t)y*f.target.stride+x]==f.expected[1+(size_t)y*f.target.stride+x]);
 assert(compositor_login_mouse(&f.c,&view,x-(int)width+1,y-94*(int)scale-(int)height+1,1)==9);
 compositor_login(&f.c,&view,0);
 wm_maximize(&f.w,0);
 assert(f.w.windows[0].rect.w==(int)sw&&f.w.windows[0].rect.h==(int)sh-WM_DOCK-WM_TOP);
 for(unsigned step=0;step<4;step++){
  if(step==1)wm_minimize(&f.w,0);
  if(step==2){wm_mouse(&f.w,&f.d,width,height,0,0,0);move(&f,10,(int)height-10,1);assert(f.w.menu);}
  if(step==3){move(&f,10,(int)height-10,0);move(&f,10,(int)height-165*(int)scale,1);assert(!f.w.menu&&f.w.focus==0);}
  assert(compositor_present(&f.c,&f.w,&f.d,sample,step*2,1,0));
  assert(wm_render(&f.reference,&f.w,&f.d,sample,1));
  assert(!memcmp(f.front+1,f.expected+1,words*4));
  assert(f.front[0]==CANARY&&f.front[words+1]==CANARY&&f.scene[0]==CANARY&&f.scene[count+1]==CANARY);
 }
 free(f.front);free(f.expected);free(f.scene);
 printf("PASS %ux%u: login field damage, expanded desktop, maximize, menu, pointer and stride\n",width,height);
}
static void dump(struct fixture *f,const char *name){
 if(!getenv("SWAMP_PREVIEW"))return;
 FILE *out=fopen(name,"wb");assert(out);
 fprintf(out,"P6\n%u %u\n255\n",f->target.width,f->target.height);
 for(unsigned y=0;y<f->target.height;y++)for(unsigned x=0;x<f->target.width;x++){
  uint32_t v=f->target.pixels[(size_t)y*f->target.stride+x];
  fputc(v>>16,out);fputc(v>>8,out);fputc(v,out);
 }
 assert(!fclose(out));
}
static void select_at(struct fixture *f,int x,int y){
 int px=f->c.left+x*f->w.zoom/2,py=f->c.top+y*f->w.zoom/2;
 move(f,px,py,0);move(f,px,py,1);move(f,px,py,0);
}
static void scaling(unsigned width,unsigned height){
 struct fixture f={0};size_t words=(size_t)(width+7)*height;
 f.capacity=(size_t)width*height;f.windowed=1;
 f.front=malloc((words+2)*4);f.scene=malloc((f.capacity+2)*4);
 f.expected=calloc(words+2,4);
 uint32_t *bg=malloc(f.capacity*4);assert(bg&&f.front&&f.scene&&f.expected);
 for(size_t i=0;i<words+2;i++)f.front[i]=CANARY;
 f.scene[0]=f.scene[f.capacity+1]=CANARY;
 f.target=(struct surface){f.front+1,words,width,height,width+7};
 f.reference=(struct surface){f.expected+1,words,width,height,width+7};
 assert(compositor_init(&f.c,f.target,1,f.scene+1,f.capacity));
 wm_init(&f.w);wm_display(&f.w,width,height);live_init(&f.d);
 f.d.width=width;f.d.height=height;
 ui_sky_cache(bg,f.capacity);
 assert(compositor_layout(&f.c,&f.w)&&f.c.zoom==f.w.zoom);
 struct login_view view={.user="swamp",.count=5};
 compositor_login(&f.c,&view,1);
 if(width==1280)dump(&f,"build/desktop-login.ppm");
 const char *line="SwampOS 0.20.0-dev.43.2 Awakens / x86_64\nLive EXT4 mounted read-only.\nswamp> whoami\nswamp\nswamp> display\nDisplay: native UEFI GOP. R at boot: modes.\nswamp> ";
 while(*line)live_put(&f.d,*line++);
 check_frame(&f,0);
 if(width==1920){assert(f.w.zoom==4&&f.w.tools.icon*f.w.zoom/2==48);dump(&f,"build/desktop-fullhd.ppm");}
 wm_mouse(&f.w,&f.d,width,height,0,0,0);
 select_at(&f,f.w.width-22,7);
 assert(f.w.focus==TOOL_SETTINGS);check_frame(&f,0);
 if(width==1280)dump(&f,"build/desktop-settings.ppm");
 struct wm_rect settings=f.w.windows[TOOL_SETTINGS].rect;
 f.d.network=(struct net_summary){.profile=2,.dns=VPN_REQUIRED,
         .route={VPN_BLOCK,VPN_REQUIRED,VPN_DIRECT,VPN_DIRECT}};
 select_at(&f,settings.x+8+6*((settings.w-16)/7)+8,settings.y+34);
 assert(f.w.settings_page==NET_SETTINGS_TAB);
 check_frame(&f,1u<<TOOL_SETTINGS);
 if(width==1280)dump(&f,"build/network-settings.ppm");
 f.d.network.active=1;check_frame(&f,1u<<TOOL_SETTINGS);
 f.d.network.locked=1;check_frame(&f,1u<<TOOL_SETTINGS);
 f.d.network.locked=f.d.network.active=0;
 f.d.admin=1;
 f.d.network.peer[3]=(struct net_target){0xc0a86f6f,65535,SWP_TCP,0};
 select_at(&f,settings.x+25,settings.y+225);
 assert(f.w.peer.client==4);
 check_frame(&f,1u<<TOOL_SETTINGS);
 if(width==1280)dump(&f,"build/endpoint-settings.ppm");
 select_at(&f,settings.x+23,settings.y+66);
 assert(!f.w.peer.client);
 f.d.admin=0;
 f.d.network=(struct net_summary){0};
 select_at(&f,settings.x+14,settings.y+34);
 assert(!f.w.settings_page);
 check_frame(&f,1u<<TOOL_SETTINGS);
 int initial=f.w.zoom;
 wm_maximize(&f.w,0);
 for(int z=2;z<=6;z++){
  struct wm_rect r=f.w.windows[TOOL_SETTINGS].rect;
  int old=f.w.zoom;
  select_at(&f,r.x+143+((r.w-160)/5)*(z-2)+10,r.y+245);
  assert(f.w.zoom==(z<=f.w.limit?z:old));
  if(z>f.w.limit)continue;
  assert(wm_valid(&f.w)&&f.w.windows[0].rect.w==f.w.width&&f.w.windows[0].rect.h==f.w.height-WM_DOCK-WM_TOP);
  check_frame(&f,1u<<TOOL_SETTINGS);
  r=f.w.windows[TOOL_SETTINGS].rect;
  select_at(&f,r.x+143+((r.w-157)/4)*((z+1)%4)+10,r.y+69);
  assert(f.w.tools.theme==(unsigned)(z+1)%4);
  check_frame(&f,1u<<TOOL_SETTINGS);
  select_at(&f,r.x+50,r.y+230);
  int sy=f.c.top+(r.y+214)*z/2;
  int sx=f.c.left+(r.x+r.w-143)*z/2;
  move(&f,sx,sy,1);assert(f.w.sliding&&f.w.tools.font_size==14);
  move(&f,sx+45*z,sy,1);assert(f.w.tools.font_size==25);
  move(&f,sx+45*z,sy,0);assert(!f.w.sliding);
  check_frame(&f,1u<<TOOL_SETTINGS);
  f.w.phase=21;check_frame(&f,0);f.w.phase=0;check_frame(&f,0);
  ui_sky_cache(NULL,0);
  assert(wm_render(&f.reference,&f.w,&f.d,sample,1));
  for(unsigned y=0;y<height;y++)assert(!memcmp(f.front+1+(size_t)y*(width+7),f.expected+1+(size_t)y*(width+7),width*4));
  ui_sky_cache(bg,f.capacity);
  if(width==1920&&z==5)dump(&f,"build/desktop-125.ppm");
  struct login_view pass={.user="swamp",.password=1,.count=8};
  compositor_login(&f.c,&view,1);compositor_login(&f.c,&pass,0);
  memcpy(f.expected,f.front,(words+2)*4);compositor_login(&f.c,&pass,1);
  assert(!memcmp(f.expected,f.front,(words+2)*4));
  f.c.presented=0;check_frame(&f,0);
 }
 wm_key(&f.w,&f.d,'0');assert(f.w.zoom==initial);
 wm_maximize(&f.w,0);assert(wm_valid(&f.w));check_frame(&f,0);
 wm_key(&f.w,&f.d,'[');check_frame(&f,0);
 wm_key(&f.w,&f.d,']');check_frame(&f,0);
 wm_key(&f.w,&f.d,'t');check_frame(&f,1u<<TOOL_SETTINGS);
 ui_sky_cache(NULL,0);free(bg);free(f.front);free(f.expected);free(f.scene);
 printf("PASS %ux%u: native zoom 50 to %u percent, cached and partial frames, lock, icon and text controls, restore\n",width,height,f.w.limit*25);
}
int main(void){
 uint64_t tick=0;
 assert(gui_quanta(4,&tick)==0&&tick==0);
 assert(gui_quanta(11,&tick)==2&&tick==10);
 assert(gui_quanta(15,&tick)==1&&tick==15);
 assert(gui_quanta(177,&tick)==3&&tick==175);
 assert(gui_quanta(177,&tick)==0);
 tick=UINT64_MAX-3;assert(gui_quanta(2,&tick)==1&&tick==1);
 scaling(1280,720);scaling(1920,1080);scaling(1366,768);scaling(1024,768);scaling(1600,900);
 expanded(1024,768);expanded(1280,720);expanded(1366,768);expanded(1600,900);expanded(1920,1080);
 sequence(640,360,1);sequence(801,601,0);sequence(1291,733,0);sequence(1280,720,1);
 return 0;
}
