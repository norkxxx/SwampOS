#include "compositor.h"

#define RECT_LIMIT (2 * WM_COUNT + 6)
struct damage {struct screen_rect list[RECT_LIMIT]; unsigned count;};

static int minimum(int a,int b){return a<b?a:b;}
static int maximum(int a,int b){return a>b?a:b;}
static void add(struct damage *d,struct screen_rect r,int width,int height){
 int right=minimum(width,r.x+r.w),bottom=minimum(height,r.y+r.h);
 r.x=maximum(0,r.x);r.y=maximum(0,r.y);r.w=right-r.x;r.h=bottom-r.y;
 if(r.w<=0||r.h<=0)return;
 /* Merge touching regions only if their bounding box is economical. */
 for(unsigned i=0;i<d->count;){
  struct screen_rect b=d->list[i];
  int left=minimum(r.x,b.x),top=minimum(r.y,b.y);
  int rw=maximum(r.x+r.w,b.x+b.w)-left,rh=maximum(r.y+r.h,b.y+b.h)-top;
  if(r.x<=b.x+b.w&&b.x<=r.x+r.w&&r.y<=b.y+b.h&&b.y<=r.y+r.h&&rw*rh<=r.w*r.h+b.w*b.h){
   r=(struct screen_rect){left,top,rw,rh};
   d->list[i]=d->list[--d->count];i=0;
  }else i++;
 }
 if(d->count==RECT_LIMIT){d->list[0]=(struct screen_rect){0,0,width,height};d->count=1;}
 else d->list[d->count++]=r;
}
static void scene_add(struct compositor *c,struct damage *d,struct wm_rect r){
 add(d,ui_box(r.x,r.y,r.w,r.h,c->zoom),c->scene.width,c->scene.height);
}
static struct wm_rect visible(const struct wm_window *w){
 return w->open&&!w->minimized?w->rect:(struct wm_rect){0};
}
static int differs(struct wm_rect a,struct wm_rect b){
 return a.x!=b.x||a.y!=b.y||a.w!=b.w||a.h!=b.h;
}
int compositor_init(struct compositor *c,struct surface front,unsigned format,uint32_t *back,size_t words){
 if(!c)return 0;
 *c=(struct compositor){0};
 if(!surface_valid(&front)||front.width<WM_WIDTH||front.height<WM_HEIGHT||format>1||
    !back||words<SCENE_PIXELS||((uintptr_t)back|(uintptr_t)front.pixels)%sizeof(uint32_t))return 0;
 uintptr_t a=(uintptr_t)front.pixels,b=(uintptr_t)back;
 size_t bytes=((size_t)(front.height-1)*front.stride+front.width)*sizeof(*back);
 if(a>UINTPTR_MAX-bytes||b>UINTPTR_MAX-SCENE_PIXELS*sizeof(*back)||
    (a<b+SCENE_PIXELS*sizeof(*back)&&b<a+bytes))return 0;
 c->front=front;
 c->scale=front.width>=1280&&front.height>=720?2:1;
 c->factor=1;c->zoom=2*(int)c->scale;
 c->width=(int)(front.width/c->scale);c->height=(int)(front.height/c->scale);
 if(words<(size_t)front.width*front.height){
  c->width=640;c->height=360;
  if(words<SCENE_PIXELS*c->scale*c->scale){c->factor=(int)c->scale;c->zoom=2;}
 }
 unsigned width=ui_px(c->width,c->zoom),height=ui_px(c->height,c->zoom);
 if(words>SIZE_MAX/4||b>UINTPTR_MAX-words*4||(a<b+words*4&&b<a+bytes))return 0;
 c->scene=(struct surface){back,words,width,height,width};
 c->left=((int)front.width-(int)width*c->factor)/2;
 c->top=((int)front.height-(int)height*c->factor)/2;
 c->format=format;c->ready=1;
 return 1;
}
int compositor_due(const struct compositor *c,uint64_t tick){
 return c&&c->ready&&(!c->presented||tick-c->last_tick>=PRESENT_TICKS);
}
static void window_damage(struct compositor *c,struct damage *scene,const struct wm_state *w,unsigned content){
 unsigned bar=c->focus!=w->focus;
 if(c->tip!=w->tip){
  scene_add(c,scene,(struct wm_rect){0,w->height-WM_DOCK-22,w->width,WM_DOCK+22});
  c->tip=w->tip;
 }
 if(c->popup.kind!=w->popup.kind||c->popup.app!=w->popup.app||c->popup.x!=w->popup.x||
    c->popup.y!=w->popup.y||c->popup_row!=w->popup_row){
  if(c->popup.kind)scene_add(c,scene,(struct wm_rect){c->popup.x,c->popup.y,126,WM_MENU_HEIGHT});
  if(w->popup.kind)scene_add(c,scene,(struct wm_rect){w->popup.x,w->popup.y,126,WM_MENU_HEIGHT});
  c->popup=w->popup;c->popup_row=w->popup_row;
 }
 if(c->hover!=w->hover){
  for(unsigned i=0;i<WM_COUNT;i++)if(i+1==c->hover||i+1==w->hover){
   struct wm_rect r=visible(w->windows+i);
   if(r.w)scene_add(c,scene,(struct wm_rect){r.x+(w->opts.val[LIGHT_SIDE]?4:r.w-48),r.y+3,44,16});
  }
  c->hover=w->hover;
 }
 for(unsigned i=0;i<WM_COUNT;i++){
  struct wm_rect old=c->bounds[i],now=visible(&w->windows[i]);
  if(differs(old,now)){
   scene_add(c,scene,old);scene_add(c,scene,now);
  }
  /* Minimized windows keep their task button. */
  unsigned opened=w->windows[i].open;
  if(c->open[i]!=opened||!!old.w!=!!now.w){
   bar=1;
   if(w->windows_tab)scene_add(c,scene,visible(&w->windows[3]));
  }
  if((content&(1u<<i))||(c->focus!=w->focus&&(i==c->focus||i==w->focus)))
   scene_add(c,scene,now);
  if(i==TOOL_PAINT&&(content&PAINT_FRAME)&&now.w){
   scene_add(c,scene,(struct wm_rect){now.x+11,now.y+56,242,122});
   scene_add(c,scene,(struct wm_rect){now.x+13,now.y+184,237,13});
  }
  unsigned before=c->order[i],after=w->order[i];
  if(before!=after){
   scene_add(c,scene,visible(&w->windows[before]));
   scene_add(c,scene,visible(&w->windows[after]));
  }
  c->bounds[i]=now;c->order[i]=after;c->open[i]=opened;
 }
 if(c->focus!=w->focus||c->icon!=w->tools.icon)scene_add(c,scene,(struct wm_rect){0,WM_TOP,70,305});
 if(c->phase!=w->phase)scene_add(c,scene,(struct wm_rect){w->width-151,8,151,64});
 if(c->font_size!=w->tools.font_size){
  scene_add(c,scene,visible(&w->windows[0]));
  scene_add(c,scene,visible(&w->windows[TOOL_SETTINGS]));
 }
 if(c->menu!=w->menu)bar=1;
 if(bar)scene_add(c,scene,(struct wm_rect){0,w->height-WM_DOCK,w->width,WM_DOCK});
 if(c->menu!=w->menu)scene_add(c,scene,(struct wm_rect){0,w->height-WM_DOCK-150,300,150});
}
static void scanout(struct compositor *c,struct screen_rect r,struct pointer_state ptr){
 const int z=c->factor, width=(int)c->scene.width*z,height=(int)c->scene.height*z;
 uint32_t border=c->format?0x07110c:0x0c1107;
 for(int y=r.y;y<r.y+r.h;y++){
  volatile uint32_t *out=c->front.pixels+(size_t)y*c->front.stride;
  int sy=y-c->top,py=y-ptr.y;
  const uint32_t *row=sy>=0&&sy<height?c->scene.pixels+(size_t)(sy/z)*c->scene.stride:0;
  int cursor_row=ptr.visible&&py>=0&&py<13;
  if(row&&!cursor_row&&z==1&&r.x>=c->left&&r.x+r.w<=c->left+width){
   const uint32_t *source=row+(r.x-c->left);
   for(int i=0;i<r.w;i++)out[r.x+i]=source[i];
   continue;
  }
  for(int x=r.x;x<r.x+r.w;x++){
   int sx=x-c->left;
   uint32_t pixel=row&&sx>=0&&sx<width?row[(unsigned)sx>>(z-1)]:border;
   out[x]=cursor_row?surface_cursor_pixel(x-ptr.x,py,pixel,c->format):pixel;
  }
 }
 c->writes+=(unsigned)r.w*(unsigned)r.h;
}
int compositor_layout(struct compositor *c,const struct wm_state *w){
 if(!c||!c->ready||!w)return 0;
 if(w->zoom&&w->zoom!=c->zoom){
  if(!wm_valid(w)||w->zoom<2||w->zoom>6||c->factor!=1)return 0;
  unsigned width=ui_px(w->width,w->zoom),height=ui_px(w->height,w->zoom);
  if(width>c->front.width||height>c->front.height||(size_t)width*height>c->scene.capacity)return 0;
  c->zoom=w->zoom;c->width=w->width;c->height=w->height;
  c->scene.width=c->scene.stride=width;c->scene.height=height;
  c->left=(int)(c->front.width-width)/2;c->top=(int)(c->front.height-height)/2;
 }
 return 1;
}
int compositor_present(struct compositor *c,const struct wm_state *w,const struct live_state *d,
                       struct live_stats stats,uint64_t tick,unsigned windowed,unsigned content){
 if(!c||!c->ready||!d||d->view>=5||(windowed&&!wm_valid(w)))return 0;
 struct pointer_state ptr=windowed?(struct pointer_state){w->mouse_x,w->mouse_y,w->mouse_visible}:
                                    (struct pointer_state){d->mouse_x,d->mouse_y,d->mouse_visible};
 if(ptr.visible&&(ptr.x<0||ptr.y<0||(unsigned)ptr.x>=c->front.width||(unsigned)ptr.y>=c->front.height))return 0;
 if(!ptr.visible)ptr=(struct pointer_state){0};
 struct damage scene={0},output={0};
 int full=!c->presented||c->windowed!=windowed;
 if(windowed){
  if(w->zoom&&w->zoom!=c->zoom){
   if(!compositor_layout(c,w))return 0;
   full=1;
  }
  unsigned net=d->network.locked?2:d->network.active;
  if(c->focus!=w->focus||c->admin!=d->admin||c->network!=net)
   scene_add(c,&scene,(struct wm_rect){0,0,w->width,WM_TOP});
  c->admin=d->admin;c->network=net;
  window_damage(c,&scene,w,content);
  if(c->solid!=w->tools.solid||c->revision!=w->revision)full=1;
  c->revision=w->revision;
  c->icon=w->tools.icon;c->solid=w->tools.solid;c->font_size=w->tools.font_size;c->phase=w->phase;
  if(c->theme!=w->tools.theme)full=1;
  c->theme=w->tools.theme;c->focus=w->focus;c->menu=w->menu;
 }else if(c->view!=d->view||c->theme!=d->theme){c->theme=d->theme;full=1;}
 else if(content&(1u<<d->view))scene_add(c,&scene,(struct wm_rect){10,76,620,242});
 if(full){scene.count=1;scene.list[0]=(struct screen_rect){0,0,(int)c->scene.width,(int)c->scene.height};}
 c->writes=c->paint_pixels=0;
 for(unsigned i=0;i<scene.count;i++){
  struct screen_rect r=scene.list[i];
  if(windowed)wm_paint_region(&c->scene,r,w,d,stats,c->format);
  else live_paint_region(&c->scene,r,d,stats,c->format);
  c->paint_pixels+=(unsigned)r.w*(unsigned)r.h;
  if(!full)add(&output,(struct screen_rect){c->left+r.x*c->factor,c->top+r.y*c->factor,
                     r.w*c->factor,r.h*c->factor},c->front.width,c->front.height);
 }
 if(full)add(&output,(struct screen_rect){0,0,(int)c->front.width,(int)c->front.height},c->front.width,c->front.height);
 else if(c->pointer.x!=ptr.x||c->pointer.y!=ptr.y||c->pointer.visible!=ptr.visible){
  if(c->pointer.visible)add(&output,(struct screen_rect){c->pointer.x,c->pointer.y,8,13},c->front.width,c->front.height);
  if(ptr.visible)add(&output,(struct screen_rect){ptr.x,ptr.y,8,13},c->front.width,c->front.height);
 }
 for(unsigned i=0;i<output.count;i++)scanout(c,output.list[i],ptr);
 c->pointer=ptr;c->presented=1;c->windowed=windowed;c->view=d->view;
 if(output.count||full)c->last_tick=tick;
 return 1;
}

/* The login renderer receives only the public name and a count of
 * masked characters. It never has access to a secret or the shell line. */
static void dimension(char *out,unsigned width,unsigned height){
 unsigned values[2]={width,height};
 for(unsigned i=0;i<2;i++){
  char reverse[10];unsigned n=0,value=values[i];
  do{reverse[n++]=(char)('0'+value%10);value/=10;}while(value);
  while(n)*out++=reverse[--n];
  if(!i)*out++='x';
 }
 *out=0;
}
static struct wm_rect login_box(const struct compositor *c){
 return (struct wm_rect){(c->width-264)/2,(c->height-264)/2,264,264};
}
int compositor_login_mouse(struct compositor *c,const struct login_view *v,int dx,int dy,unsigned buttons){
 struct pointer_state *p=&c->login_pointer;
 if(!p->visible){p->visible=1;p->x=(int)c->front.width/2;p->y=(int)c->front.height/2;}
 int64_t px=(int64_t)p->x+dx,py=(int64_t)p->y+dy;
 p->x=px<0?0:px>=c->front.width?(int)c->front.width-1:(int)px;
 p->y=py<0?0:py>=c->front.height?(int)c->front.height-1:(int)py;
 unsigned click=(buttons&1)&&!(c->login_buttons&1);
 c->login_buttons=buttons;
 if(!click||p->x<c->left||p->y<c->top)return 0;
 struct wm_rect box=login_box(c);
 int x=ui_unit((p->x-c->left)/c->factor,c->zoom)-box.x;
 int y=ui_unit((p->y-c->top)/c->factor,c->zoom)-box.y;
 if(x<22||x>=242)return 0;
 if(y>=199&&y<230)return 13;
 if(y>=105&&y<133&&v->password)return 9;
 if(y>=154&&y<182&&!v->password)return 9;
 return 0;
}
static int same_form(const struct login_view *a,const struct login_view *b){
 if(a->password!=b->password||a->count!=b->count||a->delayed!=b->delayed||a->denied!=b->denied)return 0;
 for(unsigned i=0;i<sizeof a->user;i++)if(a->user[i]!=b->user[i])return 0;
 return 1;
}
void compositor_login(struct compositor *c,const struct login_view *v,int full){
 struct wm_rect box=login_box(c);
 int x=box.x,y=box.y,w=c->width,h=c->height,z=c->zoom;
 struct pointer_state before=c->pointer,after=c->login_pointer;
 struct damage output={0};
 c->writes=c->paint_pixels=0;
 if(full||!same_form(&c->form,v)){
  struct screen_rect r=full?(struct screen_rect){0,0,(int)c->scene.width,(int)c->scene.height}:ui_box(x,y,264,264,z);
  struct surface s;
  if(!surface_crop(&c->scene,&r,&s))return;
  const struct palette *a=ui_palette(c->theme);
  struct painter u={&s,-r.x,-r.y,z,c->format,a,c->solid};
  ui_sky(&u,w,h,0);
  uint32_t fg=ui_ink(a),muted=ui_muted(a);
  if(full){
   ui_icon(&u,16,14,10,a->accent);
   ui_label(&u,40,17,110,"Swamp OS",UI_TITLE,24,fg,0);
   char size[24];dimension(size,c->front.width,c->front.height);
   ui_text(&u,w-119,18,40,"LIVE",a->accent);
   ui_label(&u,w-87,18,78,size,UI_MONO,17,fg,0);
   ui_label(&u,0,h-26,w,"Tab   Switch field       Enter   Continue       Esc   Clear",UI_BODY,17,muted,1);
  }
  ui_fill(&u,x,y,264,264,20,a->edge,190);
  ui_fill(&u,x+1,y+1,262,262,19,a->night,c->solid?256:215);
  ui_grad(&u,x+111,y+14,42,42,21,a->light,a->accent);
  ui_label(&u,x+111,y+26,42,"S",UI_TITLE,36,a->night,1);
  ui_label(&u,x,y+65,264,"Sign in",UI_TITLE,30,fg,1);
  char mask[33];
  unsigned n=v->password&&v->count<=32?v->count:0;
  for(unsigned j=0;j<n;j++)mask[j]='*';
  mask[n]=0;
  for(int row=0;row<2;row++){
   int top=y+105+49*row,focus=(int)v->password==row;
   ui_label(&u,x+24,top-14,214,row?"Password":"User name",UI_BODY,17,focus?a->accent:muted,0);
   ui_fill(&u,x+22,top,220,28,9,focus?a->accent:a->edge,256);
   ui_fill(&u,x+23,top+1,218,26,8,a->panel,256);
   int len=ui_label(&u,x+32,top+9,199,row?mask:v->user,UI_MONO,17,fg,0);
   if(focus)ui_fill(&u,x+33+2*len/z,top+8,1,12,0,a->accent,256);
  }
  ui_grad(&u,x+22,y+199,220,31,15,a->accent,a->light);
  ui_label(&u,x+22,y+209,220,v->password?"Sign in":"Continue",UI_TITLE,19,a->night,1);
  ui_label(&u,x,y+240,264,v->delayed?"Wait 3 seconds":v->denied?"Sign-in failed":"Live session in RAM",
           UI_BODY,17,v->delayed||v->denied?0xffba80:muted,1);
  c->form=*v;c->paint_pixels=(unsigned)r.w*(unsigned)r.h;
  add(&output,full?(struct screen_rect){0,0,(int)c->front.width,(int)c->front.height}:
     (struct screen_rect){c->left+r.x*c->factor,c->top+r.y*c->factor,r.w*c->factor,r.h*c->factor},c->front.width,c->front.height);
 }
 if(!full){
  if(before.visible)add(&output,(struct screen_rect){before.x,before.y,8,13},c->front.width,c->front.height);
  if(after.visible)add(&output,(struct screen_rect){after.x,after.y,8,13},c->front.width,c->front.height);
 }
 for(unsigned i=0;i<output.count;i++)scanout(c,output.list[i],after);
 c->pointer=after;
}
