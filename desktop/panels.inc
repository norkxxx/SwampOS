/* One layout for drawing and hit testing. Coordinates stay in window units
 * until the renderer maps them to the selected fractional desktop scale. */
struct panel {
 struct painter *p;
 struct wm_rect r;
 int x,y,command;
 uint32_t ink,muted,accent;
};
static void tile(struct panel *v,int x,int y,int w,int h,uint32_t color,unsigned alpha){
 if(v->p)ui_fill(v->p,v->r.x+x,v->r.y+y,w,h,3,color,alpha);
}
static void label(struct panel *v,int x,int y,int width,const char *s,uint32_t color){
 if(v->p)ui_label(v->p,v->r.x+x,v->r.y+y,width,s,UI_BODY,16,color,0);
}
static void value(struct panel *v,int x,int y,int w,uint64_t n,uint32_t color){
 char b[24];number(b,n);label(v,x,y,w,b,color);
}
static void button(struct panel *v,int x,int y,int w,int h,const char *s,int cmd,int style){
 if(!v->p){
  if(hit((struct wm_rect){x,y,w,h},v->x,v->y))v->command=cmd;
  return;
 }
 const struct palette *a=v->p->p;
 uint32_t fg=style==1?a->night:style==2?0xffafa3:v->ink;
 tile(v,x,y,w,h,style==3?a->accent:style==1?a->accent:style==2?0xed655e:a->edge,style==1?256:style==3?56:style==2?48:107);
 ui_label(v->p,v->r.x+x+1,v->r.y+y+(h-10)/2,w-2,s,UI_BODY,16,fg,1);
}
static int tool(struct panel *v,int x,int w,const char *s,int cmd,int style){
 button(v,x,26,w,18,s,cmd,style);return x+w+4;
}
static void footer(struct panel *v,const char *s){
 if(!v->p)return;
 struct wm_rect r=v->r;
 ui_fill(v->p,r.x+10,r.y+r.h-20,r.w-20,1,0,v->p->p->edge,95);
 label(v,14,r.h-15,r.w-30,s,v->muted);
}

#include "job_details.inc"
static void monitor_panel(struct panel *v,const struct wm_state *w,const struct live_state *d,struct live_stats st){
 int width=v->r.w,h=v->r.h;
 int index=job_index(w,w->job_selected);
 if(w->details&&!w->windows_tab&&index>=0){job_details(v,w,w->jobs+index);return;}
 int x=tool(v,9,65,"Processes",SHOW_JOBS,!w->windows_tab);
 tool(v,x,61,"Windows",SHOW_WINDOWS,w->windows_tab);
 if(w->windows_tab){
  int col=(width-17)/2,row=(h-74)/5;
  for(unsigned i=0;i<WM_COUNT;i++){
   const struct wm_window *app=w->windows+i;
   int left=9+(i/5)*col,y=51+(i%5)*row;
   int span=col-(app->open?79:5);
   button(v,left,y,span,row-4,names[i],OPEN_APP+i,app->open&&!app->minimized?3:0);
   if(app->open){
    button(v,left+span+3,y,35,row-4,app->minimized?"Show":"Hide",app->minimized?OPEN_APP+i:HIDE_APP+i,0);
    button(v,left+span+41,y,33,row-4,"Close",CLOSE_APP+i,2);
   }
  }
  footer(v,"Select an app to open or focus it. Closing Paint stops both clients.");
  return;
 }
 const char *filters[]={"All","GUI","Net"};
 tool(v,143,51,filters[w->job_filter],JOB_FILTER,w->job_filter?3:0);
 tool(v,width-129,55,"+ Demo",RUN_DEMO,0);
 tool(v,width-70,59,"+ Wave",RUN_WAVE,0);
 int col=(width-16)/3;
 for(int i=0;i<3;i++)tile(v,10+col*i,51,col-4,38,v->accent,23);
 label(v,17,56,col-12,"Free / total frames",v->muted);
 value(v,17,70,col/2-8,st.free,v->ink);label(v,9+col/2,70,7,"/",v->muted);
 value(v,16+col/2,70,col/2-10,st.total,v->ink);
 label(v,col+17,56,col-14,"Timer ticks",v->muted);value(v,col+17,70,col-14,st.ticks,v->ink);
 const struct net_summary *n=&d->network;
 label(v,2*col+17,56,col-12,n->locked?"VPN lock":n->active?(n->intel?"Intel 82540EM":"VirtIO Net"):n->profile&&!n->blocked?"Idle":"Offline",v->accent);
 label(v,2*col+17,70,36,"Flows",v->muted);value(v,2*col+52,70,col-51,n->flows,v->ink);
 job_heading(v,w,15,47,"PID",JOB_SORT_PID);job_heading(v,w,63,width-284,"Client",JOB_SORT_NAME);
 job_heading(v,w,width-219,50,"Steps",JOB_SORT_STEPS);job_heading(v,w,width-165,53,"State",JOB_SORT_STATE);
 struct job_order order=job_order(w);
 if(!order.n){
  label(v,16,123,width-30,w->job_count?"No clients in this filter":"No background clients",v->ink);
  label(v,16,139,width-30,w->job_count?"Select All to show every client.":"Start Demo or Wave to draw in Paint.",v->muted);
 }
 int row=(h-132)/4;
 for(unsigned pos=0;pos<order.n;pos++){
  unsigned i=order.index[pos];
  const struct job_info *j=w->jobs+i;
  int y=108+(int)pos*row,mid=y+(row-10)/2;
  if(!v->p&&hit((struct wm_rect){9,y,width-122,row-1},v->x,v->y))v->command=JOB_ROW+i;
  if(j->pid==w->job_selected)tile(v,9,y,width-18,row-1,v->accent,38);
  else if(!(pos&1))tile(v,9,y,width-18,row-1,v->muted,17);
  value(v,15,mid,46,j->pid,v->ink);
  label(v,63,mid,width-284,j->name,v->ink);
  value(v,width-219,mid,49,j->steps,v->muted);
  label(v,width-165,mid,50,j->paused?"Paused":"Running",j->paused?0xffbc70:v->accent);
  button(v,width-111,y+1,49,row-3,j->paused?"Resume":"Pause",PAUSE_ROW+i,0);
  button(v,width-58,y+1,46,row-3,w->confirm==j->pid?"Confirm":"End",END_ROW+i,2);
 }
 if(w->confirm)footer(v,"Select Confirm on the same PID to end it. Click Processes to cancel.");
 else if(w->job_status==1)footer(v,"Client already exited. No other process was affected.");
 else{
  footer(v,"RX bytes");
  value(v,59,h-15,width/2-62,n->rx,v->ink);
  label(v,width/2,h-15,44,"TX bytes",v->muted);
  value(v,width/2+45,h-15,width/2-60,n->tx,v->ink);
 }
}

static void guard_panel(struct panel *v,const struct tools_state *t,const struct live_state *d){
 const struct guard_editor *g=&t->guard;
 int w=v->r.w,h=v->r.h;
 int x=tool(v,9,47,"Audit",g->editing?'p':0,!g->editing);
 tool(v,x,47,"Policy",g->editing?0:'p',g->editing);
 if(!g->editing){
  tool(v,w-111,46,"Prev",'k',0);tool(v,w-61,49,"Next",'j',0);
  label(v,17,55,50,"Event",v->muted);label(v,87,55,74,"Kind",v->muted);
  label(v,164,55,55,"Result",v->muted);label(v,227,55,w-240,"Detail",v->muted);
  if(!t->audit_count)label(v,17,84,w-28,"No audit events",v->muted);
  int y=69;
  for(unsigned i=t->audit_offset;i<t->audit_count&&y+16<=h-20;i++,y+=16){
   const struct audit_event *e=t->events+i;
   if(!(i&1))tile(v,10,y,w-20,16,v->muted,20);
   value(v,17,y+3,66,e->seq,v->ink);
   value(v,87,y+3,70,e->kind,v->muted);
   label(v,164,y+3,56,e->result<0?"Error":"OK",e->result<0?0xffaba0:v->accent);
   value(v,227,y+3,w-240,e->detail,v->ink);
  }
  footer(v,"Policy controls the maximum permissions for each app.");
  return;
 }
 tool(v,w-161,48,"Prev",'k',0);tool(v,w-109,44,"Next",'j',0);tool(v,w-61,50,"Reload",'r',0);
 label(v,14,54,w-28,tools_guard_path(g->app),v->accent);
 static const char *const labels[]={"Console","File resource","IPC","Scratch storage","Graphics","Network"};
 int col=(w-16)/2,row=(h-122)/3;
 if(g->valid)for(int i=0;i<6;i++){
  int x=10+i%2*col,y=70+i/2*row;
  tile(v,x,y,col-4,row-4,v->muted,26);
  label(v,x+9,y+(row-14)/2,col-53,labels[i],v->ink);
  if(v->p)switch_control(v->p,v->r.x+x+col-39,v->r.y+y+(row-19)/2,!!(g->draft&tools_guard_bit(i)));
  else if(hit((struct wm_rect){x,y,col-4,row-4},v->x,v->y))v->command='1'+i;
 }
 button(v,10,h-48,70,20,"Apply",'a',g->valid&&g->draft!=g->actual);
 label(v,90,h-42,w-180,"Limit only. No automatic grants.",v->muted);
 button(v,w-79,h-48,69,20,"Deny all",'0',2);
 footer(v,d->denied?"Administrator required. Use su in Terminal.":g->status==2?"Policy changed. Reload first.":!g->valid?"Policy unavailable. Reload to try again.":g->status==1?"Policy applied":g->draft!=g->actual?"Unsaved changes. Apply to confirm or Reload to discard.":"Current permission limits");
}

#include "files.inc"
#include "catalog.inc"
static void files_panel(struct panel *v,const struct wm_state *wm,const struct live_state *d,unsigned id){
 const struct tools_state *t=&wm->tools;
 const struct file_browser *b=&wm->browser;
 if(id==TOOL_RAM&&b->edit){file_dialog(v,b);return;}
 if(id==TOOL_RAM&&t->browsing){directory_panel(v,t);return;}
 int w=v->r.w,h=v->r.h;
 if(id==4){
  if(wm->apps){apps_panel(v,wm,d);return;}
  int x=tool(v,9,83,"welcome.txt",'1',!d->file);
  x=tool(v,x,81,"pattern.bin",'2',d->file==1);
  x=tool(v,x,48,"/bin",'3',d->file==2);
  tool(v,x,54,"Apps",APP_OPEN,1);
  tool(v,w-88,78,"RAM files",OPEN_APP+TOOL_RAM,0);
  tile(v,10,52,w-20,h-78,v->muted,15);
  if(v->p)lines(v->p,d->files_text,v->r.x+19,v->r.y+61,(w-38)/6,(h-90)/11);
  footer(v,"Live volume   /   EXT4   /   Read only");
  return;
 }
 int x=tool(v,9,55,"Prev file",'k',0);
 x=tool(v,x,55,"Next file",'j',0);
 if(id==TOOL_HEX){
  x=tool(v,x,42,"- 8",'p',0);tool(v,x,42,"+ 8",'n',0);
  tool(v,w-82,72,"RAM files",OPEN_APP+TOOL_RAM,0);
 }else{
  x=tool(v,x,42,"Open",FILE_OPEN,1);
  x=tool(v,x,44,"New",FILE_NEW,0);
  x=tool(v,x,52,"Folders",DIR_SHOW,t->folder[0]?3:0);
  if(w>=435)tool(v,x,63,"Live files",OPEN_APP+4,0);
  tool(v,w-69,59,"Trash",FILE_RESTORE,b->count?3:0);
 }
 if(!t->count){
  label(v,17,70,w-34,t->folder[0]?"Folder is empty. Choose New or All files.":"Nothing saved in RAM yet.",v->ink);
  button(v,17,90,81,22,"Notepad++",OPEN_APP+1,0);
  button(v,104,90,81,22,"Open Paint",OPEN_APP+TOOL_PAINT,0);
  footer(v,b->status?file_notice(b):"Files in memory are temporary.");
  return;
 }
 if(id==TOOL_RAM){
  unsigned rows=(h-92)/21,first=t->selected>=rows?t->selected-rows+1:0;
  label(v,18,55,54,"Name",v->muted);
  button(v,w-269,49,61,17,"Inspect",FILE_INSPECT,0);
  button(v,w-205,49,58,17,"Edit text",ED_FROM_FILES,0);
  button(v,w-144,49,57,17,"Hex view",OPEN_APP+TOOL_HEX,0);
  label(v,w-74,55,60,"Bytes",v->muted);
  for(unsigned i=first;i<t->count&&i-first<rows;i++){
   int y=69+21*(int)(i-first);
   tile(v,9,y,w-18,20,t->selected==i?v->accent:v->muted,t->selected==i?54:15);
   label(v,18,y+5,w-105,t->names[i],t->selected==i?v->accent:v->ink);
   value(v,w-74,y+5,61,t->sizes[i],v->ink);
   if(hit((struct wm_rect){9,y,w-18,20},v->x,v->y))v->command=PICK_FILE+i;
  }
  if(t->folder[0]&&!b->status){
   footer(v,"");label(v,14,h-15,37,"Folder",v->muted);label(v,55,h-15,w-76,t->folder,v->accent);
  }else footer(v,file_notice(b));
 }else if(v->p){
  static const char digits[]="0123456789ABCDEF";
  label(v,17,55,w-100,t->names[t->selected],v->accent);value(v,w-74,55,61,t->length,v->ink);
  for(int y=74;y+12<=h-21;y+=12){
   size_t off=t->offset+8*((y-74)/12);
   if(off>=t->length)break;
   char b[48];int k=0;
   for(int z=3;z>=0;z--)b[k++]=digits[(off>>(z*4))&15];
   for(unsigned j=0;j<8;j++){
    int exists=off+j<t->length;unsigned c=exists?t->bytes[off+j]:0;
    b[k++]=' ';b[k++]=exists?digits[c>>4]:' ';b[k++]=exists?digits[c&15]:' ';
    b[31+j]=!exists?' ':c>=32&&c<127?(char)c:'.';
   }
   b[28]=b[29]=b[30]=' ';b[39]=0;
   if(!((y-74)%24))tile(v,10,y-1,w-20,12,v->muted,18);
   text(v->p,v->r.x+18,v->r.y+y,b,39,v->ink);
  }
  footer(v,"Offset           00   01   02   03   04   05   06   07             ASCII");
 }
}

static void stage_panel(struct panel *v,const struct wm_state *w){
 int width=v->r.w;const struct package *pkg=&w->pkg;
 tool(v,9,65,"Back",STAGE_CANCEL,0);
 label(v,85,31,width-100,"Unpack to a new RAM folder",v->accent);
 size_t bytes=0;unsigned oversized=0;
 for(unsigned i=0;i<pkg->count;i++){
  bytes+=pkg->items[i].size;
  if(pkg->items[i].size>RAMFS_BYTES)oversized++;
 }
 label(v,14,55,62,pkg->format,v->ink);value(v,84,55,25,pkg->count,v->accent);
 label(v,105,55,33,"files",v->muted);value(v,145,55,73,bytes,v->accent);
 label(v,218,55,109,"bytes in total",v->muted);
 label(v,14,74,width-28,"Folder name    /    Delete clears the field",v->muted);
 tile(v,12,89,width-24,23,v->accent,31);
 label(v,20,96,width-40,w->stage_len?w->stage_dir:"Type a name",v->ink);
 label(v,14,121,width-27,oversized?"File too large for RAM. Limit is 8192 bytes.":"Data only. Publisher unverified. No scripts or launch.",oversized?0xffab94:v->muted);
 if(w->stage_result==STAGE_OK||w->stage_result==STAGE_CHANGED){
  button(v,13,142,107,23,w->stage_confirm?"Confirm undo":"Undo unpack",STAGE_REVERT,2);
  button(v,125,142,84,23,"View files",STAGE_FILES,0);
 }else if(!oversized&&w->stage_len)button(v,13,142,103,23,"Unpack all",STAGE_RUN,1);
 footer(v,w->stage_confirm?"Remove only if every file is unchanged.":w->stage_note?w->stage_note:"The previous undo record is replaced on success.");
}
static void inspection_panel(struct panel *v,const struct wm_state *w){
 const struct package *pkg=&w->pkg;
 int width=v->r.w,h=v->r.h;
 tool(v,9,65,"Back",'b',0);
 label(v,85,31,width-100,pkg->format,v->accent);
 label(v,16,54,width-(pkg->archive?124:28),pkg->info,v->ink);
 if(pkg->archive&&pkg->count)button(v,width-103,49,93,18,"Unpack folder",STAGE_SHOW,0);
 if(pkg->count){
  tool(v,width-191,44,"Prev",'k',0);tool(v,width-143,44,"Next",'j',0);
  tool(v,width-95,85,"Extract to RAM",'e',1);
  unsigned rows=(h-99)/19,first=pkg->selected>=rows?pkg->selected-rows+1:0;
  for(unsigned i=first;i<pkg->count&&i-first<rows;i++){
   int y=73+19*(i-first);
   tile(v,9,y,width-18,18,v->accent,i==pkg->selected?60:14);
   value(v,16,y+4,18,i+1,v->muted);
   label(v,39,y+4,width-121,pkg->items[i].name,v->ink);
   value(v,width-77,y+4,65,pkg->items[i].size,v->muted);
   if(hit((struct wm_rect){9,y,width-18,18},v->x,v->y))v->command=500+i;
  }
 }
 footer(v,w->export_status==1?"Saved extracted.bin to RAM. Open it in Hex view.":
  w->export_status==2?"Check CRC, 8 KiB limit and whether extracted.bin exists.":"Inspection only. No installation, scripts or automatic launch.");
}

#include "studio.inc"
static void paint_panel(struct panel *v,const struct tools_state *t){
 int w=v->r.w;
 const char *const buttons[]={"Save","Load","Clear","Demo","Wave","Stop"};
 int x=9;
 for(int i=0;i<6;i++)x=tool(v,x,41,buttons[i],"SLcGBX"[i],i==5?2:0);
 tool(v,w-63,54,"Monitor",OPEN_APP+3,0);
 button(v,266,151,73,23,"T   Studio",ART_STUDIO,1);
 if(!v->p)return;
 tile(v,9,54,246,126,v->muted,88);
 for(unsigned y=0;y<PAINT_H;y++)for(unsigned x=0;x<PAINT_W;x++)
  rect(v->p,v->r.x+12+10*x,v->r.y+57+10*y,10,10,tools_color(t->canvas[y*PAINT_W+x]));
 rect(v->p,v->r.x+12+10*t->px,v->r.y+57+10*t->py,10,1,0xffffff);
 label(v,267,59,w-273,"Ink",v->muted);
 for(int i=0;i<6;i++){
  int x=266+i%3*24,y=76+i/3*24;
  tile(v,x,y,21,21,t->ink==(unsigned)i?v->ink:v->muted,t->ink==(unsigned)i?256:38);
  tile(v,x+2,y+2,17,17,tools_color(i),256);
 }
 label(v,267,137,w-274,"24 x 12",v->ink);

 static const char *const status[]={"Drag to paint","Saved to RAM","Loaded from RAM","File or client error","Frame complete","Client active","Client stopped"};
 label(v,14,185,235,status[t->status<=6?t->status:0],v->accent);
 footer(v,"0-5   Ink       WASD   Move       Space   Draw       G / B   Run       X   Stop");
}
#include "notepad.inc"
#include "calculator.inc"

static int panel_layout(struct painter *p,const struct wm_state *w,const struct live_state *d,
                        struct live_stats st,unsigned id,struct wm_rect r,int mx,int my){
 struct panel v={.p=p,.r=r,.x=mx,.y=my};
 if(p){
  v.ink=ui_ink(p->p);v.muted=ui_muted(p->p);v.accent=p->p->accent;
  ui_fill(p,r.x+1,r.y+23,r.w-2,24,0,p->p->panel,165);
  ui_fill(p,r.x+1,r.y+47,r.w-2,1,0,p->p->edge,95);
 }
 if(id==0){
  int x=tool(&v,9,31,"A-",SMALLER,0);
  x=tool(&v,x,31,"A+",LARGER,0);
  x=tool(&v,x,62,"Monitor",OPEN_APP+3,0);
  x=tool(&v,x,60,"Settings",OPEN_APP+TOOL_SETTINGS,0);
  tool(&v,r.w-71,62,"Shortcuts",HELP,w->help);
  if(p){
   if(w->help){
    const char *const hints[]={"Tab       Next app       Esc       Terminal","ps        List active clients","monitor   Open the process manager","pause PID     resume PID     kill PID","settings      Display and network","su        Administrator shell","help      All commands"};
    for(int i=0;i<7;i++)text(p,r.x+18,r.y+60+i*15,hints[i],50,i?v.ink:v.accent);
   }else ui_console(p,d,r.x+14,r.y+55,r.w-28,r.h-76,w->tools.font_size);
   footer(&v,w->help?"Click Shortcuts again or type to return to the shell.":d->admin?"Administrator    /    exit to drop privileges":"Swamp Shell    /    Tab next app     Esc terminal");
  }
 }else if(id==1)notes_panel(&v,w);
 else if(id==2)calculator(&v,w,d);
 else if(id==3)monitor_panel(&v,w,d,st);
 else if(id==TOOL_RAM&&w->inspecting&&w->staging)stage_panel(&v,w);
 else if(id==TOOL_RAM&&w->inspecting)inspection_panel(&v,w);
 else if(id<=TOOL_HEX)files_panel(&v,w,d,id);
 else if(id==TOOL_PAINT&&w->art.enabled)studio_panel(&v,&w->art);
 else if(id==TOOL_PAINT)paint_panel(&v,&w->tools);
 else if(id==TOOL_GUARD)guard_panel(&v,&w->tools,d);
 return v.command;
}

static void panel_click(struct wm_state *w,struct live_state *d,unsigned id,struct wm_rect r,int x,int y){
 if(id==1&&editor_click(w,d,x,y,0))return;
 if(id==TOOL_PAINT&&w->art.enabled){
  if(art_pointer(w,x,y,1))return;
 }else if(id==TOOL_PAINT){
  if(x>=12&&x<252&&y>=57&&y<177){
   w->brush=1;tools_paint_at(&w->tools,(x-12)/10,(y-57)/10);
   return;
  }
  for(unsigned i=0;i<6;i++)if(hit((struct wm_rect){266+i%3*24,76+i/3*24,21,21},x,y)){
   w->tools.ink=i;return;
  }
 }
 int cmd=panel_layout(0,w,d,(struct live_stats){0},id,r,x,y);
 panel_command(w,d,cmd);
}
static void panel_command(struct wm_state *w,struct live_state *d,int cmd){
 if(!cmd)return;
 if(cmd==APP_OPEN||cmd==APP_BACK||cmd==APP_CANCEL||(cmd>=APP_ROW&&cmd<APP_ROW+(int)CATALOG_COUNT)){
  w->apps=cmd!=APP_BACK;w->app_note=0;w->app_result=-1;w->app_confirm=0;
  if(cmd>=APP_ROW)w->app_row=cmd-APP_ROW;
  return;
 }
 if(cmd==APP_ACCEPT){
  if(w->app_confirm)w->action=APP_ACTION+w->app_confirm-1;
  w->app_confirm=0;return;
 }
 if(cmd>=APP_ACTION&&cmd<=APP_ACTION+CA_RUN){
  int op=cmd-APP_ACTION;w->app_confirm=0;w->app_note=0;w->app_result=-1;
  if(!d->admin&&op!=CA_RUN&&op!=CA_VERIFY){w->app_note="Use su in Terminal to make changes.";return;}
  if(op==CA_REMOVE||op==CA_GRANT||op==CA_UPDATE||op==CA_ADD||op==CA_ROLLBACK)
   w->app_confirm=op+1;
  else w->action=cmd;
  return;
 }
 if(cmd==COPY_CALC||cmd==PASTE_CALC){
  wm_key(w,d,cmd==COPY_CALC?KEY_CTRL('c'):KEY_CTRL('v'));return;
 }
 if(cmd==DIR_SHOW||cmd==DIR_ALL||cmd==DIR_BACK||(cmd>=DIR_OPEN&&cmd<DIR_OPEN+RAMFS_DIRS)){
  struct tools_state *t=&w->tools;
  if(cmd==DIR_SHOW)t->browsing=1;
  else if(cmd==DIR_BACK)t->browsing=0;
  else if(cmd==DIR_ALL)tools_directory(t,"");
  else if((unsigned)(cmd-DIR_OPEN)<t->dir_count){
   t->directory=cmd-DIR_OPEN;tools_directory(t,t->directories[t->directory]);
  }
  w->browser.status=w->last_file=0;return;
 }
 if(cmd==FILE_INSPECT){if(w->tools.count)w->action=PKG_INSPECT;return;}
 if(cmd>=FILE_NEW&&cmd<FILE_LAST){
  if(cmd==FILE_OPEN){if(w->tools.count)w->action=FILE_OPEN;}
  else if(cmd==FILE_RENAME||cmd==FILE_COPY||cmd==FILE_TRASH)w->action=cmd;
  else if(cmd<FILE_OPEN)files_begin(&w->browser,&w->tools,cmd);
  else w->action=files_key(&w->browser,cmd);
  return;
 }
 if(cmd>=JOB_SORT_PID&&cmd<JOB_ROW+(int)JOB_LIMIT){process_command(w,cmd);return;}
 if(cmd>=ART_STUDIO&&cmd<ART_LAST){
  w->action=art_input(&w->art,cmd);w->brush=0;return;
 }
 if(cmd==ED_FROM_FILES){
  if(w->tools.selected<w->tools.count){wm_open(w,1);w->action=22;}
  return;
 }
 if(cmd>=ED_FIND&&cmd<=ED_OPEN_PATH){edit_command(w,d,cmd);return;}
 if(cmd>=CALC_NORMAL){calc_input(&w->calc,d,cmd);return;}
 if(cmd>=500&&(unsigned)(cmd-500)<w->pkg.count){w->pkg.selected=cmd-500;w->export_status=0;return;}
 if(cmd<256){wm_key(w,d,cmd);return;}
 if(cmd<OPEN_APP+WM_COUNT)wm_open(w,cmd-OPEN_APP);
 else if(cmd>=HIDE_APP&&cmd<HIDE_APP+WM_COUNT)wm_minimize(w,cmd-HIDE_APP);
 else if(cmd>=CLOSE_APP&&cmd<CLOSE_APP+WM_COUNT)wm_close(w,cmd-CLOSE_APP);
 else if(cmd>=PICK_FILE&&cmd<PICK_FILE+RAMFS_FILES){
  unsigned index=cmd-PICK_FILE;
  if(index<w->tools.count){
   if(w->opts.val[FILE_SINGLE_CLICK]||(w->pointer_tick&&w->last_file==index+1&&w->pointer_tick-w->last_file_tick<=40)){
    w->action=FILE_OPEN;w->last_file=0;
   }else{w->last_file=index+1;w->last_file_tick=w->pointer_tick;}
   w->tools.selected=index;w->tools.offset=0;w->browser.status=0;
  }
 }else if(cmd>=PAUSE_ROW&&cmd<END_ROW+(int)JOB_LIMIT){
  int end=cmd>=END_ROW;
  unsigned i=cmd-(end?END_ROW:PAUSE_ROW);
  if(i>=w->job_count)return;
  job_select(w,w->jobs[i].pid,0);
  process_command(w,end?JOB_STOP:JOB_TOGGLE);
 }else switch(cmd){
  case STAGE_SHOW:
   if(w->pkg.count&&w->pkg.archive){
    w->staging=1;w->stage_confirm=0;
    if(!w->stage_len){
     const char *name="unpacked";
     while(*name)w->stage_dir[w->stage_len++]=*name++;
     w->stage_dir[w->stage_len]=0;
    }
   }
   break;
  case STAGE_RUN:
   if(w->stage_len&&w->stage_result!=STAGE_OK&&w->stage_result!=STAGE_CHANGED)w->action=PKG_STAGE;
   w->stage_confirm=0;break;
  case STAGE_REVERT:
   if(w->stage_confirm){w->action=PKG_UNDO;w->stage_confirm=0;}
   else w->stage_confirm=1;
   break;
  case STAGE_FILES:tools_directory(&w->tools,w->stage_dir);w->inspecting=0;w->tools.offset=0;w->staging=w->stage_confirm=0;break;
  case STAGE_CANCEL:w->staging=w->stage_confirm=0;break;
  case HELP:w->help^=1;break;
  case SMALLER:case LARGER:tools_key(&w->tools,TOOL_SETTINGS,cmd==SMALLER?'-':'+');break;
  case NOTE_SAVE:w->action=w->editor.field==ED_AS?20:1;break;
  case NOTE_LOAD:w->action=2;break;
  case CLEAR_CALC:calc_input(&w->calc,d,CALC_CLEAR);break;
  case SHOW_JOBS:case SHOW_WINDOWS:wm_key(w,d,cmd==SHOW_JOBS?'p':'w');break;
  case RUN_DEMO:case RUN_WAVE:wm_key(w,d,cmd==RUN_DEMO?'g':'b');break;
 }
}
