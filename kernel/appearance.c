#include "../gui/appearance.h"

/* Palette order and channels match Aegis Theme.all, then the original desktops. */
static const struct palette themes[UI_THEMES]={
 {"Северное сияние",0x0a1718,0x193936,0x397368,0x18564f,0x385531,0xb5fb92,0x66e5db},
 {"Ультрафиолет",0x151022,0x322445,0x6a5087,0x60338c,0x343b80,0xe6bcff,0xa4c7ff},
 {"Тихий океан",0x0b1528,0x17334b,0x386784,0x234e94,0x12646b,0x96eaff,0x98f1cf},
 {"Медный закат",0x200f19,0x412737,0x775364,0x723452,0x84472c,0xffcea4,0xff96b3},
 {"Swamp",0x102218,0x244632,0x467c53,0x345f43,0x244632,0x9bd6a7,0xbce8c8},
 {"Matrix",0x071b0b,0x123221,0x26883c,0x0c4524,0x193e2a,0x74ff98,0xb1fbae},
 {"Slate",0x16232c,0x243945,0x4a6178,0x395875,0x304350,0xafdbff,0xc0e4ee}
};
const struct palette *ui_palette(unsigned i){return themes+(i<UI_THEMES?i:0);}
uint32_t ui_format(uint32_t c,unsigned f){return f?c:((c&255)<<16)|(c&0xff00)|((c>>16)&255);}
uint32_t ui_mix(uint32_t a,uint32_t b,unsigned k){
 if(k>=256)return b;
 unsigned n=256-k;
 return ((((a&0xff00ff)*n+(b&0xff00ff)*k)>>8)&0xff00ff)|
        ((((a&0xff00)*n+(b&0xff00)*k)>>8)&0xff00);
}
static int min(int a,int b){return a<b?a:b;}
static int max(int a,int b){return a>b?a:b;}
static void pixel(struct painter*u,int x,int y,uint32_t rgb,unsigned alpha){
 if(!alpha||(unsigned)x>=u->s->width||(unsigned)y>=u->s->height)return;
 uint32_t *p=u->s->pixels+(size_t)y*u->s->stride+x;
 *p=ui_mix(*p,rgb,alpha);
}
/* All coverage calculations use integer pixel centers. Clip first so
 * incremental redraw is identical to cropping a full frame. */
static void tile(struct painter*u,int x,int y,int w,int h,int radius,uint32_t a,uint32_t b,unsigned opacity){
 if(w<=0||h<=0||!opacity)return;
 int z=u->z;
 struct screen_rect box=ui_box(x,y,w,h,z);
 x=box.x+u->ox;y=box.y+u->oy;w=box.w;h=box.h;
 int l=max(x,0),r=min(x+w,(int)u->s->width),t=max(y,0),bottom=min(y+h,(int)u->s->height);
 if(l>=r||t>=bottom)return;
 int rad=min(ui_px(radius,z),min(w,h)/2);
 a=ui_format(a,u->f);b=ui_format(b,u->f);
 for(int j=t;j<bottom;j++){
  uint32_t *row=u->s->pixels+(size_t)j*u->s->stride;
  int dy=max(0,rad-1-min(j-y,y+h-1-j));
  /* The flat rows of a panel dominate redraws of stacked windows. */
  if(!dy&&a==b){
   if(opacity==256){
    for(int i=l;i<r;i++)row[i]=a;
   }else{
    unsigned n=256-opacity,rb=(a&0xff00ff)*opacity,g=(a&0xff00)*opacity;
    for(int i=l;i<r;i++){
     uint32_t v=row[i];
     row[i]=((((v&0xff00ff)*n+rb)>>8)&0xff00ff)|((((v&0xff00)*n+g)>>8)&0xff00);
    }
   }
   continue;
  }
  for(int i=l;i<r;i++){
   unsigned alpha=opacity;
   if(dy){
    int dx=max(0,rad-1-min(i-x,x+w-1-i));
    if(dx){
     int q=rad*rad-dx*dx-dy*dy;
     if(q<=0)continue;
     if(q<2*rad)alpha=alpha*(unsigned)q/(unsigned)(2*rad);
    }
   }
   uint32_t color=a==b?a:ui_mix(a,b,(unsigned)(((i-x)*128)/w+((j-y)*128)/h));
   row[i]=alpha==256?color:ui_mix(row[i],color,alpha);
  }
 }
}
void ui_fill(struct painter*u,int x,int y,int w,int h,int r,uint32_t c,unsigned a){
 tile(u,x,y,w,h,r,c,c,a);
}
void ui_grad(struct painter*u,int x,int y,int w,int h,int r,uint32_t a,uint32_t b){
 tile(u,x,y,w,h,r,a,b,256);
}
void ui_stroke(struct painter*u,int x,int y,int endx,int endy,uint32_t c,unsigned alpha){
 int z=(u->z+1)/2,dx=ui_px(endx,u->z)-ui_px(x,u->z),dy=ui_px(endy,u->z)-ui_px(y,u->z);
 x=ui_px(x,u->z)+u->ox;y=ui_px(y,u->z)+u->oy;
 int count=max(max(dx,-dx),max(dy,-dy));if(!count)count=1;
 c=ui_format(c,u->f);
 for(int i=0;i<=count;i++){
  int xx=x*256+dx*(256*i)/count,yy=y*256+dy*(256*i)/count;
  unsigned fx=xx&255,fy=yy&255;
  for(int b=0;b<=z;b++)for(int a=0;a<=z;a++){
   unsigned ax=a==0?256-fx:a==z?fx:256,ay=b==0?256-fy:b==z?fy:256;
   pixel(u,(xx>>8)+a,(yy>>8)+b,c,(alpha*ax*ay)>>16);
  }
 }
}
struct glyph {uint16_t offset;int8_t left,top;uint8_t width,height,advance;};
#include "../gui/ui_font.inc"
static unsigned next_glyph(const unsigned char **p){
 unsigned a=*(*p)++;
 if(a>=32&&a<=126)return a-32;
 if((a==0xd0||a==0xd1)&&(**p&0xc0)==0x80){
  unsigned code=((a&31)<<6)|(*(*p)++&63);
  if(code>=0x410&&code<=0x44f)return code-0x410+95;
  if(code==0x401||code==0x451)return 159+(code==0x451);
 }
 return '?'-32;
}
static unsigned coverage(const struct glyph*g,int x,int y){
 if((unsigned)x>=g->width||(unsigned)y>=g->height)return 0;
 unsigned index=(unsigned)y*g->width+(unsigned)x;
 return (ink[g->offset+index/2]>>((index&1)*4))&15;
}
/* px is the nominal type size on a 2x display. Downsample the same
 * four-bit atlas for 1x modes, including Cyrillic and lowercase text. */
int ui_label(struct painter*u,int x,int y,int w,const char*t,unsigned face,int px,uint32_t rgb,int center){
 if(!t||w<=0||face>UI_MONO||px<10||px>40)return 0;
 int z=u->z,den=face==UI_TITLE?48:34,num=(px*z+1)/2;
 int x0=u->ox+ui_px(x,z),y0=u->oy+ui_px(y,z),limit=u->ox+ui_px(x+w,z);
 if(y0>=(int)u->s->height||y0+num<0||limit<=0||x0>=(int)u->s->width)return 0;
 const struct glyph *base=glyphs+161*face;
 const unsigned char *src=(const unsigned char*)t;
 int span=0,n=0;
 uint8_t ids[128];
 while(*src&&n<128){
  unsigned id=next_glyph(&src);
  int adv=face==UI_MONO?max(1,(num*3+5)/10):(base[id].advance*num+den/2)/den;
  if(span+adv>limit-x0)break;
  ids[n++]=(uint8_t)id;span+=adv;
 }
 if(center)x0+=(limit-x0-span)/2;
 int cursor=x0,baseline=y0+(num*4+5)/10;
 uint32_t c=ui_format(rgb,u->f);
 for(int k=0;k<n;k++){
  const struct glyph *g=base+ids[k];
  int x1=cursor+(g->left*num+den/2)/den,y1=baseline-((-g->top)*num+den/2)/den;
  int gw=(g->width*num+den-1)/den,gh=(g->height*num+den-1)/den;
  for(int j=0;j<gh;j++)for(int i=0;i<gw&&x1+i<limit;i++){
   unsigned v;
   if(num==den)v=coverage(g,i,j);
   else{
    /* Bilinear sampling at pixel centers preserves thin strokes at fractional zoom. */
    int fx=((2*i+1)*den*128)/num-128,fy=((2*j+1)*den*128)/num-128;
    int x0=fx>>8,y0=fy>>8;
    unsigned ax=fx&255,ay=fy&255;
    unsigned top=coverage(g,x0,y0)*(256-ax)+coverage(g,x0+1,y0)*ax;
    unsigned bottom=coverage(g,x0,y0+1)*(256-ax)+coverage(g,x0+1,y0+1)*ax;
    v=(top*(256-ay)+bottom*ay+32768)>>16;
   }
   if(v)pixel(u,x1+i,y1+j,c,v==15?256:v*17);
  }
  cursor+=face==UI_MONO?max(1,(num*3+5)/10):(g->advance*num+den/2)/den;
 }
 return span;
}

void ui_icon(struct painter*u,int x,int y,unsigned id,uint32_t color){
 ui_symbol(u,x,y,16,id,color);
}
void ui_symbol(struct painter*u,int x,int y,int side,unsigned id,uint32_t color){
 #define P(i) (((i)*side+8)/16)
 #define L(a,b,c,d) ui_stroke(u,x+P(a),y+P(b),x+P(c),y+P(d),color,256)
 #define B(a,b,w,h) ui_fill(u,x+P(a),y+P(b),P((a)+(w))-P(a),P((b)+(h))-P(b),1,color,256)
 switch(id){
 case 0:L(2,3,7,8);L(7,8,2,13);L(8,13,14,13);break;
 case 1:B(2,2,12,2);L(2,7,13,7);L(2,10,13,10);L(2,13,9,13);break;
 case 2:L(1,4,7,4);L(4,1,4,7);L(10,4,15,4);L(2,10,6,14);L(6,10,2,14);L(10,11,15,11);L(10,14,15,14);break;
 case 3:L(0,9,4,9);L(4,9,6,2);L(6,2,9,14);L(9,14,11,7);L(11,7,15,7);break;
 case 4:L(1,3,6,3);L(6,3,8,5);L(8,5,14,5);L(14,5,14,13);L(1,13,14,13);L(1,3,1,13);L(1,7,14,7);break;
 case 5:for(int i=2;i<=12;i+=5){B(2,i,12,3);}break;
 case 6:L(5,2,3,14);L(12,2,10,14);L(1,6,14,6);L(1,10,14,10);break;
 case 7:L(3,10,11,2);L(11,2,14,5);L(14,5,6,13);L(3,10,2,14);L(2,14,6,13);break;
 case 8:for(int i=3;i<15;i+=5){L(1,i,14,i);B(i==8?9:4,i-1,3,3);}break;
 case 9:L(1,4,8,1);L(8,1,14,4);L(14,4,13,10);L(13,10,8,15);L(8,15,3,10);L(3,10,1,4);L(5,7,7,9);L(7,9,10,6);break;
 case 10:L(4,2,4,8);L(4,6,1,3);L(9,4,9,9);L(9,7,12,4);L(1,10,5,9);L(5,9,10,11);L(10,11,15,9);L(1,14,5,13);L(5,13,10,15);L(10,15,15,13);break;
 case 11:B(3,7,10,7);L(5,7,5,4);L(5,4,8,2);L(8,2,11,4);L(11,4,11,7);break;
 case 12:L(3,8,6,11);L(6,11,13,4);break;
 }
 #undef L
 #undef B
 #undef P
}

static struct {uint32_t *pixels;size_t count;int width,height,z;unsigned format;const struct palette *p;} cache;
void ui_sky_cache(uint32_t *pixels,size_t count){cache.pixels=pixels;cache.count=count;cache.p=0;}
static void sky_base(struct painter *u,int width,int height){
 const struct palette*p=u->p;
 int w=ui_px(width,u->z),h=ui_px(height,u->z);
 uint32_t a=ui_format(p->night,u->f),b=ui_format(p->start,u->f),d=ui_format(p->end,u->f);
 for(int y=0;y<(int)u->s->height;y++){
  int dy=((y-u->oy)*512/h)-53,ly=dy-305;
  uint32_t *row=u->s->pixels+(size_t)y*u->s->stride;
  for(int x=0;x<(int)u->s->width;x++){
   int dx=((x-u->ox)*512/w)-453,lx=dx+427;
   unsigned t=(unsigned)max(0,225-(dx*dx+dy*dy)/768);
   unsigned s=(unsigned)max(0,171-(lx*lx+ly*ly)/544);
   row[x]=ui_mix(ui_mix(a,b,t*t/240),d,s*s/194);
  }
 }
 /* Stable positions in logical space keep clipped rendering deterministic. */
 unsigned seed=2709;
 int sx[56],sy[56];
 for(int i=0;i<56;i++){
  seed=1664525u*seed+1013904223u;sx[i]=(int)((seed>>12)%(unsigned)width);
  seed=1664525u*seed+1013904223u;sy[i]=(int)((seed>>12)%(unsigned)height);
  for(int j=0;j<i;j++){
   int dx=sx[i]-sx[j],dy=sy[i]-sy[j];
   if(dx*dx+dy*dy<5700)ui_stroke(u,sx[i],sy[i],sx[j],sy[j],p->light,14);
  }
  int size=i%5?1:2;
  ui_fill(u,sx[i],sy[i],size,size,1,p->light,102);
 }
}
void ui_sky(struct painter*u,int width,int height,unsigned phase){
 int w=ui_px(width,u->z),h=ui_px(height,u->z);
 if(cache.pixels&&cache.count>=(size_t)w*h&&u->ox<=0&&u->oy<=0&&
    (int)u->s->width-u->ox<=w&&(int)u->s->height-u->oy<=h){
  if(cache.z!=u->z||cache.p!=u->p||cache.format!=u->f||cache.width!=w||cache.height!=h){
   struct surface all={cache.pixels,cache.count,(unsigned)w,(unsigned)h,(unsigned)w};
   struct painter bg={&all,0,0,u->z,u->f,u->p,0};
   sky_base(&bg,width,height);
   cache.z=u->z;cache.width=w;cache.height=h;cache.p=u->p;cache.format=u->f;
  }
  for(unsigned j=0;j<u->s->height;j++){
   const uint32_t *src=cache.pixels+(size_t)((int)j-u->oy)*w-u->ox;
   uint32_t *dst=u->s->pixels+(size_t)j*u->s->stride;
   for(unsigned i=0;i<u->s->width;i++)dst[i]=src[i];
  }
 }else sky_base(u,width,height);
 if(phase){
  int x=width-151,y=9;
  for(unsigned i=0;i<7;i++){
   unsigned step=(phase+23*i)%120;
   int t=(int)(step>60?120-step:step);
   int cx=x+8+(int)i*20,cy=y+8+(int)(i*67%29)+t/4;
   if(i){
    unsigned prev=(phase+23*(i-1))%120;
    ui_stroke(u,cx-20,y+8+(int)((i-1)*67%29)+(int)(prev>60?120-prev:prev)/4,cx,cy,u->p->light,52);
   }
   ui_fill(u,cx,cy,2,2,1,u->p->light,140);
  }
 }
}
