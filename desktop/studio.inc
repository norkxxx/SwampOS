struct art_layout {int x,y,cell,side,width;};
static struct art_layout art_layout(struct wm_rect r){
 int cell=clamp((r.w-144)/ART_WIDTH,1,clamp((r.h-99)/ART_HEIGHT,1,40));
 int side=r.w-130;
 return (struct art_layout){(side-cell*ART_WIDTH)/2,71+(r.h-95-cell*ART_HEIGHT)/2,cell,side,120};
}
static int art_pointer(struct wm_state *w,int x,int y,int start){
 struct art_layout v=art_layout(w->windows[TOOL_PAINT].rect);
 int dx=x-v.x,dy=y-v.y;
 if(start&&(dx<0||dy<0||dx>=v.cell*ART_WIDTH||dy>=v.cell*ART_HEIGHT))return 0;
 int px=clamp(dx/v.cell,0,ART_WIDTH-1),py=clamp(dy/v.cell,0,ART_HEIGHT-1);
 if(start){
  art_begin(&w->art,px,py);w->brush=w->art.dragging;
 }else art_move(&w->art,px,py);
 return 1;
}
static void studio_panel(struct panel *v,const struct art *a){
 int w=v->r.w,h=v->r.h;
 const struct artwork *p=art_view(a);
 struct art_layout l=art_layout(v->r);
 int x=tool(v,9,43,"Quick",ART_STUDIO,0);
 x=tool(v,x,36,"Save",ART_WRITE,1);
 x=tool(v,x,36,"Load",ART_READ,0);
 x=tool(v,x,37,"Undo",ART_UNDO,a->undo?3:0);
 x=tool(v,x,37,"Redo",ART_REDO,a->redo?3:0);
 x=tool(v,x,42,"BMP",ART_BMP,0);
 x=tool(v,x,38,"Grid",ART_GRID,a->grid?3:0);
 if(w>=401)tool(v,x,65,"RAM files",OPEN_APP+TOOL_RAM,0);
 const char *sizes[]={"1 px","3 px","5 px","7 px"};
 tool(v,w-44,34,sizes[a->radius],ART_SIZE_UP,0);
 static const char *names[]={"Pencil","Erase","Pick","Fill","Line","Box","Oval","Solid"};
 for(unsigned i=0;i<8;i++){
  int left=9+i*(w-16)/8,right=9+(i+1)*(w-16)/8;
  int selected=i==7?a->filled:a->tool==ART_PENCIL+i;
  button(v,left,49,right-left-3,18,names[i],ART_PENCIL+i,selected?1:0);
 }
 int left=l.side;
 for(unsigned i=0;i<16;i++){
  int sx=left+i%8*15,sy=72+i/8*15;
  if(!v->p){
   if(hit((struct wm_rect){sx,sy,15,15},v->x,v->y))v->command=ART_COLOR+i;
   continue;
  }
  tile(v,sx,sy,14,14,a->ink==i?v->accent:v->muted,a->ink==i?256:54);
  tile(v,sx+2,sy+2,10,10,p->colors[i],256);
  if(!i)ui_stroke(v->p,v->r.x+sx+2,v->r.y+sy+11,v->r.x+sx+11,v->r.y+sy+2,0xe03142,256);
 }
 for(int i=0;i<3;i++){
  const char *rgb[]={"R+","G+","B+"};
  button(v,left+i*30,104,28,17,rgb[i],ART_RED+i,0);
 }
 tile(v,left+91,104,27,17,p->colors[a->ink],256);
 for(unsigned i=0;i<ART_LAYERS;i++){
  char layer[]={'L',(char)('1'+i),0};
  button(v,left+i*25,124,23,17,layer,ART_LAYER+i,a->layer==i?1:0);
  if(p->visible&(1u<<i))tile(v,left+i*25+4,139,15,1,a->layer==i?v->ink:v->accent,255);
 }
 int visible=p->visible&(1u<<a->layer);
 button(v,left+75,124,43,17,visible?"Hide":"Show",ART_EYE,visible?0:3);
 button(v,left,144,57,18,"Flip H",ART_FLIP_X,0);
 button(v,left+60,144,58,18,"Flip V",ART_FLIP_Y,0);
 button(v,left,165,68,18,"Merge down",ART_MERGE,0);
 button(v,left+71,165,47,18,"Clear",ART_CLEAR,2);
 if(!v->p)return;
 tile(v,l.x-2,l.y-2,ART_WIDTH*l.cell+4,ART_HEIGHT*l.cell+4,v->muted,110);
 for(unsigned row=0;row<ART_HEIGHT;row++)for(unsigned col=0;col<ART_WIDTH;col++){
  unsigned ink=art_color(p,row*ART_WIDTH+col);
  uint32_t color=ink?p->colors[ink]:((row/3+col/3)&1)?0xd8dfe9:0xf2f5f9;
  int pad=a->grid&&l.cell>=3;
  rect(v->p,v->r.x+l.x+col*l.cell,v->r.y+l.y+row*l.cell,l.cell-pad,l.cell-pad,color);
 }
 const char *status[]={"96 x 48    |    3 layers    |    Drag to draw","Saved studio.swpaint",
  "Loaded studio.swpaint","RAM file error","Show layer before editing","Exported studio.bmp",
  "Imported flattened BMP","Select a higher layer","Damaged or unsupported file"};
 footer(v,status[a->status]);
 label(v,w-107,h-15,12,"X",v->muted);value(v,w-94,h-15,28,a->x,v->ink);
 label(v,w-64,h-15,12,"Y",v->muted);value(v,w-51,h-15,27,a->y,v->ink);
}
