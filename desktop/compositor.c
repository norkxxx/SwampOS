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
 add(d,(struct screen_rect){r.x,r.y,r.w,r.h},c->scene.width,c->scene.height);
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
 unsigned width=front.width/c->scale,height=front.height/c->scale;
 size_t count=(size_t)width*height;
 if(words<count){width=WM_WIDTH;height=WM_HEIGHT;count=SCENE_PIXELS;}
 if(b>UINTPTR_MAX-count*sizeof(*back)||(a<b+count*sizeof(*back)&&b<a+bytes))return 0;
 c->scene=(struct surface){back,count,width,height,width};
 c->left=(int)(front.width-width*c->scale)/2;c->top=(int)(front.height-height*c->scale)/2;
 c->format=format;c->ready=1;
 return 1;
}
int compositor_due(const struct compositor *c,uint64_t tick){
 return c&&c->ready&&(!c->presented||tick-c->last_tick>=PRESENT_TICKS);
}
static void window_damage(struct compositor *c,struct damage *scene,const struct wm_state *w,unsigned content){
 unsigned bar=c->focus!=w->focus;
 for(unsigned i=0;i<WM_COUNT;i++){
  struct wm_rect old=c->bounds[i],now=visible(&w->windows[i]);
  if(differs(old,now)){
   scene_add(c,scene,old);scene_add(c,scene,now);
  }
  /* Minimized windows keep their task button. */
  unsigned opened=w->windows[i].open;
  if(c->open[i]!=opened)bar=1;
  if((content&(1u<<i))||(c->focus!=w->focus&&(i==c->focus||i==w->focus)))
   scene_add(c,scene,now);
  unsigned before=c->order[i],after=w->order[i];
  if(before!=after){
   scene_add(c,scene,visible(&w->windows[before]));
   scene_add(c,scene,visible(&w->windows[after]));
  }
  c->bounds[i]=now;c->order[i]=after;c->open[i]=opened;
 }
 if(bar)scene_add(c,scene,(struct wm_rect){0,w->height-30,w->width,30});
 if(c->menu!=w->menu)scene_add(c,scene,(struct wm_rect){0,w->height-180,300,150});
}
static void scanout(struct compositor *c,struct screen_rect r,struct pointer_state ptr){
 const int z=(int)c->scale, width=(int)c->scene.width*z,height=(int)c->scene.height*z;
 uint32_t border=c->format?0x07110c:0x0c1107;
 for(int y=r.y;y<r.y+r.h;y++){
  volatile uint32_t *out=c->front.pixels+(size_t)y*c->front.stride;
  int sy=y-c->top,py=y-ptr.y;
  const uint32_t *row=sy>=0&&sy<height?c->scene.pixels+(size_t)(sy/z)*c->scene.stride:0;
  int cursor_row=ptr.visible&&py>=0&&py<13;
  for(int x=r.x;x<r.x+r.w;x++){
   int sx=x-c->left;
   uint32_t pixel=row&&sx>=0&&sx<width?row[(unsigned)sx>>(z-1)]:border;
   out[x]=cursor_row?surface_cursor_pixel(x-ptr.x,py,pixel,c->format):pixel;
  }
 }
 c->writes+=(unsigned)r.w*(unsigned)r.h;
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
  window_damage(c,&scene,w,content);
  if(c->theme!=w->tools.theme)full=1;
  c->theme=w->tools.theme;c->focus=w->focus;c->menu=w->menu;
 }else if(c->view!=d->view)full=1;
 else if(content&(1u<<d->view))scene_add(c,&scene,(struct wm_rect){10,76,620,242});
 if(full){scene.count=1;scene.list[0]=(struct screen_rect){0,0,(int)c->scene.width,(int)c->scene.height};}
 c->writes=c->paint_pixels=0;
 for(unsigned i=0;i<scene.count;i++){
  struct screen_rect r=scene.list[i];
  if(windowed)wm_paint_region(&c->scene,r,w,d,stats,c->format);
  else live_paint_region(&c->scene,r,d,stats,c->format);
  c->paint_pixels+=(unsigned)r.w*(unsigned)r.h;
  if(!full)add(&output,(struct screen_rect){c->left+r.x*(int)c->scale,c->top+r.y*(int)c->scale,
                     r.w*(int)c->scale,r.h*(int)c->scale},c->front.width,c->front.height);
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
static uint32_t login_color(unsigned format,uint32_t rgb){
 return format?rgb:((rgb&255)<<16)|(rgb&0xff00)|((rgb>>16)&255);
}
static void dimension(char *out,unsigned width,unsigned height){
 unsigned values[2]={width,height};
 for(unsigned i=0;i<2;i++){
  char reverse[10];unsigned n=0,value=values[i];
  do{reverse[n++]=(char)('0'+value%10);value/=10;}while(value);
  while(n)*out++=reverse[--n];
  if(!i)*out++='X';
 }
 *out=0;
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
 int x=(p->x-c->left)/(int)c->scale-((int)c->scene.width-476)/2;
 int y=(p->y-c->top)/(int)c->scale-((int)c->scene.height-218)/2;
 if(x<209||x>=453)return 0;
 if(y>=155&&y<184)return 13;
 if(y>=64&&y<91&&v->password)return 9;
 if(y>=115&&y<142&&!v->password)return 9;
 return 0;
}
void compositor_login(struct compositor *c,const struct login_view *v,int full){
 struct surface *s=&c->scene;
 int w=(int)s->width,h=(int)s->height,x=(w-476)/2,y=(h-218)/2;
 #define BOX(a,b,l,m,rgb) surface_rect(s,(a),(b),(l),(m),login_color(c->format,(rgb)))
 #define LABEL(a,b,str,k,rgb) surface_text(s,(a),(b),(str),(k),login_color(c->format,(rgb)))
 if(full){
  BOX(0,0,w,h,0x071510);
  for(int j=12;j<h;j+=16)for(int i=12;i<w;i+=16)BOX(i,j,1,1,0x184232);
  BOX(0,0,w,29,0x0d251d);BOX(0,28,w,1,0x214734);
  LABEL(16,11,"SWAMP MATRIX   /   SWAMP OS",1,0xb0debe);
  char size[24];dimension(size,c->front.width,c->front.height);
  LABEL(w-140,11,"LIVE  /",1,0x65b992);LABEL(w-84,11,size,1,0xccf5dc);
  BOX(x+4,y+5,476,218,0x04100b);BOX(x,y,476,218,0x315e47);
  BOX(x+1,y+1,188,216,0x123325);BOX(x+189,y+1,286,216,0x0b2018);
  LABEL(x+16,y+19,"SWAMP OS",3,0xd1fbe0);
  LABEL(x+17,y+51,"THE SWAMP AWAKENS",1,0x81dca2);
  /* A pixel-art moon and a bank of reeds reflected in the water. */
  for(int j=-20;j<=20;j++)for(int i=-20;i<=20;i++)
   if(i*i+j*j<=400)BOX(x+109+i,y+105+j,1,1,0xaeed9b);
  for(int i=0;i<11;i++){
   int u=x+6+((i*47)%172),t=10+(i*19)%47;
   BOX(u,y+146-t,2,t,0x071c14);BOX(u-1,y+140-t,4,10,0x37855c);
  }
  BOX(x+1,y+145,188,36,0x0b291e);
  for(int i=0;i<6;i++)BOX(x+93+(i*7)%21,y+147+i*5,33-i*4,2,i<3?0x69bd85:0x32654a);
  LABEL(x+16,y+194,"LIVE   /   RAM SESSION",1,0x9bd6a7);
  LABEL(x+209,y+20,"SIGN IN",2,0xd1fbe0);
  LABEL(x+209,y+51,"USER",1,0x93c6a9);
  LABEL(x+209,y+102,"PASSWORD",1,0x93c6a9);
  LABEL(x,y+237,"ENTER  CONTINUE      TAB  FIELD      ESC  RESET",1,0x84b29b);
 }
 for(int row=0;row<2;row++){
  int top=y+64+row*51,focus=(int)v->password==row;
  BOX(x+209,top,244,27,focus?0x78edaa:0x315e47);
  BOX(x+210,top+1,242,25,0x071610);
  char mask[33]={0};
  if(row&&focus)for(unsigned i=0;i<v->count&&i<32;i++)mask[i]='*';
  LABEL(x+218,top+9,row?mask:v->user,1,0xe3f5e8);
  if(focus)BOX(x+218+(int)v->count*6,top+8,1,11,0x99f4b4);
 }
 BOX(x+209,y+155,244,29,0x8febaf);
 LABEL(x+222,y+166,v->password?"SIGN IN  >":"CONTINUE  >",1,0x0c2b1d);
 BOX(x+208,y+190,252,16,0x0b2018);
 LABEL(x+209,y+195,v->delayed?"WAIT 3 SECONDS":v->denied?"AUTHENTICATION DENIED":"LOCAL SESSION",1,
       v->delayed||v->denied?0xffba80:0x8bb49c);
 #undef BOX
 #undef LABEL
 struct screen_rect r=full?(struct screen_rect){0,0,(int)c->front.width,(int)c->front.height}:
  (struct screen_rect){c->left+(x+208)*(int)c->scale,c->top+(y+64)*(int)c->scale,252*(int)c->scale,142*(int)c->scale};
 struct pointer_state before=c->pointer,after=c->login_pointer;
 if(!full&&before.visible)scanout(c,(struct screen_rect){before.x,before.y,minimum(8,(int)c->front.width-before.x),
                                              minimum(13,(int)c->front.height-before.y)},after);
 scanout(c,r,after);
 if(!full&&after.visible)scanout(c,(struct screen_rect){after.x,after.y,minimum(8,(int)c->front.width-after.x),
                                              minimum(13,(int)c->front.height-after.y)},after);
 c->pointer=after;
}
