/* One layout for drawing and hit testing. Coordinates stay in window units
 * until the renderer maps them to the selected fractional desktop scale. */
struct panel {
 struct painter *p;
 struct wm_rect r;
 int x,y,command;
 uint32_t ink,muted,accent;
};
enum { OPEN_APP=256, HIDE_APP=270, CLOSE_APP=285, PICK_FILE=300,
       PAUSE_ROW=400, END_ROW=410, HELP=420, SMALLER, LARGER, NOTE_SAVE,
       NOTE_LOAD, CLEAR_CALC, SHOW_JOBS, SHOW_WINDOWS, RUN_DEMO, RUN_WAVE };
static void tile(struct panel *v,int x,int y,int w,int h,uint32_t color,unsigned alpha){
 if(v->p)ui_fill(v->p,v->r.x+x,v->r.y+y,w,h,7,color,alpha);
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

static void monitor_panel(struct panel *v,const struct wm_state *w,const struct live_state *d,struct live_stats st){
 int width=v->r.w,h=v->r.h;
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
 label(v,15,95,36,"PID",v->muted);label(v,63,95,72,"Client",v->muted);
 label(v,width-219,95,50,"Steps",v->muted);label(v,width-165,95,57,"State",v->muted);
 if(!w->job_count){
  label(v,16,123,width-30,"No background clients",v->ink);
  label(v,16,139,width-30,"Start Demo or Wave to draw in Paint.",v->muted);
 }
 int row=(h-132)/4;
 for(unsigned i=0;i<w->job_count&&i<JOB_LIMIT;i++){
  const struct job_info *j=w->jobs+i;
  int y=108+(int)i*row,mid=y+(row-10)/2;
  if(!(i&1))tile(v,9,y,width-18,row-1,v->muted,17);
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

static void files_panel(struct panel *v,const struct tools_state *t,const struct live_state *d,unsigned id){
 int w=v->r.w,h=v->r.h;
 if(id==4){
  int x=tool(v,9,83,"welcome.txt",'1',!d->file);
  x=tool(v,x,81,"pattern.bin",'2',d->file==1);
  tool(v,x,48,"/bin",'3',d->file==2);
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
  tool(v,x,59,"Inspect",13,0);
  tool(v,w-157,71,"Live files",OPEN_APP+4,0);
  tool(v,w-82,72,"Hex view",OPEN_APP+TOOL_HEX,1);
 }
 if(!t->count){
  label(v,17,70,w-34,"Nothing saved in RAM yet.",v->ink);
  button(v,17,90,81,22,"Open Notes",OPEN_APP+1,0);
  button(v,104,90,81,22,"Open Paint",OPEN_APP+TOOL_PAINT,0);
  footer(v,"Files in memory are temporary.");
  return;
 }
 if(id==TOOL_RAM){
  unsigned rows=(h-92)/21,first=t->selected>=rows?t->selected-rows+1:0;
  label(v,18,55,90,"Name",v->muted);label(v,w-74,55,60,"Bytes",v->muted);
  for(unsigned i=first;i<t->count&&i-first<rows;i++){
   int y=69+21*(int)(i-first);
   tile(v,9,y,w-18,20,t->selected==i?v->accent:v->muted,t->selected==i?54:15);
   label(v,18,y+5,w-105,t->names[i],t->selected==i?v->accent:v->ink);
   value(v,w-74,y+5,61,t->sizes[i],v->ink);
   if(hit((struct wm_rect){9,y,w-18,20},v->x,v->y))v->command=PICK_FILE+i;
  }
  footer(v,"Select a file, then open Hex view. RAM files disappear at reboot.");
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

static void inspection_panel(struct panel *v,const struct wm_state *w){
 const struct package *pkg=&w->pkg;
 int width=v->r.w,h=v->r.h;
 tool(v,9,65,"Back",'b',0);
 label(v,85,31,width-100,pkg->format,v->accent);
 label(v,16,54,width-28,pkg->info,v->ink);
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

static void paint_panel(struct panel *v,const struct tools_state *t){
 int w=v->r.w;
 const char *const buttons[]={"Save","Load","Clear","Demo","Wave","Stop"};
 int x=9;
 for(int i=0;i<6;i++)x=tool(v,x,41,buttons[i],"SLcGBX"[i],i==5?2:0);
 tool(v,w-63,54,"Monitor",OPEN_APP+3,0);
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
 label(v,267,153,w-274,"RAM",v->muted);
 static const char *const status[]={"Drag to paint","Saved to RAM","Loaded from RAM","File or client error","Frame complete","Client active","Client stopped"};
 label(v,14,185,235,status[t->status<=6?t->status:0],v->accent);
 footer(v,"0-5   Ink       WASD   Move       Space   Draw       G / B   Run       X   Stop");
}
static void notes_panel(struct panel *v,const struct wm_state *w,const struct live_state *d){
 int width=v->r.w,h=v->r.h;
 tool(v,9,46,"Save",NOTE_SAVE,1);tool(v,59,46,"Load",NOTE_LOAD,0);
 tool(v,width-85,75,"RAM files",OPEN_APP+TOOL_RAM,0);
 label(v,118,31,width-211,"notes.txt",v->muted);
 if(!v->p)return;
 tile(v,10,52,width-20,h-78,v->muted,15);
 unsigned cols=clamp((width-42)/6,1,100),row=0,col=0;
 int rows=(h-92)/12;
 for(unsigned i=0;i<d->note_len;i++)
  if(d->note[i]=='\n'||++col==cols){row++;col=0;}
 int y=61-(row>=(unsigned)rows?((int)row-rows+1)*12:0);
 char line[102];col=0;
 for(unsigned i=0;i<=d->note_len;i++){
  char ch=d->note[i];
  if(ch&&ch!='\n')line[col++]=ch;
  if(!ch||ch=='\n'||col==cols){
   if(y>=61){
    line[col]=0;
    ui_label(v->p,v->r.x+18,v->r.y+y,width-36,line,UI_MONO,16,v->ink,0);
    if(!ch&&w->focus==1)rect(v->p,v->r.x+18+2*(int)col*((24*v->p->z+5)/10)/v->p->z,v->r.y+y,1,10,v->accent);
   }
   col=0;y+=12;
  }
 }
 footer(v,w->note_status==1?"Saved to RAM":w->note_status==2?"Loaded from RAM":w->note_status==3?"Could not read or write notes.txt":d->note_len==512?"Note full":d->note_len?"Editing in memory":"Start typing here");
 value(v,width-79,h-15,23,d->note_len,v->ink);label(v,width-57,h-15,40,"/ 512",v->muted);
}
static void calculator(struct panel *v,const struct live_state *d){
 int w=v->r.w,h=v->r.h;
 tool(v,9,55,"Clear",CLEAR_CALC,0);tool(v,68,72,"Backspace",8,0);
 label(v,w-121,31,110,"Integer arithmetic",v->muted);
 tile(v,10,51,w-20,38,v->accent,23);
 label(v,20,55,w-40,d->expr_len?d->expr:"Enter a calculation",d->expr_len?v->ink:v->muted);
 if(v->p)ui_label(v->p,v->r.x+20,v->r.y+68,w-40,d->answer[0]=='E'?"Invalid expression":d->answer[0]?d->answer:"0",UI_TITLE,24,v->accent,0);
 int dx=(w-16)/4,dy=(h-117)/4;
 for(int i=0;i<16;i++){
  char key[]={"789/456*123-0= +"[i],0};
  if(i==14)continue;
  button(v,10+i%4*dx,94+i/4*dy,(i==13?2:1)*dx-4,dy-3,key,i==13?10:key[0],i==13);
 }
 footer(v,"Up to 9 digits per number. Division discards the remainder.");
}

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
 }else if(id==1)notes_panel(&v,w,d);
 else if(id==2)calculator(&v,d);
 else if(id==3)monitor_panel(&v,w,d,st);
 else if(id==TOOL_RAM&&w->inspecting)inspection_panel(&v,w);
 else if(id<=TOOL_HEX)files_panel(&v,&w->tools,d,id);
 else if(id==TOOL_PAINT)paint_panel(&v,&w->tools);
 else if(id==TOOL_GUARD)guard_panel(&v,&w->tools,d);
 return v.command;
}

static void panel_click(struct wm_state *w,struct live_state *d,unsigned id,struct wm_rect r,int x,int y){
 if(id==TOOL_PAINT){
  if(x>=12&&x<252&&y>=57&&y<177){
   w->brush=1;tools_paint_at(&w->tools,(x-12)/10,(y-57)/10);
   return;
  }
  for(unsigned i=0;i<6;i++)if(hit((struct wm_rect){266+i%3*24,76+i/3*24,21,21},x,y)){
   w->tools.ink=i;return;
  }
 }
 int cmd=panel_layout(0,w,d,(struct live_stats){0},id,r,x,y);
 if(!cmd)return;
 if(cmd>=500&&(unsigned)(cmd-500)<w->pkg.count){w->pkg.selected=cmd-500;w->export_status=0;return;}
 if(cmd<256){wm_key(w,d,cmd);return;}
 if(cmd<OPEN_APP+WM_COUNT)wm_open(w,cmd-OPEN_APP);
 else if(cmd>=HIDE_APP&&cmd<HIDE_APP+WM_COUNT)wm_minimize(w,cmd-HIDE_APP);
 else if(cmd>=CLOSE_APP&&cmd<CLOSE_APP+WM_COUNT)wm_close(w,cmd-CLOSE_APP);
 else if(cmd>=PICK_FILE&&cmd<PICK_FILE+RAMFS_FILES){
  w->tools.selected=cmd-PICK_FILE;w->tools.offset=0;
 }else if(cmd>=PAUSE_ROW&&cmd<END_ROW+(int)JOB_LIMIT){
  int end=cmd>=END_ROW;
  unsigned i=cmd-(end?END_ROW:PAUSE_ROW);
  if(i>=w->job_count)return;
  struct job_info *job=w->jobs+i;
  if(end&&w->confirm!=job->pid){w->confirm=job->pid;return;}
  w->target=job->pid;
  w->action=end?JOB_END:job->paused?JOB_RESUME:JOB_PAUSE;
  w->confirm=0;
 }else switch(cmd){
  case HELP:w->help^=1;break;
  case SMALLER:case LARGER:tools_key(&w->tools,TOOL_SETTINGS,cmd==SMALLER?'-':'+');break;
  case NOTE_SAVE:case NOTE_LOAD:w->action=cmd==NOTE_SAVE?1:2;break;
  case CLEAR_CALC:d->expr[0]=d->answer[0]=0;d->expr_len=0;break;
  case SHOW_JOBS:case SHOW_WINDOWS:wm_key(w,d,cmd==SHOW_JOBS?'p':'w');break;
  case RUN_DEMO:case RUN_WAVE:wm_key(w,d,cmd==RUN_DEMO?'g':'b');break;
 }
}
