#include "live.h"
static void zero(char*p,size_t n){while(n--)*p++=0;}
int live_fb_validate(uint64_t base,uint64_t size,unsigned w,unsigned h,unsigned stride,unsigned format,uint64_t *bytes){
 if(!bytes||base<128ull*1024*1024||base%4096||base>= (1ull<<52)||w<640||h<360||w>4096||h>4096||stride<w||stride>8192||format>1)return 0;
 uint64_t n=(uint64_t)stride*h*4,rounded=(n+4095)&~4095ull;
 if(n>size||rounded>LIVE_FB_LIMIT||rounded>(1ull<<52)-base)return 0;
 *bytes=rounded;return 1;
}
static int parse(const char **p,int64_t *v){int neg=0;while(**p==' ')++*p;if(**p=='-'){neg=1;++*p;}int64_t n=0;unsigned count=0;while(**p>='0'&&**p<='9'){n=n*10+(*(*p)++-'0');if(++count>9)return 0;}if(!count)return 0;*v=neg?-n:n;while(**p==' ')++*p;return 1;}
int live_calculate(const char *e,int64_t *out){int64_t a,b;if(!e||!out||!parse(&e,&a))return 0;char op=*e;if(!op){*out=a;return 1;}e++;if(!parse(&e,&b)||*e)return 0;switch(op){case '+':*out=a+b;break;case '-':*out=a-b;break;case '*':*out=a*b;break;case '/':if(!b)return 0;*out=a/b;break;default:return 0;}return 1;}
static void decimal(char *s,int64_t v){char b[24];unsigned n=0;uint64_t u;if(v<0){*s++='-';u=(uint64_t)(-(v+1))+1;}else u=(uint64_t)v;do{b[n++]=(char)('0'+u%10);u/=10;}while(u);while(n)*s++=b[--n];*s=0;}
void live_init(struct live_state*s){zero((char*)s,sizeof *s);s->dirty=1;}
void live_clear(struct live_state*s){zero((char*)s->terminal,sizeof s->terminal);s->row=s->col=0;s->dirty=1;}
static void line(struct live_state*s){s->col=0;if(s->row+1<LIVE_ROWS){s->row++;return;}for(unsigned i=1;i<LIVE_ROWS;i++)for(unsigned j=0;j<=LIVE_COLS;j++)s->terminal[i-1][j]=s->terminal[i][j];zero(s->terminal[LIVE_ROWS-1],LIVE_COLS+1);}
void live_put(struct live_state*s,char c){if(c=='\r')return;s->dirty=1;if(c=='\n'){line(s);return;}if(c=='\b'){if(s->col)s->terminal[s->row][--s->col]=0;return;}if(c=='\t')c=' ';if((unsigned char)c<32||(unsigned char)c>126)c='.';if(s->col==LIVE_COLS)line(s);s->terminal[s->row][s->col++]=c;s->terminal[s->row][s->col]=0;}
int live_key(struct live_state*s,int k){if(k==9){s->view=(s->view+1)%5;s->dirty=1;return 1;}if(k==27){s->view=0;s->dirty=1;return 1;}if(!s->view)return 0;s->dirty=1;
 if(s->view==1){if(k==8||k==127){if(s->note_len)s->note[--s->note_len]=0;}else if((k>=32&&k<=126)||k==10||k==13){if(s->note_len<512){s->note[s->note_len++]=k==13?'\n':(char)k;s->note[s->note_len]=0;}}}
 else if(s->view==2){if(k==8||k==127){if(s->expr_len)s->expr[--s->expr_len]=0;}else if(k==10||k==13){int64_t v;if(live_calculate(s->expr,&v))decimal(s->answer,v);else {zero(s->answer,sizeof s->answer);s->answer[0]='E';s->answer[1]='R';s->answer[2]='R';}s->expr_len=0;s->expr[0]=0;}else if(k>=32&&k<=126&&s->expr_len<sizeof s->expr-1){s->expr[s->expr_len++]=(char)k;s->expr[s->expr_len]=0;}}
 else if(s->view==4&&k>='1'&&k<='3'){s->file=(unsigned)(k-'1');}
 return 1;}
void live_mouse(struct live_state*s,unsigned w,unsigned h,int dx,int dy,unsigned buttons){
 if(!s||w<640||h<360||w>4096||h>4096)return;
 if(!s->mouse_visible){s->mouse_x=(int)w/2;s->mouse_y=(int)h/2;s->mouse_visible=1;}
 int64_t x=(int64_t)s->mouse_x+dx,y=(int64_t)s->mouse_y+dy;
 s->mouse_x=x<0?0:x>=w?(int)w-1:(int)x;s->mouse_y=y<0?0:y>=h?(int)h-1:(int)y;
 unsigned old_view=s->view,old_file=s->file;
 if((buttons&1)&&!(s->mouse_buttons&1)){
  int z=w>=1280&&h>=720?2:1,ox=((int)w-640*z)/2,oy=((int)h-360*z)/2;
  int px=s->mouse_x-ox,py=s->mouse_y-oy;
  if(px>=0&&py>=45*z&&py<70*z){px/=z;for(unsigned i=0;i<5;i++)if(px>=12+(int)i*124&&px<132+(int)i*124)s->view=i;}
  else if(s->view==4&&px>=20*z&&px<260*z&&py>=108*z&&py<126*z){px/=z;s->file=px<116?0:px<212?1:2;}
 }
 s->mouse_buttons=buttons&7;
 if(old_view!=s->view||old_file!=s->file)s->dirty=1;
}
void ui_console(struct painter *p,const struct live_state *d,int x,int y,int w,int h,unsigned px){
 if(px<14||px>25)return;
 unsigned advance=(((px*p->z+1)/2)*3+5)/10;
 unsigned cols=(unsigned)ui_px(w,p->z)/advance;
 int step=(int)(px+7)/2,rows=h/step,total=0;
 if(!cols||!rows)return;
 unsigned lengths[LIVE_ROWS];
 for(unsigned i=0;i<=d->row;i++){
  unsigned n=0;
  while(n<LIVE_COLS&&d->terminal[i][n])n++;
  lengths[i]=n;
  total+=1+(n&&i!=d->row?n-1:n)/cols;
 }
 int row=total>rows?rows-total:0;
 for(unsigned i=0;i<=d->row;i++){
  const char *line=d->terminal[i];
  uint32_t fg=ui_ink(p->p);
  if(line[0]=='s'&&line[1]=='w'&&line[2]=='a'&&line[3]=='m'&&line[4]=='p'&&line[5]=='>')fg=p->p->accent;
  if(line[0]=='r'&&line[1]=='o'&&line[2]=='o'&&line[3]=='t')fg=p->p->light;
  unsigned n=lengths[i];
  for(unsigned j=0;j<=n&&(j<n||!j||i==d->row);j+=cols,row++){
   if(row<0)continue;
   char b[LIVE_COLS+1];unsigned len=n-j<cols?n-j:cols;
   for(unsigned k=0;k<len;k++)b[k]=line[j+k];
   b[len]=0;
   ui_label(p,x,y+row*step,w,b,UI_MONO,(int)px,fg,0);
   if(i==d->row&&len<cols){
    int cx=p->ox+ui_px(x,p->z)+(int)(len*advance);
    surface_rect(p->s,cx,p->oy+ui_px(y+(row+1)*step-2,p->z),advance-1,(p->z+1)/2,ui_format(p->p->accent,p->f));
   }
  }
 }
}
#define TEXT(x,y,t,k,c) ui_label(&p,x,y,615-(x),t,(k)==2?UI_TITLE:UI_MONO,(k)==2?24:17,\
 (c)==0x9bd6a7?p.p->accent:(c)==0xf0cd91?ui_muted(p.p):(c)==0xbce8c8?p.p->light:ui_ink(p.p),0)
static void wrap(struct painter p,const char*t){char b[77];unsigned i=0,row=0;while(*t&&row<16){char c=*t++;if(c=='\n'||i==76){b[i]=0;TEXT(20,86+row*12,b,1,0xc0e4c9);row++;i=0;if(c=='\n')continue;if(row==16)break;}b[i++]=c;}if(i&&row<16){b[i]=0;TEXT(20,86+row*12,b,1,0xc0e4c9);}}
static void paint_scene(struct surface*s,const struct live_state*d,struct live_stats st,unsigned format,int ox,int oy,int z){
 const struct palette *a=ui_palette(d->theme);
 struct painter p={s,ox,oy,z,format,a,0};
 ui_sky(&p,640,360,0);
 ui_icon(&p,14,12,10,a->accent);
 TEXT(38,11,"Swamp OS",2,0xbce8c8);TEXT(510,15,"Live / RAM only",1,0xf0cd91);
 static const char *names[]={"Terminal","Notes","Calculator","Monitor","Files"};
 for(unsigned i=0;i<5;i++){
  int x=12+(int)i*124;
  ui_fill(&p,x,45,120,25,12,i==d->view?a->accent:a->panel,256);
  ui_label(&p,x,53,120,names[i],UI_BODY,18,i==d->view?a->night:ui_ink(a),1);
 }
 ui_fill(&p,10,76,620,242,12,a->night,217);
 if(!d->view)ui_console(&p,d,20,83,600,228,17);
 if(d->view==1){wrap(p,d->note);TEXT(20,296,"VOLATILE NOTES / 512 BYTES / BACKSPACE TO EDIT",1,0xf0cd91);}
 if(d->view==2){TEXT(20,88,"INTEGER CALCULATOR",2,0xbce8c8);TEXT(20,120,"ENTER TWO INTEGERS WITH + - * / THEN ENTER",1,0x9bd6a7);TEXT(20,150,d->expr,2,0xc0e4c9);TEXT(20,190,"RESULT",1,0x9bd6a7);TEXT(20,210,d->answer,2,0xc0e4c9);TEXT(20,285,"UP TO NINE DIGITS PER OPERAND / INTEGER DIVISION",1,0xf0cd91);}
 if(d->view==3){char b[32];TEXT(20,90,"KERNEL MONITOR",2,0xbce8c8);TEXT(20,130,"TIMER TICKS",1,0x9bd6a7);decimal(b,(int64_t)(st.ticks&0x7fffffffffffffffull));TEXT(220,130,b,1,0xc0e4c9);TEXT(20,155,"FREE 4K FRAMES",1,0x9bd6a7);decimal(b,st.free);TEXT(220,155,b,1,0xc0e4c9);TEXT(20,180,"TOTAL 4K FRAMES",1,0x9bd6a7);decimal(b,st.total);TEXT(220,180,b,1,0xc0e4c9);TEXT(20,235,st.total&&d->network.active?"NETWORK ACTIVE / NO DISK WRITES":"NETWORK IDLE / NO DISK WRITES",1,0xf0cd91);}
 if(d->view==4){TEXT(20,90,"LIVE EXT4 / SELECT 1 2 3",1,0x9bd6a7);TEXT(20,112,"1 WELCOME.TXT   2 PATTERN.BIN   3 /BIN",1,0xc0e4c9);char b[77];const char*source=d->files_text;unsigned row=0;while(*source&&row<12){unsigned n=0;while(*source&&*source!='\n'&&n<76)b[n++]=*source++;b[n]=0;TEXT(20,144+row*13,b,1,0xc0e4c9);row++;if(*source=='\n')source++;}}
 ui_fill(&p,8,324,624,30,15,a->panel,170);TEXT(15,337,"TAB / CLICK: SWITCH / ESC: TERMINAL",1,0xc0e4c9);TEXT(427,337,"EXPERIMENTAL LIVE",1,0xf0cd91);
}

int live_paint_region(struct surface *scene,struct screen_rect r,const struct live_state *d,struct live_stats st,unsigned f){
 struct surface part;
 if(!d||d->view>=5||f>1||!surface_crop(scene,&r,&part))return 0;
 paint_scene(&part,d,st,f,-r.x,-r.y,scene->width==1280?4:2);
 return 1;
}
int live_render(struct surface *s,const struct live_state *d,struct live_stats st,unsigned f){
 if(!surface_valid(s)||s->width<640||s->height<360||!d||d->view>=5||f>1)return 0;
 int z=s->width>=1280&&s->height>=720?2:1;
 surface_rect(s,0,0,(int)s->width,(int)s->height,ui_format(0x07110c,f));
 struct screen_rect r={((int)s->width-640*z)/2,((int)s->height-360*z)/2,640*z,360*z};
 struct surface part;
 if(!surface_crop(s,&r,&part))return 0;
 paint_scene(&part,d,st,f,0,0,z*2);
 if(d->mouse_visible)surface_cursor(s,d->mouse_x,d->mouse_y,f);
 return 1;
}
