/* Dock layout is independent of the window z-order. Pinned apps keep their
 * slots. Transient slots follow them and disappear on close. */
static const struct preference {
 const char *label,*values[3];
 unsigned initial;
} pref[PREF_COUNT]={
 {"Panel icons",{"Small","Medium","Large"},0},
 {"Icon spacing",{"Tight","Normal","Wide"},0},
 {"Alignment",{"Left","Center","Right"},0},
 {"Running marks",{"Off","On"},1},
 {"Names on hover",{"Off","On"},1},
 {"Click active icon",{"Minimize","Keep open"},0},
 {"Window buttons",{"Right","Left"},0},
 {"Button size",{"Small","Medium","Large"},1},
 {"Corners",{"Square","Slight","Round"},1},
 {"Window opacity",{"Solid","Light glass","Glass"},0},
 {"Title details",{"Off","On"},0},
 {"Move grid",{"Free","4 units","8 units"},0},
 {"Connection",{"Off","On"},1},
 {"Account",{"Off","On"},1},
 {"Active app",{"Off","On"},0},
 {"Desktop shortcuts",{"Off","On"},1},
 {"Shortcut names",{"Off","On"},1},
 {"Launcher",{"Logo","Logo + name"},0},
 {"Editor line numbers",{"Off","On"},1},
 {"Keep indentation",{"Off","On"},1},
 {"Tab in editor",{"Next app","Indent"},0},
 {"Paint workspace",{"Quick","Studio"},0},
 {"Studio grid",{"Off","On"},0},
 {"Open files",{"Double click","Single click"},0}
};
static void configure_apps(struct wm_state *w){
 w->editor.indent=w->opts.val[ED_AUTO_INDENT];
 w->art.enabled=w->opts.val[DEFAULT_ART];
 w->art.grid=w->opts.val[DEFAULT_GRID];
 w->last_file=0;
}
static void defaults(struct wm_state *w){
 w->opts=(struct desktop_options){0};
 for(int i=0;i<PREF_COUNT;i++)w->opts.val[i]=pref[i].initial;
 w->tools.solid=1;configure_apps(w);w->revision++;
}
static int pin_index(const struct wm_state *w,unsigned app){
 for(int i=0;i<w->opts.count;i++)if(w->opts.pins[i]==app)return i;
 return -1;
}
static void toggle_pin(struct wm_state *w,unsigned app){
 if(app>=WM_COUNT)return;
 int index=pin_index(w,app);
 if(index<0)w->opts.pins[w->opts.count++]=(unsigned char)app;
 else{
  --w->opts.count;
  for(int j=index;j<w->opts.count;j++)w->opts.pins[j]=w->opts.pins[j+1];
  w->opts.pins[w->opts.count]=0;
 }
 w->tip=0;w->revision++;
}
struct dock_layout { int left,step,launcher,size;unsigned n,items[WM_COUNT]; };
static struct dock_layout dock_layout(const struct wm_state *w){
 const unsigned char *v=w->opts.val;
 struct dock_layout d={.launcher=v[SHOW_LAUNCHER]?62:26,.size=11+2*v[DOCK_SIZE]};
 d.step=d.size+9+4*v[DOCK_GAP];
 for(int i=0;i<w->opts.count;i++)d.items[d.n++]=w->opts.pins[i];
 for(unsigned i=0;i<WM_COUNT;i++)if(w->windows[i].open&&pin_index(w,i)<0)d.items[d.n++]=i;
 int available=w->width-d.launcher-10-d.step*(int)d.n;
 d.left=d.launcher+5+available*v[DOCK_ALIGN]/2;
 return d;
}
static unsigned dock_at(const struct wm_state*w,int x){
 struct dock_layout d=dock_layout(w);
 unsigned slot=x<d.left?d.n:(unsigned)((x-d.left)/d.step);
 return slot<d.n?d.items[slot]:WM_NONE;
}
static unsigned launcher_at(const struct wm_state*w,int x,int y){
 int top=w->height-WM_DOCK-148;
 if(y<top||y>=top+145||x<5||x>=299)return WM_NONE;
 return (y-top)/29+(x-5)/147*5;
}
static int light_x(const struct wm_state*w,int width,int k){
 int v=13+13*k;
 return w->opts.val[LIGHT_SIDE]?v:width-v;
}
static unsigned light_at(const struct wm_state*w,struct wm_rect r,int x,int y){
 int local=w->opts.val[LIGHT_SIDE]?x-r.x:r.x+r.w-x;
 return y>=r.y+4&&y<r.y+19&&local>=6&&local<46?1+(local>=20)+(local>=33):0;
}
static int top_target(const struct wm_state *w,int x){
 if(x>=w->width-49)return TOOL_SETTINGS;
 if(w->opts.val[SHOW_LINK]&&x>=w->width-49-58-43*w->opts.val[SHOW_USER])return 3;
 return -1;
}
enum { MENU_APP=1,MENU_DESKTOP,MENU_TITLE,MENU_CLIENT };
enum { ACT_PIN=600,ACT_FOCUS,ACT_MIN,ACT_MAX,ACT_CLOSE,ACT_PANEL,ACT_LOOK,ACT_APPS,ACT_WINDOWS,
 ACT_ICONS,ACT_APP_PREFS,ACT_DESKTOP,ACT_NETWORK,ACT_CLOSE_MENU };
struct choice {const char *name;int command;};
struct popup_list {struct choice entries[WM_MENU_LIMIT];unsigned n;};
static struct popup_list menu_choices(const struct wm_state *w){
 struct popup_list m={0};
 unsigned app=w->popup.app;
 #define ADD(label,cmd) do{if(m.n<sizeof m.entries/sizeof *m.entries)m.entries[m.n++]=(struct choice){label,cmd};}while(0)
 if(app<WM_COUNT){
  const struct wm_window *win=&w->windows[app];
  if(w->popup.kind==MENU_CLIENT){
   switch(app){
    case 0:ADD("Smaller text",SMALLER);ADD("Larger text",LARGER);ADD("Shortcuts",HELP);break;
    case 1:ADD("Cut    Ctrl+X",ED_CUT);ADD("Copy    Ctrl+C",ED_COPY);
     ADD("Paste    Ctrl+V",ED_PASTE);ADD("Select all",ED_SELECT);
     ADD("Find / replace",ED_FIND);ADD("Open path",ED_OPEN_PATH);break;
    case 2:ADD("Standard",CALC_NORMAL);ADD("Scientific",CALC_SCIENCE);ADD("Programmer",CALC_PROGRAM);ADD("Copy",COPY_CALC);ADD("Paste",PASTE_CALC);ADD("Backspace",8);ADD("Clear",CLEAR_CALC);break;
    case 3:{
     int index=job_index(w,w->job_selected);
     if(!w->windows_tab&&index>=0){
      ADD("Process details",JOB_DETAILS);
      ADD(w->jobs[index].paused?"Resume":"Pause",JOB_TOGGLE);
      ADD("End process...",JOB_STOP);
     }
     ADD("Processes",SHOW_JOBS);ADD("Windows",SHOW_WINDOWS);break;
    }
    case 4:ADD("RAM files",OPEN_APP+TOOL_RAM);break;
    case TOOL_RAM:if(w->browser.edit){ADD("Cancel",FILE_CANCEL);}
                  else if(w->tools.browsing){ADD("All files",DIR_ALL);ADD("New folder",FILE_FOLDER);ADD("Back",DIR_BACK);}
                  else if(w->staging){ADD("Back to archive",STAGE_CANCEL);}
                  else if(w->inspecting){
                   ADD("Back",'b');if(w->pkg.count)ADD("Extract to RAM",'e');
                   if(w->pkg.archive)ADD("Unpack folder",STAGE_SHOW);
                  }
                  else if(w->tools.count){
                   ADD("Open",FILE_OPEN);ADD("Edit text",ED_FROM_FILES);
                   ADD("Hex view",OPEN_APP+TOOL_HEX);ADD("Rename",FILE_RENAME);
                   ADD("Duplicate",FILE_COPY);ADD("Move to Trash",FILE_TRASH);
                  }else{ADD("New text file",FILE_NEW);ADD("New folder",FILE_FOLDER);}
                  break;
    case TOOL_HEX:ADD("RAM files",OPEN_APP+TOOL_RAM);ADD("Previous bytes",'p');ADD("Next bytes",'n');break;
    case TOOL_PAINT:
     ADD(w->art.enabled?"Quick canvas":"Studio",ART_STUDIO);
     if(w->art.enabled){
      ADD("Save project",ART_WRITE);ADD("Load project",ART_READ);
      ADD("Export BMP",ART_BMP);ADD("Import BMP",ART_IMPORT);
     }else{ADD("Save",'S');ADD("Load",'L');}
     ADD("Stop clients",'X');break;
    case TOOL_GUARD:ADD(w->tools.guard.editing?"Audit":"Permissions",'p');break;
    case TOOL_SETTINGS:ADD("Appearance",ACT_LOOK);ADD("Desktop",ACT_DESKTOP);ADD("Network",ACT_NETWORK);break;
   }
  }
  ADD(pin_index(w,app)<0?"Pin to panel":"Unpin from panel",ACT_PIN);
  if(!win->open||win->minimized||app!=w->focus)ADD(!win->open?"Open":"Show",ACT_FOCUS);
  if(win->open){
   if(!win->minimized){ADD("Minimize",ACT_MIN);ADD(win->maximized?"Restore":"Maximize",ACT_MAX);}
   ADD("Close",ACT_CLOSE);
  }
  ADD(w->popup.kind==MENU_TITLE?"Window settings":"Panel settings",w->popup.kind==MENU_TITLE?ACT_WINDOWS:ACT_PANEL);
 }else{
  ADD("Panel settings",ACT_PANEL);ADD("Pinned apps",ACT_APPS);ADD("Window settings",ACT_WINDOWS);
  ADD("Appearance",ACT_LOOK);ADD("Status and desktop",ACT_DESKTOP);
  ADD(w->opts.val[SHOW_DESKTOP]?"Hide shortcuts":"Show shortcuts",ACT_ICONS);
  ADD("App settings",ACT_APP_PREFS);ADD("Processes",OPEN_APP+3);ADD("Network",ACT_NETWORK);
 }
 #undef ADD
 return m;
}
static void context_open(struct wm_state*w,int x,int y){
 int bar=w->height-WM_DOCK;
 unsigned app=WM_NONE,kind=MENU_DESKTOP;
 if(y>=bar){app=dock_at(w,x);if(app!=WM_NONE)kind=MENU_APP;}
 else if(w->menu){
  app=launcher_at(w,x,y);if(app!=WM_NONE)kind=MENU_APP;
 }else if(y>=WM_TOP){
  for(int i=WM_COUNT-1;i>=0;i--){
   unsigned id=w->order[i];const struct wm_window *win=w->windows+id;
   if(shown(win)&&hit(win->rect,x,y)){
    app=id;kind=y<win->rect.y+23?MENU_TITLE:MENU_CLIENT;break;
   }
  }
  if(app==WM_NONE&&w->opts.val[SHOW_DESKTOP]&&x<70&&y<WM_TOP+290){
   app=(y-WM_TOP)/58;kind=MENU_APP;
  }
 }
 if(app==TOOL_RAM&&kind==MENU_CLIENT&&!w->inspecting&&!w->browser.edit&&!w->tools.browsing){
  struct wm_rect r=w->windows[TOOL_RAM].rect;
  int row=y-r.y-69;
  unsigned rows=(r.h-92)/21,first=w->tools.selected>=rows?w->tools.selected-rows+1:0;
  if(row>=0&&row<(int)rows*21&&first+row/21<w->tools.count){
   w->tools.selected=first+row/21;w->tools.offset=0;
  }
  w->last_file=0;
 }
 if(app==3&&kind==MENU_CLIENT&&!w->windows_tab){
  uint64_t pid=job_hit(w,x,y);
  job_select(w,pid,w->details&&pid);w->confirm=0;
 }
 w->menu=w->tip=w->hover=0;
 w->popup=(struct wm_popup){app,kind,clamp(x-8,3,w->width-129),0};
 int h=24+19*(int)menu_choices(w).n;
 w->popup.y=clamp(y,WM_TOP+2,bar-h-2);
 w->popup_row=0;w->dirty=1;
}
static unsigned popup_at(const struct wm_state*w,int x,int y){
 const struct wm_popup *p=&w->popup;
 if(!p->kind||x<p->x+3||x>=p->x+123||y<p->y+21)return 0;
 unsigned row=(y-p->y-21)/19;
 return row<menu_choices(w).n?row+1:0;
}
static void context_select(struct wm_state *w,struct live_state*d,unsigned row){
 unsigned id=w->popup.app;
 struct popup_list m=menu_choices(w);
 w->popup.kind=w->popup_row=0;w->dirty=1;
 if(!row||row>m.n)return;
 int c=m.entries[row-1].command;
 switch(c){
  case ACT_PIN:toggle_pin(w,id);break;
  case ACT_FOCUS:wm_open(w,id);break;
  case ACT_MIN:wm_minimize(w,id);break;
  case ACT_MAX:wm_open(w,id);wm_maximize(w,id);break;
  case ACT_CLOSE:wm_close(w,id);break;
  case ACT_NETWORK:case ACT_APP_PREFS:case ACT_PANEL:case ACT_LOOK:case ACT_APPS:case ACT_WINDOWS:case ACT_DESKTOP:
   w->peer=(struct peer_editor){0};w->pref_status=w->net_cursor=0;
   w->settings_page=c==ACT_NETWORK?NET_SETTINGS_TAB:c==ACT_APP_PREFS?5:c==ACT_PANEL?1:c==ACT_WINDOWS?2:c==ACT_DESKTOP?3:c==ACT_APPS?4:0;
   wm_open(w,TOOL_SETTINGS);break;
  case ACT_ICONS:w->opts.val[SHOW_DESKTOP]^=1;w->revision++;break;
  default:
   if(id<WM_COUNT)wm_open(w,id);
   panel_command(w,d,c);
 }
}
