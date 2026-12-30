#include "window.h"
#include "../gui/appearance.h"
static const char *names[WM_COUNT]={"Terminal","Notepad++","Calculator","Monitor","Files","RAM files","Hex view","Paint","Settings","Guard"};
static int clamp(int64_t v,int lo,int hi){return v<lo?lo:v>hi?hi:(int)v;}
static int hit(struct wm_rect r,int x,int y){return x>=r.x&&y>=r.y&&x<r.x+r.w&&y<r.y+r.h;}
static int shown(const struct wm_window*w){return w->open&&!w->minimized;}
enum { COPY_CALC=950,PASTE_CALC,OPEN_APP=256, HIDE_APP=270, CLOSE_APP=285, PICK_FILE=300,
       PAUSE_ROW=400, END_ROW=410, HELP=420, SMALLER, LARGER, NOTE_SAVE,
       NOTE_LOAD, STAGE_SHOW, STAGE_RUN, STAGE_CANCEL, STAGE_FILES, STAGE_REVERT, CLEAR_CALC, SHOW_JOBS, SHOW_WINDOWS, RUN_DEMO, RUN_WAVE };
static void panel_command(struct wm_state *,struct live_state *,int);
#include "jobs.inc"
#include "dock.inc"
static void refocus(struct wm_state*s){s->focus=WM_NONE;for(unsigned i=WM_COUNT;i;i--)if(shown(&s->windows[s->order[i-1]])){s->focus=s->order[i-1];break;}}
static void raise(struct wm_state*s,unsigned id){unsigned i=0;while(i<WM_COUNT&&s->order[i]!=id)i++;if(i==WM_COUNT)return;for(;i+1<WM_COUNT;i++)s->order[i]=s->order[i+1];s->order[WM_COUNT-1]=id;s->focus=id;art_end(&s->art);s->sliding=s->brush=s->selecting=0;if(id!=3)s->confirm=0;s->dirty=1;}
void wm_open(struct wm_state*s,unsigned id){if(id>=WM_COUNT)return;s->windows[id].open=1;s->windows[id].minimized=0;s->menu=s->tip=s->popup.kind=s->popup_row=0;raise(s,id);}
void wm_close(struct wm_state*s,unsigned id){if(id>=WM_COUNT)return;s->windows[id].open=0;if(id==TOOL_SETTINGS)s->peer=(struct peer_editor){0};if(id==4)s->apps=s->app_confirm=0;s->windows[id].minimized=0;if(id==3)s->confirm=0;if(id==TOOL_RAM)s->tools.browsing=s->browser.edit=s->browser.confirm=s->last_file=s->inspecting=s->staging=s->stage_confirm=0;if(id==TOOL_GUARD)s->tools.guard=(struct guard_editor){0};if(s->focus==id)refocus(s);s->drag=s->resize=WM_NONE;art_end(&s->art);s->sliding=s->brush=s->selecting=0;s->dirty=1;}
void wm_minimize(struct wm_state*s,unsigned id){if(id>=WM_COUNT||!s->windows[id].open)return;s->windows[id].minimized=1;if(s->focus==id)refocus(s);s->drag=s->resize=WM_NONE;art_end(&s->art);s->sliding=s->brush=s->selecting=0;s->dirty=1;}
void wm_maximize(struct wm_state*s,unsigned id){if(id>=WM_COUNT||!shown(&s->windows[id]))return;struct wm_window*w=&s->windows[id];if(w->maximized){w->rect=w->restore;w->maximized=0;}else{w->restore=w->rect;w->rect=(struct wm_rect){0,WM_TOP,s->width,s->height-WM_DOCK-WM_TOP};w->maximized=1;}s->drag=s->resize=WM_NONE;art_end(&s->art);s->sliding=s->brush=s->selecting=0;s->dirty=1;}
static void fit(struct wm_rect *r,int dx,int dy,int width,int height){
 r->w=clamp(r->w,160,width);r->h=clamp(r->h,100,height-WM_DOCK-WM_TOP);
 r->x=clamp(r->x+dx,0,width-r->w);r->y=clamp(r->y+dy,WM_TOP,height-WM_DOCK-r->h);
}
void wm_layout(struct wm_state*s,int width,int height){
 if(width<640||height<360||width>4096||height>4096)return;
 int dx=width/2-s->width/2,dy=height/2-s->height/2;
 s->width=width;s->height=height;
 for(unsigned i=0;i<WM_COUNT;i++){
  struct wm_window *w=s->windows+i;
  if(w->maximized){
   fit(&w->restore,dx,dy,width,height);
   w->rect=(struct wm_rect){0,WM_TOP,width,height-WM_DOCK-WM_TOP};
  }else fit(&w->rect,dx,dy,width,height);
 }
 s->drag=s->resize=WM_NONE;art_end(&s->art);s->sliding=s->brush=s->selecting=0;s->dirty=1;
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
void wm_init(struct wm_state*s){for(size_t i=0;i<sizeof *s;i++)((unsigned char*)s)[i]=0;s->width=640;s->height=360;for(unsigned i=0;i<WM_COUNT;i++){s->order[i]=i;s->windows[i].rect=(struct wm_rect){76+(int)(i%5)*22,22+(int)(i%5)*14,448,242};}s->windows[0].rect=(struct wm_rect){89,35,508,254};s->windows[TOOL_SETTINGS].rect=(struct wm_rect){96,30,462,276};s->drag=s->resize=s->focus=WM_NONE;tools_init(&s->tools);editor_init(&s->editor);art_init(&s->art);defaults(s);wm_open(s,0);}
int wm_valid(const struct wm_state*s){if(!s||s->width<640||s->height<360||s->width>4096||s->height>4096||s->focus>WM_NONE||s->drag>WM_NONE||s->resize>WM_NONE)return 0;unsigned seen=0;for(unsigned i=0;i<WM_COUNT;i++){unsigned id=s->order[i];if(id>=WM_COUNT||(seen&(1u<<id)))return 0;seen|=1u<<id;struct wm_rect r=s->windows[i].rect;if(r.x<0||r.y<0||r.w<160||r.h<100||r.x>s->width-r.w||r.y>s->height-WM_DOCK-r.h)return 0;}return s->focus==WM_NONE||shown(&s->windows[s->focus]);}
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
static int art_pointer(struct wm_state *,int,int,int);
static int editor_click(struct wm_state *,struct live_state *,int,int,int);
static void edit_command(struct wm_state *w,struct live_state *d,int k){
 w->action=editor_input(&w->editor,k);
 editor_mirror(&w->editor,d->note,&d->note_len);
 w->dirty=1;
}
static int network_key(struct wm_state *,const struct live_state *,int);
int wm_key(struct wm_state*s,struct live_state*d,int k){
 if(s->popup.kind){
  if(k==27){s->popup.kind=s->popup_row=0;s->dirty=1;return 1;}
  unsigned n=menu_choices(s).n;
  if(k=='j'||k=='k'||k==KEY_UP||k==KEY_DOWN){s->popup_row=(k=='j'||k==KEY_DOWN)?s->popup_row%n+1:s->popup_row<=1?n:s->popup_row-1;return 1;}
  if(k==10||k==13){context_select(s,d,s->popup_row);return 1;}
  s->popup.kind=s->popup_row=0;
 }
 if(s->focus==TOOL_SETTINGS&&network_key(s,d,k))return 1;
 if(s->focus==4&&k!=9){
  if(!s->apps&&k=='a'){panel_command(s,d,APP_OPEN);return 1;}
  if(s->apps){
   unsigned i=s->app_row;
   if(k==27){panel_command(s,d,s->app_confirm?APP_CANCEL:APP_BACK);return 1;}
   if(k=='j'||k==KEY_DOWN)panel_command(s,d,APP_ROW+(i+1)%CATALOG_COUNT);
   if(k=='k'||k==KEY_UP)panel_command(s,d,APP_ROW+(i+CATALOG_COUNT-1)%CATALOG_COUNT);
   if(k=='v')panel_command(s,d,APP_ACTION+CA_VERIFY);
   if(k=='i')panel_command(s,d,APP_ACTION+CA_ADD);
   if(k=='u')panel_command(s,d,APP_ACTION+CA_UPDATE);
   if(k=='r')panel_command(s,d,APP_ACTION+CA_RUN);
   if(k=='g')panel_command(s,d,APP_ACTION+(s->app_granted[i]?CA_REVOKE:CA_GRANT));
   if(k=='d')panel_command(s,d,APP_ACTION+CA_REMOVE);
   if(k=='b')panel_command(s,d,APP_ACTION+CA_ROLLBACK);
   if(k==13||k==10)panel_command(s,d,s->app_confirm?APP_ACCEPT:APP_ACTION+CA_VERIFY);
   return 1;
  }
 }
 if(s->focus==TOOL_RAM&&s->browser.edit&&k!=9){
  s->action=files_key(&s->browser,k);return 1;
 }
 if(s->focus==TOOL_RAM&&s->tools.browsing&&k!=9){
  struct tools_state *t=&s->tools;
  if(k==27)t->browsing=0;
  if((k==KEY_UP||k=='k')&&t->directory)t->directory--;
  if((k==KEY_DOWN||k=='j')&&t->directory+1<t->dir_count)t->directory++;
  if((k==10||k==13)&&t->dir_count)panel_command(s,d,DIR_OPEN+t->directory);
  return 1;
 }
 if(s->focus==TOOL_RAM&&s->inspecting&&s->staging){
  if(k==27){s->staging=s->stage_confirm=0;return 1;}
  if(k==10||k==13){panel_command(s,d,STAGE_RUN);return 1;}
  if(k!=9){
   s->stage_confirm=0;
   if(s->stage_result==STAGE_OK)return 1;
   if(k==8&&s->stage_len)s->stage_len--;
   if(k==KEY_DELETE)s->stage_len=0;
   if(s->stage_len<RAMFS_COMPONENT&&((k>='0'&&k<='9')||(k>='a'&&k<='z')||
      (k>='A'&&k<='Z')||k=='_'||k=='-'||(k=='.'&&s->stage_len)))s->stage_dir[s->stage_len++]=(char)k;
   s->stage_dir[s->stage_len]=0;s->stage_result=0;s->stage_note=0;return 1;
  }
 }
 if(s->focus==3&&!s->windows_tab){
  if(k==27&&s->confirm){s->confirm=0;return 1;}
  if(k==27&&s->details){process_command(s,JOB_LIST);return 1;}
  if(k==KEY_UP||k==KEY_DOWN||k=='j'||k=='k'){
   job_step(s,k==KEY_UP||k=='k'?-1:1);return 1;
  }
  if(k==10||k==13||k==' '||k==KEY_DELETE){
   if(!s->job_selected){
    if(k==10||k==13)job_step(s,1);else return 1;
   }
   process_command(s,k==' '?JOB_TOGGLE:k==KEY_DELETE?JOB_STOP:JOB_DETAILS);return 1;
  }
 }
 if(s->focus==1&&k==9&&s->opts.val[ED_TAB_INSERT]){
  if(s->editor.field==ED_FIND||s->editor.field==ED_REPLACE)edit_command(s,d,s->editor.field==ED_FIND?ED_REPLACE:ED_FIND);
  else if(!s->editor.field)edit_command(s,d,ED_INDENT);
  return 1;
 }
 if(s->focus==1&&k!=9&&(k!=27||s->editor.field)){edit_command(s,d,k);return 1;}
 if(s->focus==2&&(k==KEY_CTRL('c')||k==KEY_CTRL('v'))){
  if(k==KEY_CTRL('v'))calc_paste(&s->calc,d,s->editor.clip,s->editor.copied);
  else{
   const char *src=d->expr_len?d->expr:d->answer;
   unsigned n=0;while(src[n]){s->editor.clip[n]=src[n];n++;}
   if(n)s->editor.copied=n;
  }
  return 1;
 }
 if(s->focus==TOOL_PAINT&&k=='t')k='T';
 if(s->focus==TOOL_PAINT&&k!=9&&k!=27&&k!='G'&&k!='B'&&k!='X'&&(s->art.enabled||k=='T')){
  s->action=art_input(&s->art,k=='T'?ART_STUDIO:k);s->brush=0;s->dirty=1;return 1;
 }
 if(s->focus==TOOL_RAM&&!s->inspecting){
  if(k==8&&s->tools.folder[0]){panel_command(s,d,DIR_ALL);return 1;}
  int action=k==KEY_CTRL('n')?FILE_NEW:k==KEY_CTRL('r')?FILE_RENAME:
    k==KEY_CTRL('d')?FILE_COPY:k==KEY_DELETE?FILE_TRASH:0;
  if(action){panel_command(s,d,action);return 1;}
  if(k==KEY_DOWN)k='j';
  if(k==KEY_UP)k='k';
  if(k=='j'||k=='k')s->browser.status=s->last_file=0;
 }
 if(k>=KEY_CTRL(0)&&k<KEY_EXTEND)return 1;
 k&=~KEY_EXTEND;
 if(k==9){wm_open(s,s->focus==WM_NONE?0:(s->focus+1)%WM_COUNT);return 1;}if(k==27){wm_open(s,0);return 1;}if(s->focus==WM_NONE)return 1;if(!s->focus)s->help=0;
 if(s->focus==2){calc_input(&s->calc,d,k);s->dirty=1;return 1;}
 if(s->focus==3){
  s->confirm=0;s->job_status=0;
  if(k=='w'||k=='p'){s->windows_tab=k=='w';s->details=0;}
  if(k=='g'||k=='b'){
   wm_open(s,TOOL_PAINT);wm_open(s,3);s->details=s->windows_tab=0;s->action=k=='g'?5:9;
  }
  return 1;
 }
 if(s->focus==TOOL_RAM&&s->inspecting){
  struct package *pkg=&s->pkg;
  if((k=='j'||k==KEY_DOWN)&&pkg->selected+1<pkg->count)pkg->selected++;
  if((k=='k'||k==KEY_UP)&&pkg->selected)pkg->selected--;
  if(k=='b')s->inspecting=0;
  if(k=='e'&&pkg->count)s->action=PKG_EXPORT;
  if(k=='u'&&pkg->archive)panel_command(s,d,STAGE_SHOW);
  s->export_status=0;return 1;
 }
 if(s->focus==TOOL_RAM&&(k==10||k==13)){
  if(s->tools.count)s->action=FILE_OPEN;
  return 1;
 }
 if(s->focus>=5){if(s->focus==TOOL_SETTINGS&&(k=='['||k==']'||k=='0')){
  wm_zoom(s,k=='0'?clamp(4,2,s->limit):s->zoom+(k==']'?1:-1));
 }else if(s->focus==TOOL_PAINT&&(k=='S'||k=='L'||k=='G'||k=='B'||k=='X'))s->action=k=='S'?3:k=='L'?4:k=='G'?5:k=='B'?9:8;else if(s->focus==TOOL_SETTINGS&&(k=='n'||k=='N'||k=='o'||k=='O'))s->action=(k=='n'||k=='N')?NET_UI_ON:NET_UI_OFF;else if(s->focus==TOOL_GUARD&&(s->tools.guard.editing||k=='p'||k=='P'))s->action=tools_guard_key(&s->tools.guard,k);else tools_key(&s->tools,s->focus,k);s->dirty=1;return 1;}d->view=s->focus;return live_key(d,k);}
static int preference_hit(struct wm_state *,const struct live_state *,int,int,int,int);
static void panel_click(struct wm_state *,struct live_state *,unsigned,struct wm_rect,int,int);
void wm_mouse(struct wm_state*s,struct live_state*d,unsigned width,unsigned height,int dx,int dy,unsigned buttons){
 if(width<640||height<360||width>4096||height>4096)return;
 if(!s->mouse_visible){s->mouse_x=(int)width/2;s->mouse_y=(int)height/2;s->mouse_visible=1;}
 s->mouse_x=clamp((int64_t)s->mouse_x+dx,0,(int)width-1);s->mouse_y=clamp((int64_t)s->mouse_y+dy,0,(int)height-1);
 int z=s->zoom?s->zoom:(width>=1280&&height>=720?4:2);
 int ox=((int)width-ui_px(s->width,z))/2,oy=((int)height-ui_px(s->height,z))/2;
 int x=ui_unit(s->mouse_x-ox,z),y=ui_unit(s->mouse_y-oy,z);int inside=s->mouse_x>=ox&&s->mouse_y>=oy&&x<s->width&&y<s->height;
 unsigned down=buttons&1,edge=down&&!(s->buttons&1);
 unsigned right=(buttons&2)&&!(s->buttons&3)&&!down;s->buttons=buttons&7;
 if(right&&inside){context_open(s,x,y);return;}
 if(s->popup.kind){
  s->popup_row=popup_at(s,x,y);
  if(edge)context_select(s,d,s->popup_row);
  return;
 }
 s->tip=0;
 if(inside&&y>=s->height-WM_DOCK&&!s->menu&&!down&&s->opts.val[DOCK_HINTS]){
  unsigned app=dock_at(s,x);if(app<WM_COUNT)s->tip=app+1;
 }
 s->hover=0;
 if(inside&&!s->menu&&s->drag==WM_NONE&&s->resize==WM_NONE){
  for(unsigned n=WM_COUNT;n;n--){
   unsigned i=s->order[n-1];struct wm_rect b=s->windows[i].rect;
   if(!shown(s->windows+i)||!hit(b,x,y))continue;
   if(light_at(s,b,x,y))s->hover=i+1;
   break;
  }
 }
 if(!down){
  if(s->art.dragging&&s->brush){
   struct wm_rect r=s->windows[TOOL_PAINT].rect;
   art_pointer(s,x-r.x,y-r.y,0);art_end(&s->art);
  }
  s->brush=s->selecting=0;s->drag=s->resize=WM_NONE;s->sliding=0;return;}
 if(s->selecting){
  struct wm_rect r=s->windows[1].rect;
  if(s->focus==1)editor_click(s,d,x-r.x,y-r.y,1);
  else s->selecting=0;
  return;
 }
 if(s->brush){
  struct wm_rect r=s->windows[TOOL_PAINT].rect;
  if(s->focus!=TOOL_PAINT)s->brush=0;
  else if(s->art.enabled)art_pointer(s,x-r.x,y-r.y,0);
  else if(x>=r.x+12&&x<r.x+252&&y>=r.y+57&&y<r.y+177)
   tools_paint_at(&s->tools,(x-r.x-12)/10,(y-r.y-57)/10);
  return;
 }
 if(s->sliding){
  struct wm_rect r=s->windows[TOOL_SETTINGS].rect;
  if(s->focus==TOOL_SETTINGS)slider(s,x-r.x-r.w+143);
  else s->sliding=0;
  return;
 }
 if(s->drag<WM_COUNT){s->dirty=1;struct wm_rect*r=&s->windows[s->drag].rect;r->x=clamp((int64_t)s->origin.x+x-s->anchor_x,0,s->width-r->w);r->y=clamp((int64_t)s->origin.y+y-s->anchor_y,WM_TOP,s->height-WM_DOCK-r->h);
  int grid=4*s->opts.val[WIN_SNAP];
  if(grid){r->x-=r->x%grid;r->y-=r->y%grid;}
  return;}
 if(s->resize<WM_COUNT){s->dirty=1;struct wm_rect*r=&s->windows[s->resize].rect;r->w=clamp((int64_t)s->origin.w+x-s->anchor_x,s->resize==TOOL_SETTINGS?376:352,s->width-r->x);r->h=clamp((int64_t)s->origin.h+y-s->anchor_y,s->resize==TOOL_SETTINGS?270:s->resize==3?224:210,s->height-WM_DOCK-r->y);return;}
 if(!edge||!inside)return;
 s->dirty=1;
 if(y<WM_TOP){
  int target=top_target(s,x);
  if(target>=0)wm_open(s,(unsigned)target);
  else if(x<67)s->menu^=1;
  else s->menu=0;
  return;
 }
 if(y>=s->height-WM_DOCK){
  if(x<dock_layout(s).launcher){s->menu^=1;return;}
  unsigned id=dock_at(s,x);s->menu=0;
  if(id<WM_COUNT){
   if(s->focus==id&&shown(s->windows+id)&&!s->opts.val[DOCK_TOGGLE])wm_minimize(s,id);
   else wm_open(s,id);
  }
  return;
 }
 if(s->menu){unsigned id=launcher_at(s,x,y);if(id<WM_COUNT)wm_open(s,id);s->menu=0;return;}
 for(unsigned i=WM_COUNT;i;i--){unsigned id=s->order[i-1];struct wm_window*w=&s->windows[id];struct wm_rect r=w->rect;if(!shown(w)||!hit(r,x,y))continue;raise(s,id);
  if(y<r.y+23){
   if(s->hover==id+1){
    if(light_at(s,r,x,y)==1)wm_close(s,id);
    else if(light_at(s,r,x,y)==2)wm_minimize(s,id);
    else wm_maximize(s,id);
    s->hover=0;
   }else if(!w->maximized)s->drag=id;
  }
  else if(!w->maximized&&x>=r.x+r.w-12&&y>=r.y+r.h-12)s->resize=id;
  else if(id==TOOL_SETTINGS)s->action=preference_hit(s,d,x-r.x,y-r.y,r.w,r.h);
  else panel_click(s,d,id,r,x-r.x,y-r.y);
  s->origin=r;s->anchor_x=x;s->anchor_y=y;return;
 }
 if(s->opts.val[SHOW_DESKTOP]&&x<70&&y>=WM_TOP){unsigned id=(unsigned)(y-WM_TOP)/58;if(id<5)wm_open(s,id);}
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
 ui_fill(u,x+7,y+50,129,r.h-57,4,a->panel,u->solid?256:175);
 ui_label(u,x+15,y+52,110,"Network",UI_BODY,18,fg,0);
 ui_label(u,x+15,y+64,115,d->network.locked?"VPN lock":d->network.blocked?"Stopped":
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

#include "panels.inc"
#include "preferences.inc"

/* Each light has a physical circular face and a slightly larger hit target.
 * Hover symbols stay local to the group, without repainting the full client. */
static void light(struct painter *p,int cx,int cy,int k,int active,int hover,int maximized,int size){
 const uint32_t colors[]={0xff605c,0xffbd44,0x33cc58};
 uint32_t face=active||hover?colors[k]:ui_mix(p->p->panel,ui_muted(p->p),133);
 int radius=ui_px(size,p->z),x=ui_px(cx,p->z)+p->ox,y=ui_px(cy,p->z)+p->oy;
 for(int j=-radius;j<=radius;j++)for(int i=-radius;i<=radius;i++){
  int dx=x+i,dy=y+j,q=i*i+j*j;
  if((unsigned)dx>=p->s->width||(unsigned)dy>=p->s->height||q>radius*radius)continue;
  unsigned a=(unsigned)(radius*radius-q)*160/radius;
  uint32_t c=ui_mix(face,0xffffff,(unsigned)(radius-j)*14/radius);
  if(q>(radius-1)*(radius-1))c=ui_mix(c,p->p->night,51);
  uint32_t *dst=p->s->pixels+(size_t)dy*p->s->stride+dx;
  *dst=ui_mix(*dst,ui_format(c,p->f),a);
 }
 if(!hover)return;
 uint32_t ink=ui_mix(face,0x110e12,192);
 #define MARK(a,b,c,d) ui_stroke(p,cx+(a),cy+(b),cx+(c),cy+(d),ink,256)
 if(k==0){MARK(-2,-2,1,1);MARK(1,-2,-2,1);}
 else if(k==1){MARK(-2,0,1,0);}
 else if(!maximized){MARK(-2,0,1,0);MARK(0,-2,0,1);}
 else{MARK(-2,1,1,-2);}
 #undef MARK
}
static void title_bar(struct painter *u,const struct wm_state *w,const struct live_state *d,unsigned id,struct wm_rect r,int rad){
 const struct palette *a=u->p;
 int on=w->focus==id;
 uint32_t surface=on?ui_mix(a->panel,a->edge,35):ui_mix(a->panel,a->night,90);
 ui_fill(u,r.x+1,r.y+1,r.w-2,21,rad?rad-1:0,surface,256);
 ui_fill(u,r.x+1,r.y+11,r.w-2,12,0,surface,256);
 ui_fill(u,r.x+1,r.y+22,r.w-2,1,0,a->edge,87);
 for(int k=0;k<3;k++)light(u,r.x+light_x(w,r.w,k),r.y+11,k,on,w->hover==id+1,w->windows[id].maximized,3+w->opts.val[LIGHT_SIZE]);
 ui_label(u,r.x+51,r.y+6,r.w-102,names[id],UI_TITLE,17,on?ui_ink(a):ui_muted(a),1);
 if(r.w>=206&&w->opts.val[WIN_TAGS]){
  const char *tags[]={"Shell","RAM","Calc","Live","Read only","RAM","Bytes","Canvas","Live","Policy"};
  int bx=w->opts.val[LIGHT_SIDE]?r.x+r.w-77:r.x+6;
  ui_label(u,bx,r.y+7,53,id==0&&d->admin?"root":tags[id],UI_BODY,14,on?a->light:ui_muted(a),1);
  ui_symbol(u,bx+54,r.y+5,12,id,on?a->light:ui_muted(a));
 }
}
static void desktop_bar(struct painter *u,const struct wm_state *w,const struct live_state *d){
 const struct palette *a=u->p;
 int x=w->width;
 ui_fill(u,0,0,x,WM_TOP,0,a->night,u->solid?256:209);
 ui_fill(u,0,WM_TOP-1,x,1,0,a->edge,92);
 ui_label(u,9,4,60,"Swamp OS",UI_TITLE,15,ui_ink(a),0);
 if(w->opts.val[SHOW_TITLE])ui_label(u,70,4,86,w->focus<WM_COUNT?names[w->focus]:"Desktop",UI_BODY,14,ui_muted(a),0);
 ui_label(u,x-49,4,44,"Settings",UI_BODY,14,ui_ink(a),1);
 x-=49;
 if(w->opts.val[SHOW_USER]){
  x-=43;ui_label(u,x,4,43,d->admin?"root":"swamp",UI_MONO,14,d->admin?0xffbc70:a->light,1);
 }
 if(w->opts.val[SHOW_LINK]){
  const char *const names[]={"Offline","Idle","Online","VPN lock"};
  enum net_link link=net_link_state(&d->network);
  x-=58;ui_fill(u,x+2,6,4,4,2,link==LINK_ONLINE?a->accent:ui_muted(a),256);
  ui_label(u,x+11,4,47,names[link],UI_BODY,14,ui_ink(a),0);
 }
}

static void paint_scene(struct surface*s,const struct wm_state*w,const struct live_state*d,struct live_stats st,unsigned f,int ox,int oy,int z){
 const struct palette *a=ui_palette(w->tools.theme);
 struct painter p={s,ox,oy,z,f,a,w->tools.solid};
 uint32_t fg=ui_ink(a);
 ui_sky(&p,w->width,w->height,w->phase);
 desktop_bar(&p,w,d);
 for(unsigned i=0;w->opts.val[SHOW_DESKTOP]&&i<5;i++){
  int y=20+(int)i*58;
  int size=(int)w->tools.icon,half=size/2;
  ui_fill(&p,34-half,y+17-half,size,size,4,a->edge,220);
  ui_grad(&p,35-half,y+18-half,size-2,size-2,3,a->start,a->end);
  ui_symbol(&p,38-half,y+21-half,size-8,i,i==w->focus?a->accent:fg);
  if(w->opts.val[SHOW_LABELS])ui_label(&p,1,y+21+half,66,names[i],UI_BODY,17,fg,1);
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
  int rad=win->maximized?0:w->opts.val[WIN_RADIUS]==2?12:w->opts.val[WIN_RADIUS]*5;
  uint32_t frame=focus?a->edge:ui_mix(a->night,a->edge,130);
  ui_fill(&p,r.x,r.y,r.w,r.h,rad,frame,158);
  ui_fill(&p,r.x+1,r.y+1,r.w-2,r.h-2,rad?rad-1:0,a->night,p.solid?256:w->opts.val[WIN_OPACITY]==2?211:238);
  title_bar(&wp,w,d,id,r,rad);
  int right=r.x+r.w;
  if(id==TOOL_SETTINGS)preferences(&wp,w,d,r,z,w->limit?w->limit:z);
  else if(r.w>=330&&r.h>=160)panel_layout(&wp,w,d,st,id,r,-1,-1);
  else ui_text(&wp,r.x+10,r.y+30,r.w-20,"Resize for controls",a->light);
  if(!win->maximized){
   ui_stroke(&p,right-12,r.y+r.h-5,right-5,r.y+r.h-12,a->edge,256);
   ui_stroke(&p,right-9,r.y+r.h-4,right-4,r.y+r.h-9,a->light,256);
  }
 }
 int work=w->height-WM_DOCK;
 struct dock_layout dock=dock_layout(w);
 ui_fill(&p,0,work,w->width,WM_DOCK,0,a->night,p.solid?256:228);
 ui_fill(&p,0,work,w->width,1,0,a->edge,134);
 ui_fill(&p,4,work+3,dock.launcher-5,16,3,w->menu?a->accent:a->edge,w->menu?256:75);
 ui_symbol(&p,9,work+5,12,10,w->menu?a->night:a->accent);
 if(w->opts.val[SHOW_LAUNCHER])ui_label(&p,24,work+7,35,"Apps",UI_BODY,14,w->menu?a->night:fg,0);
 for(unsigned i=0;i<dock.n;i++){
  unsigned id=dock.items[i];int x=dock.left+dock.step*(int)i,active=id==w->focus;
  if(active||w->tip==id+1)ui_fill(&p,x+1,work+2,dock.step-2,18,3,a->accent,active?57:22);
  ui_symbol(&p,x+(dock.step-dock.size)/2,work+(21-dock.size)/2,dock.size,id,active?a->accent:fg);
  if(w->windows[id].open&&w->opts.val[DOCK_DOTS])
   ui_fill(&p,x+dock.step/2-3,work+18,6,1,0,w->windows[id].minimized?ui_muted(a):a->accent,256);
  if(w->tip==id+1&&!w->popup.kind&&!w->menu){
   int pos=clamp(x+dock.step/2-36,2,w->width-74);
   ui_fill(&p,pos,work-21,72,18,3,a->panel,256);
   ui_label(&p,pos+2,work-16,68,names[id],UI_BODY,15,fg,1);
  }
 }
 if(w->menu){
  ui_fill(&p,3,work-150,297,149,5,a->night,p.solid?256:247);
  for(unsigned i=0;i<WM_COUNT;i++){
   int x=5+(int)(i/5)*147,y=work-148+(int)(i%5)*29;
   ui_fill(&p,x+1,y+1,144,26,3,a->panel,220);
   ui_symbol(&p,x+10,y+6,14,i,a->light);
   ui_text(&p,x+35,y+9,91,names[i],fg);
   if(pin_index(w,i)>=0)ui_symbol(&p,x+126,y+7,11,12,a->accent);
  }
 }
 if(w->popup.kind){
  struct popup_list m=menu_choices(w);
  int x=w->popup.x,y=w->popup.y,h=24+19*(int)m.n;
  ui_fill(&p,x,y,126,h,5,a->edge,256);
  ui_fill(&p,x+1,y+1,124,h-2,4,a->panel,256);
  ui_label(&p,x+9,y+6,107,w->popup.app<WM_COUNT?names[w->popup.app]:"Desktop",UI_TITLE,15,a->accent,0);
  ui_fill(&p,x+7,y+19,112,1,0,a->edge,176);
  for(unsigned i=0;i<m.n;i++){
   int top=y+21+19*(int)i;
   if(w->popup_row==i+1)ui_fill(&p,x+3,top,120,19,3,a->accent,50);
   ui_label(&p,x+10,top+5,106,m.entries[i].name,UI_BODY,16,m.entries[i].command==ACT_CLOSE?0xff978a:fg,0);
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
