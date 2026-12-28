static void key_grid(struct panel*v,int x,int y,int width,int h,const char *const *labels,const int *keys,int cols,int rows){
 for(int i=0;i<cols*rows;i++){
  int row=i/cols,col=i%cols;
  if(!labels[i])continue;
  int l=col*width/cols,r=(col+1)*width/cols;
  int t=row*h/rows,b=(row+1)*h/rows;
  button(v,x+l,y+t,r-l-3,b-t-3,labels[i],keys[i],keys[i]=='='?1:keys[i]==CALC_CLEAR?2:0);
 }
}
static void calculator(struct panel *v,const struct wm_state *w,const struct live_state *d){
 const struct calc_model *c=&w->calc;
 int width=v->r.w,h=v->r.h;
 int x=tool(v,9,65,"Standard",CALC_NORMAL,c->mode==0);
 x=tool(v,x,67,"Scientific",CALC_SCIENCE,c->mode==1);
 tool(v,x,77,"Programmer",CALC_PROGRAM,c->mode==2);
 tool(v,width-70,59,"History",CALC_HISTORY,c->history);
 if(c->history){
  if(!c->count)label(v,16,61,width-28,"No calculations yet.",v->muted);
  int dy=(h-74)/8;
  for(unsigned i=0;i<c->count;i++)button(v,12,52+(int)i*dy,width-24,dy-2,c->recent[i],CALC_ENTRY+i,0);
  footer(v,"Select a result to use it in another expression.");
  return;
 }
 const char *errors[]={"","Check the expression","Division by zero","Number too large","Outside the function domain","Digit outside selected base","Cannot paste as an expression","Expression too long"};
 tile(v,10,51,width-20,32,v->accent,18);
 if(v->p){
  unsigned cols=(width-38)/6;
  const char *expr=d->expr_len?d->expr+(d->expr_len>cols?d->expr_len-cols:0):"";
  ui_label(v->p,v->r.x+17,v->r.y+53,width-35,expr,UI_MONO,15,v->ink,0);
  const char *ans=c->error?errors[c->error]:d->answer[0]?d->answer:"0";
  ui_label(v->p,v->r.x+17,v->r.y+65,width-35,ans,UI_MONO,c->mode==2?15:22,c->error?0xffab94:v->accent,0);
 }
 if(c->mode==2){
  static const char *const opts[]={"BIN","OCT","DEC","HEX","8 bit","16 bit","32 bit","64 bit"};
  const int base[]={2,8,10,16};
  int step=(width-17)/8;
  unsigned bits=c->bits?c->bits:32;
  for(int i=0;i<8;i++){
   int on=i<4?base[i]==(int)c->base:bits==(8u<<(i-4));
   button(v,10+i*step,86,step-3,16,opts[i],CALC_BASE2+i,on);
  }
  int rows=bits>32?2:1,items=bits/rows;
  for(int i=0;i<(int)bits;i++){
   int col=i%items,bit=(int)bits-1-i,step=width-20;
   int a=col*step/items,b=(col+1)*step/items;
   int on=(c->word>>bit)&1;
   button(v,10+a,104+i/items*13,b-a-1,12,on?"1":"0",CALC_BIT+bit,on);
  }
  const char *const keys[]={"A","B","C","D","E","F","DEL","AC",
   "7","8","9","&","|","XOR","NOT","%",
   "4","5","6","<<",">>","ROL","ROR","/",
   "1","2","3","+","-","*","0","="};
  const int codes[]={'A','B','C','D','E','F',8,CALC_CLEAR,
   '7','8','9','&','|','^',CALC_NOT,'%',
   '4','5','6','<','>',CALC_ROL,CALC_ROR,'/',
   '1','2','3','+','-','*','0','='};
  int top=106+13*rows;
  key_grid(v,10,top,width-17,h-top-8,keys,codes,8,4);
  return;
 }
 const char *const basic[]={"AC","DEL","(",")","7","8","9","/","4","5","6","*","1","2","3","-","0",".","=","+"};
 const int code[]={CALC_CLEAR,8,'(',')','7','8','9','/','4','5','6','*','1','2','3','-','0','.','=','+'};
 int left=c->mode?(width-17)*3/7:(width-17)/4;
 key_grid(v,10+left,87,width-17-left,h-96,basic,code,4,5);
 if(!c->mode){
  const char *const ops[]={"M+",c->memory_valid?"MR *":"MR","MC","+/-","%"};
  const int cmds[]={CALC_MEMORY,CALC_RECALL,CALC_FORGET,CALC_SIGN,CALC_PERCENT};
  key_grid(v,10,87,left,h-96,ops,cmds,1,5);
 }else{
  const char *const ops[]={"sin","cos","tan","ln","log","exp","sqrt","x^2","x^y","pi","e","1/x",c->rad?"RAD":"DEG","Ans","+/-"};
  const int cmds[]={CALC_SIN,CALC_COS,CALC_TAN,CALC_LN,CALC_LOG,CALC_EXP,CALC_SQRT,CALC_SQUARE,'^',CALC_PI,CALC_E,CALC_INV,CALC_ANGLE,CALC_ANSWER,CALC_SIGN};
  key_grid(v,10,87,left,h-96,ops,cmds,3,5);
 }
}
