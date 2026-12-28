struct editor_view {unsigned line,col,top,left,rows,cols;int y;};
static struct editor_view editor_view(const struct editor *e,struct wm_rect r){
 struct editor_view view={.y=e->field?96:72};
 editor_coord(editor_buffer(e),&view.line,&view.col);
 view.cols=clamp((r.w-52)/6,1,700);view.rows=clamp((r.h-23-view.y)/12,1,350);
 view.top=view.line>=view.rows?view.line-view.rows+1:0;
 view.left=view.col>=view.cols?view.col-view.cols+1:0;
 return view;
}
static int editor_click(struct wm_state *w,struct live_state *d,int x,int y,int extend){
 struct wm_rect r=w->windows[1].rect;
 struct editor_view view=editor_view(&w->editor,r);
 if(!extend&&(x<8||x>=r.w-8||y<view.y-2||y>=r.h-21))return 0;
 int row=clamp((y-view.y+2)/12,0,view.rows-1);
 int col=clamp((x-38)/6,0,view.cols-1);
 if(extend&&y<view.y-2&&view.top)row=-1;
 if(extend&&y>=r.h-21)row=view.rows;
 if(extend&&x<40&&view.left)col=-1;
 if(extend&&x>=r.w-10)col=view.cols;
 editor_point(&w->editor,view.top+row,view.left+col,extend);
 editor_mirror(&w->editor,d->note,&d->note_len);w->selecting=1;return 1;
}
static int identifier(int c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||(c>='0'&&c<='9');}
static uint32_t token_color(const struct panel *v,const char *s,unsigned language,unsigned *span){
 *span=1;
 if(!language)return v->ink;
 if((s[0]=='/'&&s[1]=='/'&&language!=3&&language!=9)||
    (s[0]=='#'&&(language==3||language==9))||(s[0]==';'&&language==7)||
    (s[0]=='-'&&s[1]=='-'&&language==6)){
  *span=RAMFS_BYTES+1;return v->muted;
 }
 if(*s=='"'||*s=='\''){
  unsigned n=1;
  while(s[n]&&s[n]!='\n'&&s[n]!='\r'){
   char c=s[n++];if(c==s[0])break;
   if(c=='\\'&&s[n]&&s[n]!='\n'&&s[n]!='\r')n++;
  }
  *span=n;return 0xf6c192;
 }
 if(identifier(*s)){
  unsigned n=1;while(identifier(s[n]))n++;
  *span=n;
  if(*s>='0'&&*s<='9')return 0xd6acfe;
  if(npp_keyword(language,s,n))return v->accent;
  if(s[n]=='(')return 0x7fceff;
 }
 return v->ink;
}
static void edit_field(struct panel *v,int left,int width,const char *s,const char *empty,int action,int selected){
 button(v,left,71,width,19,"",action,selected?3:0);
 unsigned n=0;while(s[n])n++;
 unsigned cells=(width-12)/6;
 const char *start=s+(n>cells?n-cells:0);
 label(v,left+5,76,width-10,n?start:empty,n?v->ink:v->muted);
 if(selected)tile(v,left+1,88,width-2,2,v->accent,255);
}
static void notes_panel(struct panel *v,const struct wm_state *w){
 const struct editor *e=&w->editor;
 const struct document *d=&e->tabs[e->tab];const struct ed_buffer *b=editor_buffer(e);
 int width=v->r.w,h=v->r.h;
 tool(v,9,46,"Save",NOTE_SAVE,1);tool(v,59,46,"Load",NOTE_LOAD,0);
 int t=tool(v,109,47,"Save as",ED_AS,e->field==ED_AS?3:0);
 t=tool(v,t,37,"Undo",ED_UNDO,d->undo?3:0);t=tool(v,t,37,"Redo",ED_REDO,d->redo?3:0);
 t=tool(v,t,38,"Find",ED_FIND,e->field==ED_FIND||e->field==ED_REPLACE?3:0);
 if(width>=410)tool(v,t,43,"Indent",ED_INDENT,0);
 tool(v,width-68,59,"RAM files",OPEN_APP+TOOL_RAM,0);
 static const char *languages[]={"Text","C++","C","Python","JS","Rust","Lua","Asm","JSON","Shell"};
 int tab=(width-83)/ED_TABS;
 for(unsigned i=0;i<ED_TABS;i++){
  const struct document *doc=e->tabs+i;int left=9+i*tab;
  button(v,left,49,tab-3,18,doc->path,ED_TAB+i,i==e->tab?3:0);
  if(doc->versions[doc->index].revision!=doc->saved)tile(v,left+2,51,3,14,0xffbb75,255);
 }
 button(v,width-70,49,61,18,languages[d->language],ED_LANGUAGE,0);
 if(e->field==ED_AS||e->field==ED_OPEN_PATH){
  edit_field(v,9,width-129,e->name,"RAM path",ED_NAME,1);
  button(v,width-116,71,69,19,e->field==ED_AS?"Save as":"Open",ED_ACCEPT,1);
 }else if(e->field){
  int cell=(width-176)/2;
  edit_field(v,9,cell,e->find,"Find",ED_FIND,e->field==ED_FIND);
  edit_field(v,13+cell,cell,e->replace,"Replace",ED_REPLACE,e->field==ED_REPLACE);
  int x=17+2*cell;
  button(v,x,71,23,19,"Aa",ED_CASE,e->sensitive?1:0);
  button(v,x+26,71,32,19,"Next",ED_NEXT,0);button(v,x+61,71,31,19,"Once",ED_ONCE,0);
  button(v,x+95,71,30,19,"All",ED_ALL,0);
 }
 if(e->field)button(v,width-30,71,21,19,"x",ED_CANCEL,0);
 if(!v->p)return;
 struct editor_view view=editor_view(e,v->r);
 unsigned start=editor_line(b,view.top);
 unsigned low=b->cursor<b->anchor?b->cursor:b->anchor,high=b->cursor+b->anchor-low;
 if(w->opts.val[ED_NUMBERS])tile(v,8,view.y-2,28,h-view.y-20,v->muted,26);
 for(unsigned row=0;row<view.rows;row++){
  int y=view.y+(int)row*12;
  if(row+view.top==view.line)tile(v,37,y-1,width-46,12,v->accent,18);
  if(w->opts.val[ED_NUMBERS])value(v,11,y,26,row+view.top+1,row+view.top==view.line?v->accent:v->muted);
  unsigned col=0,until=0;uint32_t color=v->ink;
  while(start<b->len&&b->data[start]!='\n'&&b->data[start]!='\r'){
   unsigned next=npp_next(b->data,start,b->len);
   unsigned stop=b->data[start]=='\t'?(col+4)&~3u:col+1;
   if(col<view.left+view.cols){
    if(start>=until){
     unsigned span;color=token_color(v,b->data+start,d->language,&span);until=start+span;
    }
    if(stop>view.left){
     int x=40+6*((int)col-(int)view.left);
     if(start>=low&&start<high){
      int a=clamp(x,40,width-9),z=clamp(x+6*(stop-col),40,width-9);
      tile(v,a,y-1,z-a,12,v->accent,82);
     }
     if(b->data[start]!='\t'&&b->data[start]!=' '){
      char glyph[5]={0};
      for(unsigned j=start;j<next;j++)glyph[j-start]=b->data[j];
      ui_label(v->p,v->r.x+x,v->r.y+y,7,glyph,UI_MONO,16,color,0);
     }
    }
   }
   col=stop;start=next;
  }
  if(row+view.top==view.line&&w->focus==1&&!e->field)
   rect(v->p,v->r.x+39+(int)(view.col-view.left)*6,v->r.y+y-1,1,11,v->accent);
  if(start==b->len)break;
  if(b->data[start++]=='\r'&&b->data[start]=='\n')start++;
 }
 const char *status[]={"UTF-8   |   RAM","Saved to RAM","Loaded from RAM","File not found",
  "No space left","Binary or invalid UTF-8","No matches","Match selected","Replaced",
  "Load again to discard edits","File changed. Use Save as","Copied","Invalid RAM path",
  "Enter search text","Save or switch tabs first"};
 footer(v,"");
 label(v,11,h-15,width-181,status[e->status],e->status>=ED_CONFIRM?v->accent:v->muted);
 if(e->status==ED_REPLACED)value(v,60,h-15,37,e->count,v->accent);
 int a=width-165;
 label(v,a,h-15,18,"Ln",v->muted);value(v,a+16,h-15,29,view.line+1,v->ink);
 label(v,a+48,h-15,20,"Col",v->muted);value(v,a+68,h-15,33,view.col+1,v->ink);
 value(v,a+101,h-15,29,low==high?b->len:high-low,v->ink);
 label(v,a+128,h-15,29,low==high?"bytes":"sel",v->muted);
}
