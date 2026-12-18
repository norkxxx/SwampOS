#pragma once
#include "surface.h"
#define UI_THEMES 7u
struct palette {
 const char *name;
 uint32_t night,panel,edge,start,end,accent,light;
};
/* z is measured in quarter steps of the 100% layout. One logical unit
 * spans two framebuffer pixels at 100%. Map edges, never round widths. */
static inline int ui_px(int pos,int z){return pos*z/2;}
static inline int ui_unit(int pos,int z){return (2*pos+1)/z;}
static inline struct screen_rect ui_box(int x,int y,int w,int h,int z){
 return (struct screen_rect){ui_px(x,z),ui_px(y,z),ui_px(x+w,z)-ui_px(x,z),ui_px(y+h,z)-ui_px(y,z)};
}
struct painter {
 struct surface *s;
 int ox,oy,z;
 unsigned f;
 const struct palette *p;
 unsigned solid;
};
enum typeface { UI_BODY, UI_TITLE, UI_MONO };
const struct palette *ui_palette(unsigned);
uint32_t ui_format(uint32_t,unsigned);
uint32_t ui_mix(uint32_t,uint32_t,unsigned);
void ui_fill(struct painter*,int,int,int,int,int,uint32_t,unsigned);
void ui_grad(struct painter*,int,int,int,int,int,uint32_t,uint32_t);
void ui_stroke(struct painter*,int,int,int,int,uint32_t,unsigned);
int ui_label(struct painter*,int,int,int,const char*,unsigned,int,uint32_t,int);
void ui_icon(struct painter*,int,int,unsigned,uint32_t);
void ui_symbol(struct painter*,int,int,int,unsigned,uint32_t);
void ui_sky_cache(uint32_t *,size_t);
void ui_sky(struct painter*,int,int,unsigned);
static inline uint32_t ui_ink(const struct palette *p){return ui_mix(0xffffff,p->light,31);}
static inline uint32_t ui_muted(const struct palette *p){return ui_mix(p->night,ui_ink(p),176);}
static inline void ui_text(struct painter*p,int x,int y,int w,const char*s,uint32_t c){
 ui_label(p,x,y,w,s,UI_BODY,17,c,0);
}
