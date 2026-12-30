#pragma once
#include "../kernel/live.h"
#include "../applications/system/tools.h"
#include "../kernel/jobs.h"
#include "../kernel/packages.h"
#include "../kernel/depot.h"
#define APP_ACTION 1600
#define APP_OPEN 1610
#define APP_BACK 1611
#define APP_CANCEL 1612
#define APP_ACCEPT 1613
#define APP_ROW 1620
#include "../applications/system/calculator.h"
#include "../applications/system/editor.h"
#include "../applications/system/art.h"
#include "../applications/system/files.h"
#define WM_COUNT 10
#define WM_NONE WM_COUNT
#define WM_WIDTH 640
#define WM_HEIGHT 360
#define JOB_SAMPLES 25
#define WM_MENU_LIMIT 13
#define WM_MENU_HEIGHT (24+19*WM_MENU_LIMIT)
#define WM_TOP 16
#define WM_DOCK 22
#define WM_WORK (WM_HEIGHT-WM_DOCK)
#define PREF_SAVE 18
#define PREF_LOAD 19
enum pref_id {
 DOCK_SIZE,DOCK_GAP,DOCK_ALIGN,DOCK_DOTS,DOCK_HINTS,DOCK_TOGGLE,
 LIGHT_SIDE,LIGHT_SIZE,WIN_RADIUS,WIN_OPACITY,WIN_TAGS,WIN_SNAP,
 SHOW_LINK,SHOW_USER,SHOW_TITLE,SHOW_DESKTOP,SHOW_LABELS,SHOW_LAUNCHER,
 ED_NUMBERS,ED_AUTO_INDENT,ED_TAB_INSERT,DEFAULT_ART,DEFAULT_GRID,FILE_SINGLE_CLICK,
 PREF_COUNT
};
struct desktop_options {
 unsigned char val[PREF_COUNT];
 unsigned char pins[WM_COUNT],count;
};
struct wm_popup {unsigned app,kind;int x,y;};

struct wm_rect { int x,y,w,h; };
struct wm_window {struct wm_rect rect,restore; unsigned open,minimized,maximized;};
struct wm_state {
 int width,height;
 struct desktop_options opts;
 struct wm_popup popup;
 unsigned popup_row,revision,tip,settings_page,pref_status,net_cursor;
 struct peer_editor peer;
 unsigned phase,sliding,hover,brush,selecting;
 int zoom,limit,screen_w,screen_h;
 struct wm_window windows[WM_COUNT];
 unsigned order[WM_COUNT],focus,menu,buttons,drag,resize;
 int mouse_x,mouse_y,anchor_x,anchor_y;
 struct wm_rect origin;
 unsigned mouse_visible,dirty,action,note_status;
 unsigned help,windows_tab,job_count,job_status;
 uint64_t target,confirm,job_selected,sample_tick;
 unsigned details,job_filter,job_sort,job_reverse,sample_count,sample_steps,samples[JOB_SAMPLES];
 struct job_info jobs[JOB_LIMIT];
 unsigned apps,app_row,app_confirm,app_revision,app_granted[CATALOG_COUNT];
 const char *app_version[CATALOG_COUNT],*app_note;
 int app_result;
 unsigned inspecting,export_status,staging,stage_result,stage_len,stage_confirm;
 char stage_dir[RAMFS_COMPONENT+1];
 const char *stage_note;
 struct package pkg;
 struct calc_model calc;
 struct editor editor;
 struct art art;
 struct file_browser browser;
 uint64_t pointer_tick,last_file_tick;
 unsigned last_file;
 struct tools_state tools;
};
int wm_preferences(struct wm_state*,struct ramfs*,int);
void wm_job_update(struct wm_state *,uint64_t);
void wm_display(struct wm_state*,int,int);
int wm_zoom(struct wm_state*,int);
void wm_layout(struct wm_state*,int,int);
void wm_init(struct wm_state*);
void wm_open(struct wm_state*,unsigned);
void wm_close(struct wm_state*,unsigned);
void wm_minimize(struct wm_state*,unsigned);
void wm_maximize(struct wm_state*,unsigned);
int wm_key(struct wm_state*,struct live_state*,int);
void wm_mouse(struct wm_state*,struct live_state*,unsigned,unsigned,int,int,unsigned);
int wm_valid(const struct wm_state*);
int wm_render(struct surface*,const struct wm_state*,const struct live_state*,struct live_stats,unsigned);
int wm_paint_region(struct surface *,struct screen_rect,const struct wm_state *,const struct live_state *,struct live_stats,unsigned);
