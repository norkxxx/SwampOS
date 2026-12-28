#pragma once
#include "window.h"

#define SCENE_PIXELS (WM_WIDTH * WM_HEIGHT)
/* The asynchronous clients update only the canvas and its status line.
 * Input, movement and frame controls still invalidate the whole window. */
#define PAINT_FRAME (1u<<WM_COUNT)
#define GUI_TICKS 5u
static inline unsigned gui_quanta(uint64_t now,uint64_t *last){
 uint64_t elapsed=now-*last,steps=elapsed/GUI_TICKS;
 *last=now-elapsed%GUI_TICKS;
 return steps>3?3:(unsigned)steps;
}
#define PRESENT_TICKS 2u  /* The PIT runs at 100 Hz. */

struct pointer_state { int x,y; unsigned visible; };
struct compositor {
 struct surface front, scene;
 unsigned format, scale, ready, presented, windowed, focus, menu, theme, view;
 int left,top,width,height,zoom,factor;
 struct wm_popup popup;
 unsigned revision,tip,popup_row;
 unsigned solid,phase,font_size,icon,hover,admin,network;
 struct login_view form;
 struct pointer_state pointer,login_pointer;
 unsigned login_buttons;
 struct wm_rect bounds[WM_COUNT]; /* Empty for a hidden window. */
 unsigned order[WM_COUNT],open[WM_COUNT];
 uint64_t last_tick, writes, paint_pixels;
};

int compositor_init(struct compositor *,struct surface front,unsigned format,uint32_t *back,size_t words);
int compositor_layout(struct compositor *,const struct wm_state *);
int compositor_due(const struct compositor *,uint64_t tick);
/* Call after input dispatch. Each content bit identifies a changed client. */
int compositor_present(struct compositor *,const struct wm_state *,const struct live_state *,
                       struct live_stats,uint64_t tick,unsigned windowed,unsigned content);
int compositor_login_mouse(struct compositor *,const struct login_view *,int,int,unsigned);
void compositor_login(struct compositor *,const struct login_view *,int);
