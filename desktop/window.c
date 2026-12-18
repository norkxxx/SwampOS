#include "window.h"
#include "../gui/appearance.h"
static const char *names[WM_COUNT]={"Terminal","Notes","Calculator","Monitor","Files","RAM files","Hex view","Paint","Settings","Guard"};
static int clamp(int64_t v,int lo,int hi){return v<lo?lo:v>hi?hi:(int)v;}
static int hit(struct wm_rect r,int x,int y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
static int shown(const struct wm_window*w){return w->open&&!w->minimized;}
static void refocus(struct wm_state*s){s->focus=WM_NONE;for(unsigned i=WM_COUNT;i;i--)if(shown(&s->windows[s->order[i-1]])){s->focus=s->order[i-1];break;}}
static void raise(struct wm_state*s,unsigned id){unsigned i=0;while(i<WM_COUNT&&s->order[i]!=id)i++;if(i==WM_COUNT)return;for(;i+1<WM_COUNT;i++)s->order[i]=s->order[i+1];s->order[WM_COUNT-1]=id;s->focus=id;s->sliding=0;s->dirty=1;}
void wm_open(struct wm_state*s,unsigned id){if(id>=WM_COUNT)return;s->windows[id].open=1;s->windows[id].minimized=0;s->menu=0;raise(s,id);}
void wm_close(struct wm_state*s,unsigned id){if(id>=WM_COUNT)return;s->windows[id].open=0;s->windows[id].minimized=0;if(id==TOOL_GUARD)s->tools.guard=(struct guard_editor){0};if(s->focus==id)refocus(s);s->drag=s->resize=WM_NONE;s->sliding=0;s->dirty=1;}
void wm_minimize(struct wm_state*s,unsigned id){if(id>=WM_COUNT||!s->windows[id].open)return;s->windows[id].minimized=1;if(s->focus==id)refocus(s);s->drag=s->resize=WM_NONE;s->sliding=0;s->dirty=1;}
void wm_maximize(struct wm_state*s,unsigned id){if(id>=WM_COUNT||!shown(&s->windows[id]))return;struct wm_window*w=&s->windows[id];if(w->maximized){w->rect=w->restore;w->maximized=0;}else{w->restore=w->rect;w->rect=(struct wm_rect){0,0,s->width,s->height-30};w->maximized=1;}s->drag=s->resize=WM_NONE;s->sliding=0;s->dirty=1;}
static void fit(struct wm_rect *r,int dx,int dy,int width,int height){
 r->w=clamp(r->w,160,width);r->h=clamp(r->h,100,height-30);
 r->x=clamp(r->x+dx,0,width-r->w);r->y=clamp(r->y+dy,0,height-30-r->h);
}
void wm_layout(struct wm_state*s,int width,int height){
 if(width<640||height<360||width>4096||height>4096)return;
 int dx=width/2-s->width/2,dy=height/2-s->height/2;
 s->width=width;s->height=height;
 for(unsigned i=0;i<WM_COUNT;i++){
  struct wm_window *w=s->windows+i;
  if(w->maximized){
   fit(&w->restore,dx,dy,width,height);
   w->rect=(struct wm_rect){0,0,width,height-30};
  }else fit(&w->rect,dx,dy,width,height);
 }
 s->drag=s->resize=WM_NONE;s->sliding=0;s->dirty=1;
}
int wm_zoom(struct wm_state*s,int z){
 if(z<2||z>s->limit||z==s->zoom)return 0;
 s->zoom=z;
 wm_layout(s,2*s->screen_w/z,2*s->screen_h/z);
 return 1;
}
void wm_display(struct wm_state*s,int width,int height){
 if(width<640||height<360||width>4096||height>4096)return;
 s->screen_w=width;s->screen_h=height;
 s->limit=clamp(2*width/640,2,clamp(2*height/360,2,6));
 wm_zoom(s,clamp(4,2,s->limit));
}
void wm_init(struct wm_state*s){*s=(struct wm_state){.width=640,.height=360};for(unsigned i=0;i<WM_COUNT;i++){s->order[i]=i;s->windows[i].rect=(struct wm_rect){76+(int)(i%5)*22,22+(int)(i%5)*14,448,242};}s->windows[0].rect=(struct wm_rect){89,35,508,254};s->windows[TOOL_SETTINGS].rect=(struct wm_rect){96,30,462,276};s->drag=s->resize=s->focus=WM_NONE;tools_init(&s->tools);wm_open(s,0);}
int wm_valid(const struct wm_state*s){if(!s||s->width<640||s->height<360||s->width>4096||s->height>4096||s->focus>WM_NONE||s->drag>WM_NONE||s->resize>WM_NONE)return 0;unsigned seen=0;for(unsigned i=0;i<WM_COUNT;i++){unsigned id=s->order[i];if(id>=WM_COUNT||(seen&(1u<<id)))return 0;seen|=1u<<id;struct wm_rect r=s->windows[i].rect;if(r.x<0||r.y<0||r.w<160||r.h<100||r.x>s->width-r.w||r.y>s->height-30-r.h)return 0;}return s->focus==WM_NONE||shown(&s->windows[s->focus]);}
static void slider(struct wm_state*s,int x){
 int pos=clamp(x,0,90);
 s->tools.font_size=14+(unsigned)(pos*11+45)/90;
 s->dirty=1;
}
static int settings_hit(struct wm_state*s,int x,int y,int w){
 int left=143,avail=w-left-14,step=avail/4;
 if(y>=236&&y<258&&x>=left&&x<left+avail&&avail>=200){
  int step=(avail-3)/5;
  if(x-left<5*step)wm_zoom(s,2+(x-left)/step);
  return 0;
 }
 if(y>=216&&y<252&&x>=12&&x<132){tools_key(&s->tools,TOOL_SETTINGS,'i');return 0;}
 if(y>=77&&y<97&&x>=10&&x<136)return x<74?NET_UI_ON:NET_UI_OFF;
 if(y>=184&&y<211&&x>=12&&x<132){
  tools_key(&s->tools,TOOL_SETTINGS,'5'+(x-12)/40);
 }else if(x>=left&&x<left+avail&&avail>=200){
  int local=x-left;
  if(y>=55&&y<119&&local<step*4)tools_key(&s->tools,TOOL_SETTINGS,'1'+local/step);
  if(y>=132&&y<165)tools_key(&s->tools,TOOL_SETTINGS,'m');
  if(y>=165&&y<198)tools_key(&s->tools,TOOL_SETTINGS,'t');
  if(y>=198&&y<231&&local>=avail-141){
   s->sliding=1;slider(s,local-(avail-129));
  }
 }
 return 0;
}
int wm_key(struct wm_state*s,struct live_state*d,int k){if(k==9){wm_open(s,s->focus==WM_NONE?0:(s->focus+1)%WM_COUNT);return 1;}if(k==27){wm_open(s,0);return 1;}if(s->focus==WM_NONE)return 1;if(s->focus>=5){if(s->focus==TOOL_SETTINGS&&(k=='['||k==']'||k=='0')){
  wm_zoom(s,k=='0'?clamp(4,2,s->limit):s->zoom+(k==']'?1:-1));
 }else if(s->focus==TOOL_PAINT&&(k=='S'||k=='L'||k=='G'||k=='B'||k=='X'))s->action=k=='S'?3:k=='L'?4:k=='G'?5:k=='B'?9:8;else if(s->focus==TOOL_SETTINGS&&(k=='n'||k=='N'||k=='o'||k=='O'))s->action=(k=='n'||k=='N')?NET_UI_ON:NET_UI_OFF;else if(s->focus==TOOL_GUARD&&(s->tools.guard.editing||k=='p'||k=='P'))s->action=tools_guard_key(&s->tools.guard,k);else tools_key(&s->tools,s->focus,k);s->dirty=1;return 1;}d->view=s->focus;return live_key(d,k);}
void wm_mouse(struct wm_state*s,struct live_state*d,unsigned width,unsigned height,int dx,int dy,unsigned buttons){
 if(width<640||height<360||width>4096||height>4096)return;
 if(!s->mouse_visible){s->mouse_x=(int)width/2;s->mouse_y=(int)height/2;s->mouse_visible=1;}
 s->mouse_x=clamp((int64_t)s->mouse_x+dx,0,(int)width-1);s->mouse_y=clamp((int64_t)s->mouse_y+dy,0,(int)height-1);
 int z=s->zoom?s->zoom:(width>=1280&&height>=720?4:2);
 int ox=((int)width-ui_px(s->width,z))/2,oy=((int)height-ui_px(s->height,z))/2;
 int x=ui_unit(s->mouse_x-ox,z),y=ui_unit(s->mouse_y-oy,z);int inside=s->mouse_x>=ox&&s->mouse_y>=oy&&x<s->width&&y<s->height;
 unsigned down=buttons&1,edge=down&&!(s->buttons&1);s->buttons=buttons&7;
 if(!down){s->drag=s->resize=WM_NONE;s->sliding=0;return;}
 if(s->sliding){
  struct wm_rect r=s->windows[TOOL_SETTINGS].rect;
  if(s->focus==TOOL_SETTINGS)slider(s,x-r.x-r.w+143);
  else s->sliding=0;
  return;
 }
 if(s->drag<WM_COUNT){s->dirty=1;struct wm_rect*r=&s->windows[s->drag].rect;r->x=clamp((int64_t)s->origin.x+x-s->anchor_x,0,s->width-r->w);r->y=clamp((int64_t)s->origin.y+y-s->anchor_y,0,s->height-30-r->h);return;}
 if(s->resize<WM_COUNT){s->dirty=1;struct wm_rect*r=&s->windows[s->resize].rect;r->w=clamp((int64_t)s->origin.w+x-s->anchor_x,s->resize==TOOL_SETTINGS?376:160,s->width-r->x);r->h=clamp((int64_t)s->origin.h+y-s->anchor_y,s->resize==TOOL_SETTINGS?266:100,s->height-30-r->y);return;}
 if(!edge||!inside)return;
 s->dirty=1;
 if(y>=s->height-30){if(x<80){s->menu^=1;return;}if(x>=s->width-42){wm_open(s,TOOL_SETTINGS);return;}
  unsigned slot=(unsigned)(x-80)/((s->width-122)/5);if(slot>=5)return;
  unsigned id=slot+(s->focus>=5&&s->focus<WM_COUNT?5:0);if(id<WM_COUNT&&s->windows[id].open){if(s->focus==id&&shown(&s->windows[id]))wm_minimize(s,id);else wm_open(s,id);}return;}
 if(s->menu){if(x<300&&y>=s->height-180&&y<s->height-30){unsigned id=(unsigned)(y-(s->height-180))/30+(x>=150?5:0);if(id<WM_COUNT)wm_open(s,id);}s->menu=0;return;}
 for(unsigned i=WM_COUNT;i;i--){unsigned id=s->order[i-1];struct wm_window*w=&s->windows[id];struct wm_rect r=w->rect;if(!shown(w)||!hit(r,x,y))continue;raise(s,id);
  if(y<r.y+20){if(x>=r.x+r.w-20)wm_close(s,id);else if(x>=r.x+r.w-40)wm_maximize(s,id);else if(x>=r.x+r.w-60)wm_minimize(s,id);else if(!w->maximized)s->drag=id;}
  else if(!w->maximized&&x>=r.x+r.w-12&&y>=r.y+r.h-12)s->resize=id;
  else if(id==1&&y>=r.y+24&&y<r.y+43&&x>=r.x+8&&x<r.x+110){s->action=x<r.x+58?1:2;}
  else if(id==4&&y>=r.y+30&&y<r.y+48){int col=(x-r.x-8)/42;if(col>=0&&col<3)d->file=(unsigned)col;d->dirty=1;}
  else if(id==TOOL_SETTINGS)s->action=settings_hit(s,x-r.x,y-r.y,r.w);
  else if(id==TOOL_GUARD&&x>=r.x+8&&x<r.x+r.w-8){
   int row=(y-r.y-28)/11;unsigned rows=(unsigned)(r.h-35)/11;
   if(y>=r.y+28&&row>=0&&(unsigned)row<rows){int k=0;
    if(row==0)k='p';else if(s->tools.guard.editing&&r.w>=220){if(row==1)k=x<r.x+r.w/2?'k':'j';else if(row>=3&&row<=8)k='1'+row-3;else if(row==9)k=x<r.x+r.w/2?'a':'0';else if(row==10)k='r';}
    if(k)s->action=tools_guard_key(&s->tools.guard,k);
   }
  }
  else if(id==TOOL_PAINT&&x>=r.x+8&&y>=r.y+48){unsigned px=(unsigned)(x-r.x-8)/5,py=(unsigned)(y-r.y-48)/3;if(px<PAINT_W&&py<PAINT_H)tools_paint_at(&s->tools,px,py);}
  s->origin=r;s->anchor_x=x;s->anchor_y=y;return;
 }
 if(x<70){unsigned id=(unsigned)y/60;if(id<5)wm_open(s,id);}
}
static void rect(struct painter*p,int x,int y,int w,int h,uint32_t c){
 struct screen_rect b=ui_box(x,y,w,h,p->z);
 surface_rect(p->s,p->ox+b.x,p->oy+b.y,b.w,b.h,ui_format(c,p->f));
}
static void text(struct painter*p,int x,int y,const char*t,unsigned limit,uint32_t c){
 char b[110];unsigned i=0;if(limit>=sizeof b)limit=sizeof b-1;
 while(i<limit&&t[i]){b[i]=t[i];i++;}b[i]=0;
 ui_label(p,x,y,(int)limit*6,b,UI_MONO,16,c,0);
}
static void number(char*b,uint64_t v){char tmp[24];unsigned n=0;do{tmp[n++]=(char)('0'+v%10);v/=10;}while(v);unsigned i=0;while(n)b[i++]=tmp[--n];b[i]=0;}
static void lines(struct painter*p,const char*t,int x,int y,unsigned cols,unsigned rows){char b[110];if(cols>=sizeof b)cols=sizeof b-1;for(unsigned r=0;*t&&r<rows;r++){unsigned n=0;while(*t&&*t!='\n'&&n<cols)b[n++]=*t++;b[n]=0;text(p,x,y+(int)r*11,b,cols,ui_ink(p->p));if(*t=='\n')t++;}}
static void switch_control(struct painter*u,int x,int y,int enabled){
 const struct palette *a=u->p;
 ui_fill(u,x,y,27,15,8,enabled?a->accent:a->edge,256);
 ui_fill(u,x+(enabled?14:2),y+2,11,11,6,enabled?a->night:ui_ink(a),256);
}
static void settings(struct painter*u,const struct tools_state*t,const struct live_state*d,struct wm_rect r,int zoom,int limit){
 const struct palette *a=u->p;
 int x=r.x,y=r.y,w=r.w,left=x+143,space=w-157;
 uint32_t fg=ui_ink(a),muted=ui_muted(a);
 if(w<376||r.h<266){
  ui_text(u,x+10,y+30,w-20,a->name,a->accent);
  ui_text(u,x+10,y+48,w-20,"Themes 1-7   M / T",fg);
  ui_text(u,x+10,y+64,w-20,"N enable   O stop",fg);
  return;
 }
 ui_fill(u,x+7,y+27,129,r.h-34,10,a->panel,u->solid?256:175);
 ui_label(u,x+15,y+36,110,"Network",UI_BODY,18,fg,0);
 ui_label(u,x+15,y+53,115,d->network.locked?"VPN lock":d->network.blocked?"Stopped":
    d->network.active?"Connected":d->network.profile==2?"VirtualBox":d->network.profile?"VM profile":"Offline",UI_BODY,16,a->light,0);
 for(int i=0;i<2;i++){
  int bx=x+12+60*i;
  ui_fill(u,bx,y+77,57,20,10,a->edge,145);
  ui_label(u,bx,y+82,57,i?"O  Stop":"N  Enable",UI_BODY,15,fg,1);
 }
 ui_label(u,x+14,y+102,115,d->denied?"Use su in Terminal":d->admin?"Administrator":"Admin access required",
          UI_BODY,14,d->denied?0xffba80:muted,0);
 ui_fill(u,x+14,y+119,110,1,0,a->edge,130);
 ui_text(u,x+14,y+130,110,"Display",fg);
 char b[16];
 number(b,d->width);ui_text(u,x+14,y+144,26,b,a->light);
 ui_text(u,x+41,y+144,9,"x",muted);
 number(b,d->height);ui_text(u,x+51,y+144,26,b,a->light);
 ui_label(u,x+14,y+157,115,"R at boot for modes",UI_BODY,14,muted,0);
 ui_label(u,x+14,y+174,112,"Classic themes",UI_BODY,15,fg,0);
 for(unsigned i=4;i<7;i++){
  int bx=x+12+40*(int)(i-4);
  const struct palette *bkg=ui_palette(i);
  ui_fill(u,bx,y+188,38,19,7,t->theme==i?a->accent:bkg->start,256);
  ui_label(u,bx,y+193,38,bkg->name,UI_BODY,13,t->theme==i?a->night:ui_ink(bkg),1);
 }
 ui_fill(u,x+12,y+218,118,32,8,a->edge,123);
 ui_label(u,x+19,y+229,65,"I   Icons",UI_BODY,17,fg,0);
 number(b,ui_px(t->icon,zoom));
 ui_label(u,x+79,y+229,23,b,UI_MONO,16,a->accent,1);
 ui_label(u,x+103,y+229,20,"px",UI_BODY,15,muted,0);
 ui_label(u,left+3,y+32,space-94,"Appearance",UI_TITLE,24,fg,0);
 ui_label(u,left+space-92,y+34,88,a->name,UI_BODY,16,a->accent,1);
 int step=space/4;
 for(unsigned i=0;i<4;i++){
  const struct palette *q=ui_palette(i);
  int bx=left+(int)i*step,bw=step-4;
  ui_fill(u,bx,y+55,bw,64,9,i==t->theme?a->accent:a->edge,i==t->theme?256:110);
  ui_fill(u,bx+1,y+56,bw-2,62,8,a->panel,256);
  ui_grad(u,bx+4,y+59,bw-8,38,6,q->start,q->end);
  ui_fill(u,bx+bw-24,y+64,12,12,6,q->light,140);
  for(int j=4;j<bw-4;j++){
   int h=6+(j*19/bw+((j*35/bw)%9))%7;
   ui_fill(u,bx+j,y+96-h,1,h,0,q->night,158);
  }
  char key[]={(char)('1'+i),0};
  ui_label(u,bx+8,y+63,12,key,UI_MONO,16,ui_ink(q),0);
  if(i==t->theme){
   ui_fill(u,bx+bw-22,y+60,17,17,9,a->accent,256);
   ui_icon(u,bx+bw-22,y+60,12,a->night);
  }
  const char *short_name[]={"Aurora","Violet","Ocean","Copper"};
  ui_label(u,bx+1,y+102,bw-2,bw<67?short_name[i]:q->name,UI_BODY,14,i==t->theme?a->accent:fg,1);
 }
 ui_fill(u,left,y+132,space-3,99,10,a->panel,u->solid?256:212);
 static const char *const labels[]={"Background motion","Transparent panels","Terminal text"};
 for(int i=0;i<3;i++){
  int top=y+132+i*33;
  if(i)ui_fill(u,left+10,top,space-23,1,0,a->edge,110);
  ui_label(u,left+11,top+11,space-(i==2?152:70),labels[i],UI_BODY,17,fg,0);
  if(i<2){
   ui_label(u,left+space-58,top+11,14,i?"T":"M",UI_MONO,14,muted,0);
   switch_control(u,left+space-41,top+9,i?!t->solid:t->motion);
  }
 }
 int at=left+space-129;
 int len=(int)(t->font_size-14)*90/11;
 ui_fill(u,at,y+214,90,2,1,a->edge,256);
 ui_fill(u,at,y+214,len,2,1,a->accent,256);
 ui_fill(u,at+len-5,y+210,10,10,5,a->accent,256);
 number(b,t->font_size);
 ui_label(u,at+99,y+209,24,b,UI_MONO,17,fg,1);
 static const char *const labels_z[]={"50%","75%","100%","125%","150%"};
 int bw=(space-3)/5;
 for(int k=0;k<5;k++){
  int x1=left+k*bw;
  uint32_t color=k+2==zoom?a->night:k+2>limit?ui_mix(a->panel,muted,130):fg;
  ui_fill(u,x1,y+236,bw-2,21,7,k+2==zoom?a->accent:a->panel,256);
  ui_label(u,x1,y+242,bw-2,labels_z[k],UI_BODY,16,color,1);
 }
 ui_label(u,left+3,y+260,space-6,"[   ]   UI scale      0   Reset      -   +   Text",UI_BODY,15,muted,0);
}

static void client(struct painter*p,const struct live_state*d,struct live_stats st,unsigned id,struct wm_rect r,unsigned note_status,unsigned size){int x=r.x+8,y=r.y+28;unsigned cols=(unsigned)(r.w-16)/6,rows=(unsigned)(r.h-35)/11;
 if(id==0)ui_console(p,d,x+4,y,r.w-24,r.h-36,size);
 else if(id==1){ui_fill(p,x,y-4,46,16,6,p->p->start,256);text(p,x+3,y,"SAVE",6,ui_ink(p->p));ui_fill(p,x+50,y-4,46,16,6,p->p->start,256);text(p,x+53,y,"LOAD",6,ui_ink(p->p));if(note_status)text(p,x,y+14,note_status==1?"SAVED IN RAM":note_status==2?"LOADED FROM RAM":"RAM FILE ERROR",cols,p->p->light);if(rows>3)lines(p,d->note,x,y+33,cols,rows-3); }
 else if(id==2){text(p,x,y,"EXPRESSION:",cols,ui_muted(p->p));text(p,x,y+12,d->expr,cols,ui_ink(p->p));text(p,x,y+30,"RESULT:",cols,ui_muted(p->p));text(p,x,y+42,d->answer,cols,ui_ink(p->p));}
 else if(id==3){char b[24];text(p,x,y,"TIMER TICKS",cols,ui_muted(p->p));number(b,st.ticks);text(p,x,y+11,b,cols,ui_ink(p->p));text(p,x,y+24,"FREE / TOTAL FRAMES",cols,ui_muted(p->p));number(b,st.free);text(p,x,y+35,b,cols,ui_ink(p->p));number(b,st.total);text(p,x+66,y+35,b,cols>11?cols-11:0,ui_ink(p->p));
  if(rows>=6)text(p,x,y+55,d->network.locked?"VPN LOCK":d->network.active?(d->network.intel?"INTEL 82540EM":"VIRTIO NET"):
      (d->network.profile&&!d->network.blocked?"NETWORK IDLE":"NETWORK OFF"),cols,p->p->light);
  if(rows>=7){text(p,x,y+66,"FLOWS",cols,ui_muted(p->p));number(b,d->network.flows);text(p,x+66,y+66,b,cols-11,ui_ink(p->p));}
  if(rows>=8){text(p,x,y+77,"RX BYTES",cols,ui_muted(p->p));number(b,d->network.rx);text(p,x+66,y+77,b,cols-11,ui_ink(p->p));}
  if(rows>=9){text(p,x,y+88,"TX BYTES",cols,ui_muted(p->p));number(b,d->network.tx);text(p,x+66,y+88,b,cols-11,ui_ink(p->p));}
 }
 else if(id==4){text(p,x,y+6,"1:TXT  2:BIN  3:DIR",cols,ui_muted(p->p));if(rows>2)lines(p,d->files_text,x,y+22,cols,rows-2);}
}
static void extra_client(struct painter*p,const struct tools_state*t,const struct live_state*d,unsigned id,struct wm_rect r,int zoom,int limit){
 int x=r.x+8,y=r.y+28;unsigned cols=(unsigned)(r.w-16)/6,rows=(unsigned)(r.h-35)/11;char b[110];
 if(id==TOOL_RAM){text(p,x,y,"J/K SELECT - TAB TO HEX",cols,ui_muted(p->p));if(rows<2)return;unsigned first=t->selected>=rows-1?t->selected-(rows-2):0;for(unsigned i=first;i<t->count&&i-first<rows-1;i++){text(p,x,y+11*(int)(i-first+1),t->names[i],cols>9?cols-9:cols,i==t->selected?p->p->light:ui_ink(p->p));if(cols>10){number(b,t->sizes[i]);text(p,x+(int)(cols-8)*6,y+11*(int)(i-first+1),b,8,ui_muted(p->p));}}}
 else if(id==TOOL_HEX){text(p,x,y,t->count?t->names[t->selected]:"NO RAM FILES",cols,ui_ink(p->p));if(rows<3)return;text(p,x,y+11,"J/K FILE  N/P OFFSET",cols,ui_muted(p->p));static const char h[]="0123456789ABCDEF";unsigned per=cols>=28?8:4;for(unsigned row=0;row<rows-2;row++){size_t off=t->offset+row*per;if(off>=t->length)break;unsigned k=0;for(int z=3;z>=0;z--)b[k++]=h[(off>>(z*4))&15];b[k++]=' ';for(unsigned i=0;i<per&&off+i<t->length;i++){unsigned v=t->bytes[off+i];b[k++]=h[v>>4];b[k++]=h[v&15];b[k++]=' ';}b[k]=0;text(p,x,y+22+(int)row*11,b,cols,ui_ink(p->p));}}
 else if(id==TOOL_PAINT){text(p,x,y,"0-5 INK / WASD / SPACE",cols,ui_muted(p->p));text(p,x,y+10,"G DEMO / B WAVE / X STOP",cols,ui_muted(p->p));for(unsigned yy=0;yy<PAINT_H;yy++)for(unsigned xx=0;xx<PAINT_W;xx++)rect(p,x+(int)xx*5,r.y+48+(int)yy*3,5,3,tools_color(t->canvas[yy*PAINT_W+xx]));rect(p,x+(int)t->px*5,r.y+48+(int)t->py*3,5,1,0xffffff);if(r.h>=112)text(p,x,r.y+90,t->status==1?"SAVED":t->status==2?"LOADED":t->status==3?"FILE / DEMO ERROR":t->status==4?"RING 3 FRAME":t->status==5?"RING 3 RUNNING":t->status==6?"CLIENT STOPPED":"RAM ONLY",cols,p->p->light);}
 else if(id==TOOL_SETTINGS)settings(p,t,d,r,zoom,limit);
 else if(id==TOOL_GUARD&&t->guard.editing){const struct guard_editor*g=&t->guard;
  static const char *const labels[]={"1 CONSOLE","2 FILE RESOURCE","3 IPC","4 SCRATCH","5 GUI","6 NETWORK"};
  text(p,x,y,"P: AUDIT / POLICY EDITOR",cols,ui_muted(p->p));
  if(rows>1)text(p,x,y+11,"K PREV / J NEXT APP",cols,ui_ink(p->p));
  if(rows>2)text(p,x,y+22,tools_guard_path(g->app)?tools_guard_path(g->app):"INVALID APP",cols,p->p->light);
  if(g->valid)for(unsigned i=0;i<6&&i+3<rows;i++){
   unsigned row=i+3;uint64_t bit=tools_guard_bit(i);text(p,x,y+(int)row*11,labels[i],cols>9?cols-9:cols,ui_ink(p->p));
   if(cols>=19)text(p,x+(int)(cols-8)*6,y+(int)row*11,g->draft&bit?"ALLOW":"DENY",8,g->draft&bit?p->p->accent:p->p->light);
  }
  if(rows>9){text(p,x,y+99,"A APPLY",cols/2,ui_ink(p->p));text(p,r.x+r.w/2+4,y+99,"0 DENY ALL",cols/2,p->p->light);}
  if(rows>10)text(p,x,y+110,"R RELOAD / DISCARD",cols,ui_ink(p->p));
  if(rows>11)text(p,x,y+121,d->denied?"ROOT REQUIRED / USE SU":g->status==2?"STALE / RELOAD":!g->valid?"UNAVAILABLE / RELOAD":g->status==1?"APPLIED":g->draft!=g->actual?"UNSAVED CHANGES":"CURRENT CEILING",cols,p->p->light);
  if(rows>12)text(p,x,y+132,"CEILING ONLY - NO AUTO GRANTS",cols,ui_muted(p->p));
 }
 else if(id==TOOL_GUARD){text(p,x,y,"P: POLICY / AUDIT LOG",cols,ui_muted(p->p));if(rows<2)return;for(unsigned i=t->audit_offset;i<t->audit_count&&i-t->audit_offset<rows-1;i++){int yy=y+11*(int)(i-t->audit_offset+1);number(b,t->events[i].seq);text(p,x,yy,b,8,ui_ink(p->p));number(b,t->events[i].kind);text(p,x+54,yy,b,5,ui_muted(p->p));text(p,x+90,yy,t->events[i].result<0?"ERR":"OK",cols>15?cols-15:0,t->events[i].result<0?p->p->light:ui_ink(p->p));}}
}
static void paint_scene(struct surface*s,const struct wm_state*w,const struct live_state*d,struct live_stats st,unsigned f,int ox,int oy,int z){
 const struct palette *a=ui_palette(w->tools.theme);
 struct painter p={s,ox,oy,z,f,a,w->tools.solid};
 uint32_t fg=ui_ink(a),muted=ui_muted(a);
 ui_sky(&p,w->width,w->height,w->phase);
 for(unsigned i=0;i<5;i++){
  int y=9+(int)i*60;
  int size=(int)w->tools.icon,half=size/2;
  ui_fill(&p,34-half,y+17-half,size,size,size/3,a->edge,220);
  ui_grad(&p,35-half,y+18-half,size-2,size-2,size/3-1,a->start,a->end);
  ui_symbol(&p,38-half,y+21-half,size-8,i,i==w->focus?a->accent:fg);
  ui_label(&p,1,y+21+half,66,names[i],UI_BODY,17,fg,1);
 }
 for(unsigned i=0;i<WM_COUNT;i++){
  unsigned id=w->order[i];const struct wm_window *win=&w->windows[id];
  if(!shown(win))continue;
  struct wm_rect r=win->rect;
  struct screen_rect wr=ui_box(r.x,r.y,r.w,r.h,z);wr.x+=ox;wr.y+=oy;
  struct surface inside;
  if(!surface_crop(s,&wr,&inside))continue;
  struct painter wp={&inside,ox-wr.x,oy-wr.y,z,f,a,p.solid};
  int focus=w->focus==id;
  int rad=win->maximized?0:12;
  uint32_t frame=focus?a->edge:ui_mix(a->night,a->edge,130);
  ui_fill(&p,r.x,r.y,r.w,r.h,rad,frame,158);
  ui_fill(&p,r.x+1,r.y+1,r.w-2,r.h-2,rad?rad-1:0,a->night,p.solid?256:216);
  ui_fill(&p,r.x+1,r.y+1,r.w-2,20,rad?rad-1:0,a->panel,256);
  ui_fill(&p,r.x+1,r.y+11,r.w-2,11,0,a->panel,256);
  ui_icon(&p,r.x+7,r.y+3,id,focus?a->accent:muted);
  ui_label(&p,r.x+29,r.y+6,r.w-97,id==0&&d->admin?"Terminal   /   root":names[id],UI_BODY,17,focus?fg:muted,0);
  int right=r.x+r.w,cy=r.y+10;
  for(int j=0;j<3;j++){
   int cx=right-11-20*j;
   uint32_t btn=j==0?0xfd999a:j==1?a->light:a->accent;
   ui_fill(&p,cx-5,cy-5,11,11,6,focus?btn:muted,focus?234:140);
   uint32_t c=a->night;
   if(j==0){
    ui_stroke(&p,cx-2,cy-2,cx+2,cy+2,c,230);
    ui_stroke(&p,cx+2,cy-2,cx-2,cy+2,c,230);
   }else{
    ui_stroke(&p,cx-2,cy,cx+2,cy,c,220);
    if(j==1)ui_stroke(&p,cx,cy-2,cx,cy+2,c,220);
   }
  }
  if(id<5)client(&wp,d,st,id,r,w->note_status,w->tools.font_size);
  else extra_client(&wp,&w->tools,d,id,r,z,w->limit?w->limit:z);
  if(!win->maximized){
   ui_stroke(&p,right-12,r.y+r.h-5,right-5,r.y+r.h-12,a->edge,256);
   ui_stroke(&p,right-9,r.y+r.h-4,right-4,r.y+r.h-9,a->light,256);
  }
 }
 int work=w->height-30;
 ui_fill(&p,3,work+1,w->width-6,27,14,a->panel,p.solid?256:205);
 ui_fill(&p,6,work+3,70,23,12,w->menu?a->accent:a->edge,w->menu?256:120);
 ui_icon(&p,14,work+6,10,w->menu?a->night:a->accent);
 ui_label(&p,35,work+10,39,"Swamp",UI_BODY,17,w->menu?a->night:fg,0);
 unsigned page=w->focus>=5&&w->focus<WM_COUNT?5:0;
 int width=(w->width-122)/5;
 for(unsigned j=0;j<5;j++){
  unsigned i=page+j;int bx=80+(int)j*width;
  if(w->windows[i].open){
   ui_fill(&p,bx,work+3,width-4,23,12,w->focus==i?a->accent:a->edge,w->focus==i?256:90);
   ui_label(&p,bx+1,work+10,width-6,names[i],UI_BODY,17,w->focus==i?a->night:fg,1);
  }
 }
 ui_icon(&p,w->width-30,work+6,TOOL_SETTINGS,a->accent);
 if(w->menu){
  ui_fill(&p,3,work-150,297,149,13,a->night,p.solid?256:247);
  for(unsigned i=0;i<WM_COUNT;i++){
   int x=5+(int)(i/5)*147,y=work-148+(int)(i%5)*29;
   ui_fill(&p,x+1,y+1,144,26,10,a->panel,220);
   ui_icon(&p,x+10,y+6,i,a->light);
   ui_text(&p,x+35,y+9,100,names[i],fg);
  }
 }
}
int wm_paint_region(struct surface *scene,struct screen_rect r,const struct wm_state *w,
                    const struct live_state *d,struct live_stats st,unsigned f){
 struct surface part;
 if(!w||!d||f>1||!surface_crop(scene,&r,&part))return 0;
 int z=w->zoom?w->zoom:(scene->width==(unsigned)w->width*2&&scene->height==(unsigned)w->height*2?4:2);
 paint_scene(&part,w,d,st,f,-r.x,-r.y,z);
 return 1;
}
int wm_render(struct surface *s,const struct wm_state *w,const struct live_state *d,struct live_stats st,unsigned f){
 if(!surface_valid(s)||s->width<640||s->height<360||f>1||!wm_valid(w)||!d)return 0;
 int z=w->zoom?w->zoom:(s->width>=1280&&s->height>=720?4:2);
 surface_rect(s,0,0,(int)s->width,(int)s->height,ui_format(0x07110c,f));
 struct screen_rect r=ui_box(0,0,w->width,w->height,z);
 r.x=((int)s->width-r.w)/2;r.y=((int)s->height-r.h)/2;
 struct surface part;
 if(!surface_crop(s,&r,&part))return 0;
 paint_scene(&part,w,d,st,f,0,0,z);
 if(w->mouse_visible)surface_cursor(s,w->mouse_x,w->mouse_y,f);
 return 1;
}
