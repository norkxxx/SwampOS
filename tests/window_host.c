#include "../desktop/window.h"
#include <assert.h>
#include <stdio.h>
#include <limits.h>
#include <string.h>
static uint32_t pixels[640*360+2];
static void move(struct wm_state*w,struct live_state*d,int x,int y,unsigned b){wm_mouse(w,d,640,360,x-w->mouse_x,y-w->mouse_y,b);}
static void click(struct wm_state*w,struct live_state*d,int x,int y){move(w,d,x,y,0);move(w,d,x,y,1);move(w,d,x,y,0);}
static void preview(void){FILE*f=fopen("build/awakens-preview.ppm","wb");assert(f);fprintf(f,"P6\n640 360\n255\n");for(unsigned i=1;i<=640*360;i++){uint32_t c=pixels[i];fputc(c>>16,f);fputc(c>>8,f);fputc(c,f);}assert(!fclose(f));}
int main(void){struct wm_state w;struct live_state d;wm_init(&w);live_init(&d);assert(wm_valid(&w)&&w.focus==0);wm_mouse(&w,&d,640,360,0,0,0);
 click(&w,&d,30,90);assert(w.focus==1&&w.windows[0].open);assert(wm_key(&w,&d,'a')&&d.note[0]=='a');click(&w,&d,w.windows[1].rect.x+20,w.windows[1].rect.y+32);assert(w.action==1);w.action=0;click(&w,&d,w.windows[1].rect.x+70,w.windows[1].rect.y+32);assert(w.action==2);w.action=0;
 struct wm_rect r=w.windows[1].rect;move(&w,&d,r.x+84,r.y+10,0);move(&w,&d,r.x+84,r.y+10,1);move(&w,&d,r.x+114,r.y+20,1);move(&w,&d,r.x+114,r.y+20,0);assert(w.windows[1].rect.x==r.x+30&&w.windows[1].rect.y==r.y+10);
 r=w.windows[1].rect;move(&w,&d,r.x+r.w-5,r.y+r.h-5,0);move(&w,&d,r.x+r.w-5,r.y+r.h-5,1);move(&w,&d,r.x+r.w-35,r.y+r.h-35,1);move(&w,&d,r.x+r.w-35,r.y+r.h-35,0);assert(w.windows[1].rect.w==r.w-30&&w.windows[1].rect.h==r.h-30);
 r=w.windows[1].rect;click(&w,&d,r.x+r.w-39,r.y+11);assert(w.windows[1].maximized&&w.windows[1].rect.w==640);click(&w,&d,640-39,WM_TOP+11);assert(!w.windows[1].maximized&&w.windows[1].rect.w==r.w);
 click(&w,&d,r.x+r.w-26,r.y+11);assert(w.windows[1].minimized&&w.focus==0);click(&w,&d,61,349);assert(!w.windows[1].minimized&&w.focus==1);click(&w,&d,r.x+r.w-13,r.y+11);assert(!w.windows[1].open&&w.focus==0);
 click(&w,&d,15,349);assert(w.menu);click(&w,&d,30,258);assert(w.focus==2&&!w.menu);for(const char*p="19*23";*p;p++)assert(wm_key(&w,&d,*p));wm_key(&w,&d,10);assert(!strcmp(d.answer,"437"));
 struct surface s={pixels+1,640*360,640,360,640};pixels[0]=pixels[640*360+1]=0x12345678;wm_init(&w);live_clear(&d);for(const char*p="SWAMPOS 0.20.0 DEVELOPMENT\nSecurity has layers.\nswamp> ";*p;p++)live_put(&d,*p);wm_open(&w,2);w.windows[2].rect=(struct wm_rect){280,145,330,170};assert(wm_render(&s,&w,&d,(struct live_stats){0},1));preview();
 wm_open(&w,TOOL_SETTINGS);r=w.windows[TOOL_SETTINGS].rect;
 assert(wm_key(&w,&d,'N')&&w.action==NET_UI_ON);
 assert(wm_key(&w,&d,'o')&&w.action==NET_UI_OFF);
 click(&w,&d,r.x+25,r.y+86);assert(w.action==NET_UI_ON);
 click(&w,&d,r.x+95,r.y+86);assert(w.action==NET_UI_OFF);
 w.action=0;
 puts("PASS: Settings network keyboard and mouse controls");
 for(unsigned size=0;size<2;size++){
  if(size)w.windows[TOOL_SETTINGS].rect=(struct wm_rect){40,30,376,270};
  r=w.windows[TOOL_SETTINGS].rect;
  click(&w,&d,r.x+8+6*((r.w-16)/7)+9,r.y+35);
  assert(w.settings_page==NET_SETTINGS_TAB&&!w.action);
  for(unsigned row=0;row<7;row++){
   unsigned cols=row<2?2:3;
   int y=row<3?52+row*26:149+(row-3)*23;
   for(unsigned col=0;col<cols;col++){
    unsigned action=row==0?(col?NET_UI_OFF:NET_UI_ON):row==1?(col?NET_LOCK_ENABLE:NET_LOCK_DISABLE):
          row==2?NET_DNS_BASE+VPN_DIRECT-col:NET_ROUTE_BASE+3*(row-3)+VPN_DIRECT-col;
    int x=126+col*((r.w-139)/cols);
    click(&w,&d,r.x+x+8,r.y+y+6);assert(w.action==action);
    w.action=0;click(&w,&d,r.x+x+8,r.y+y+20);assert(!w.action);
   }
  }
  click(&w,&d,r.x+14,r.y+31);assert(!w.settings_page&&!w.action);
 }
 d.network.dns=VPN_DIRECT;
 assert(wm_key(&w,&d,'v')&&w.settings_page==NET_SETTINGS_TAB);
 assert(wm_key(&w,&d,'l')&&wm_key(&w,&d,10)&&w.action==NET_DNS_BASE+VPN_REQUIRED);
 w.action=0;
 assert(wm_key(&w,&d,'j')&&wm_key(&w,&d,'l')&&wm_key(&w,&d,13)&&w.action==NET_ROUTE_BASE+VPN_BLOCK);
 w.action=0;
 assert(wm_key(&w,&d,'e')&&w.peer.client==1);
 d.admin=0;wm_key(&w,&d,'4');wm_key(&w,&d,10);assert(!w.action&&!w.peer.length);
 assert(wm_key(&w,&d,27)&&!w.peer.client);
 d.admin=1;
 click(&w,&d,r.x+40,r.y+154);assert(w.peer.client==1);
 for(const char *q="10.0.2.2:4242";*q;q++)assert(wm_key(&w,&d,*q));
 assert(!strcmp(w.peer.address,"10.0.2.2 4242"));
 click(&w,&d,r.x+290,r.y+192);assert(w.action==NET_SAVE_PEER);w.action=0;
 assert(wm_key(&w,&d,'r')&&w.action==NET_DROP_PEER);w.action=0;
 assert(wm_key(&w,&d,'c')&&!w.peer.length);
 for(unsigned i=0;i<30;i++)wm_key(&w,&d,'7');
 assert(w.peer.length==21&&w.peer.result==PEER_TOOLONG);
 assert(wm_key(&w,&d,8)&&w.peer.length==20&&w.peer.result==PEER_DRAFT);
 click(&w,&d,r.x+24,r.y+66);assert(!w.peer.client);
 assert(wm_key(&w,&d,'v')&&!w.settings_page&&!w.net_cursor);
 puts("PASS: Network tab, keyboard, explicit policy requests, inert gaps and tab changes at two sizes");
 wm_init(&w);w.mouse_visible=1;wm_open(&w,2);r=w.windows[2].rect;
 click(&w,&d,r.x+132,r.y+125);
 click(&w,&d,r.x+385,r.y+154);
 click(&w,&d,r.x+132,r.y+154);
 click(&w,&d,r.x+299,r.y+215);
 assert(!strcmp(d.answer,"28"));
 wm_open(&w,TOOL_PAINT);r=w.windows[TOOL_PAINT].rect;
 click(&w,&d,r.x+301,r.y+111);assert(w.tools.ink==4);
 move(&w,&d,r.x+16,r.y+60,1);move(&w,&d,r.x+26,r.y+60,1);move(&w,&d,r.x+46,r.y+60,0);
 assert(w.tools.canvas[0]==4&&w.tools.canvas[1]==4&&!w.tools.canvas[3]&&!w.brush);
 wm_open(&w,3);r=w.windows[3].rect;
 w.jobs[0]=(struct job_info){.pid=78,.name="gui-wave"};w.job_count=1;
 click(&w,&d,r.x+r.w-91,r.y+116);assert(w.action==JOB_PAUSE&&w.target==78);
 w.action=0;w.jobs[0].paused=1;
 click(&w,&d,r.x+r.w-91,r.y+116);assert(w.action==JOB_RESUME&&w.target==78);
 w.action=0;
 click(&w,&d,r.x+r.w-31,r.y+116);assert(!w.action&&w.confirm==78);
 w.jobs[0].pid=84;click(&w,&d,r.x+r.w-31,r.y+116);assert(!w.action&&w.confirm==84);
 click(&w,&d,r.x+r.w-31,r.y+116);assert(w.action==JOB_END&&w.target==84);
 w.action=0;click(&w,&d,r.x+100,r.y+34);assert(w.windows_tab);
 click(&w,&d,r.x+162,r.y+60);assert(w.windows[0].minimized);
 click(&w,&d,r.x+162,r.y+60);assert(w.focus==0);
 puts("PASS: pointer calculator, brush, pause/resume, stable PID confirmation and window manager");
 unsigned seed=1;for(unsigned i=0;i<100000;i++){seed=seed*1664525u+1013904223u;switch(seed%8){case 0:wm_open(&w,(seed>>8)%WM_COUNT);break;case 1:wm_close(&w,(seed>>8)%WM_COUNT);break;case 2:wm_minimize(&w,(seed>>8)%WM_COUNT);break;case 3:wm_maximize(&w,(seed>>8)%WM_COUNT);break;default:wm_mouse(&w,&d,640,360,(int)((seed>>8)%1000)-500,(int)((seed>>18)%1000)-500,(seed>>5)&7);break;}assert(wm_valid(&w));if(i%1000==0)assert(wm_render(&s,&w,&d,(struct live_stats){i,i,50000},i&1));}wm_mouse(&w,&d,640,360,INT_MAX,INT_MIN,0);assert(wm_valid(&w));assert(pixels[0]==0x12345678&&pixels[640*360+1]==0x12345678);puts("PASS: window drag/resize/focus/minimize/maximize/restore/close, taskbar, launcher, calculator, 100000 window events, framebuffer canaries");}
