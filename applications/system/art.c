#include "art.h"
#include "engines.h"
#include "../../kernel/lineedit.h"

static struct artwork *page(struct art *a){return a->pages+a->page;}
static void copy(void *out,const void *in,size_t n){
 uint8_t *d=out;const uint8_t *s=in;while(n--)*d++=*s++;
}
static void clear(void *dst,size_t n){uint8_t *p=dst;while(n--)*p++=0;}
static struct artwork *checkpoint(struct art *a){
 struct artwork *prev=page(a);
 a->page=(a->page+1)%ART_HISTORY;
 copy(page(a),prev,sizeof *prev);
 if(a->undo<ART_HISTORY-1)a->undo++;
 a->redo=0;return page(a);
}
static uint8_t *pixels(struct art *a){return page(a)->pixels[a->layer];}
unsigned art_color(const struct artwork *p,unsigned at){
 if(at>=ART_SIZE)return 0;
 for(int i=ART_LAYERS-1;i>=0;i--)
  if((p->visible&(1u<<i))&&p->pixels[i][at])return p->pixels[i][at];
 return 0;
}
void art_init(struct art *a){
 static const uint32_t palette[]={
  0xffffff,0x151821,0x42546d,0x9ca5b8,0xffffff,0xa7434c,0xff695b,0xffaa46,
  0xffdf68,0x99de72,0x28875b,0x4fe0d0,0x4793e3,0x4e54bb,0xac79ef,0xfc8bb4
 };
 clear(a,sizeof *a);a->tool=ART_PENCIL;a->ink=1;
 page(a)->visible=7;copy(page(a)->colors,palette,sizeof palette);
}
static int inside(int x,int y){return (unsigned)x<ART_WIDTH&&(unsigned)y<ART_HEIGHT;}
static void brush(int x,int y,void *ctx){
 struct art *a=ctx;
 int r=(int)a->radius;
 uint8_t *buf=pixels(a),ink=a->tool==ART_ERASE?0:a->ink;
 for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){
  if(i*i+j*j<=r*(r+1)&&inside(x+i,y+j))buf[(y+j)*ART_WIDTH+x+i]=ink;
 }
}
static void bucket(struct art *a,int x,int y){
 uint8_t *buf=pixels(a),from=buf[y*ART_WIDTH+x];
 if(from==a->ink)return;
 unsigned head=0,tail=0;
 /* Mark on enqueue, so each pixel occupies at most one queue slot. */
 #define VISIT(i) do {unsigned k=(i);if(buf[k]==from){buf[k]=a->ink;a->queue[tail++]=k;}}while(0)
 VISIT(y*ART_WIDTH+x);
 while(head<tail){
  unsigned p=a->queue[head++];
  if(p%ART_WIDTH)VISIT(p-1);
  if(p%ART_WIDTH+1<ART_WIDTH)VISIT(p+1);
  if(p>=ART_WIDTH)VISIT(p-ART_WIDTH);
  if(p+ART_WIDTH<ART_SIZE)VISIT(p+ART_WIDTH);
 }
 #undef VISIT
}
void art_move(struct art *a,int x,int y){
 if(!a->dragging||!inside(x,y))return;
 if(a->tool==ART_PENCIL||a->tool==ART_ERASE)raster_line(a->x,a->y,x,y,a,brush);
 else{
  const struct artwork *base=a->pages+(a->page+ART_HISTORY-1)%ART_HISTORY;
  copy(pixels(a),base->pixels[a->layer],ART_SIZE);
  int left=x<a->sx?x:a->sx,top=y<a->sy?y:a->sy;
  int right=x+a->sx-left,bottom=y+a->sy-top;
  if(a->tool==ART_LINE)raster_line(a->sx,a->sy,x,y,a,brush);
  if(a->tool==ART_OVAL)raster_ellipse(left,top,right,bottom,a,brush,a->filled);
  if(a->tool==ART_BOX){
   if(a->filled){
    for(int row=top;row<=bottom;row++)raster_line(left,row,right,row,a,brush);
   }else{
    raster_line(left,top,right,top,a,brush);raster_line(left,bottom,right,bottom,a,brush);
    raster_line(left,top,left,bottom,a,brush);raster_line(right,top,right,bottom,a,brush);
   }
  }
 }
 a->x=x;a->y=y;
}
void art_begin(struct art *a,int x,int y){
 a->dragging=0;a->status=0;
 if(!inside(x,y))return;
 a->sx=a->x=x;a->sy=a->y=y;
 if(a->tool==ART_PICKER){
  a->ink=art_color(page(a),y*ART_WIDTH+x);a->tool=ART_PENCIL;return;
 }
 if(!(page(a)->visible&(1u<<a->layer))){a->status=ART_HIDDEN;return;}
 if(a->tool==ART_BUCKET&&pixels(a)[y*ART_WIDTH+x]==a->ink)return;
 checkpoint(a);
 if(a->tool==ART_BUCKET){bucket(a,x,y);return;}
 a->dragging=1;art_move(a,x,y);
}
void art_end(struct art *a){a->dragging=0;}
static void transform(struct art *a,unsigned action){
 unsigned l=a->layer;
 if(action==ART_MERGE&&!l){a->status=ART_AT_BOTTOM;return;}
 if(!(page(a)->visible&(1u<<l))||(action==ART_MERGE&&!(page(a)->visible&(1u<<(l-1))))){
  a->status=ART_HIDDEN;return;
 }
 struct artwork *src=page(a),*dst=checkpoint(a);
 for(unsigned i=0;i<ART_SIZE;i++){
  unsigned x=i%ART_WIDTH,y=i/ART_WIDTH;
  if(action==ART_MERGE&&src->pixels[l][i])dst->pixels[l-1][i]=src->pixels[l][i];
  if(action==ART_FLIP_X)dst->pixels[l][i]=src->pixels[l][y*ART_WIDTH+ART_WIDTH-1-x];
  else if(action==ART_FLIP_Y)dst->pixels[l][i]=src->pixels[l][(ART_HEIGHT-1-y)*ART_WIDTH+x];
  else dst->pixels[l][i]=0;
 }
 if(action==ART_MERGE)a->layer--;
}
unsigned art_input(struct art *a,int k){
 art_end(a);a->status=0;
 switch(k){
  case KEY_CTRL('z'):k=ART_UNDO;break;
  case KEY_CTRL('y'):k=ART_REDO;break;
  case KEY_CTRL('s'):case 'S':k=ART_WRITE;break;
  case KEY_CTRL('o'):case 'L':k=ART_READ;break;
  case 'p':k=ART_PENCIL;break;
  case 'e':k=ART_ERASE;break;
  case 'f':k=ART_BUCKET;break;
  case 'l':k=ART_LINE;break;
  case 'r':k=ART_BOX;break;
  case 'o':k=ART_OVAL;break;
  case 'i':k=ART_PICKER;break;
  case 'g':k=ART_GRID;break;
  case '+':k=ART_SIZE_UP;break;
 }
 if(k==ART_WRITE||k==ART_READ||k==ART_BMP||k==ART_IMPORT)return k;
 if(k==ART_STUDIO)a->enabled^=1;
 if(k>=ART_PENCIL&&k<=ART_OVAL)a->tool=k;
 if(k>=ART_COLOR&&k<ART_RED)a->ink=k-ART_COLOR;
 if(k==ART_FILL)a->filled^=1;
 if(k==ART_GRID)a->grid^=1;
 if(k==ART_SIZE_UP)a->radius=(a->radius+1)%4;
 if(k>=ART_LAYER&&k<ART_MERGE)a->layer=k-ART_LAYER;
 if(k==ART_EYE)checkpoint(a)->visible^=1u<<a->layer;
 if(k==ART_UNDO&&a->undo){a->undo--;a->redo++;a->page=(a->page+ART_HISTORY-1)%ART_HISTORY;}
 if(k==ART_REDO&&a->redo){a->undo++;a->redo--;a->page=(a->page+1)%ART_HISTORY;}
 if(k==ART_CLEAR||k==ART_FLIP_X||k==ART_FLIP_Y||k==ART_MERGE)transform(a,k);
 if(k>=ART_RED&&k<=ART_BLUE&&a->ink){
  unsigned shift=8*(ART_BLUE-k);uint32_t *c=&checkpoint(a)->colors[a->ink];
  *c=(*c&~(255u<<shift))|(((((*c>>shift)&255)+17)%256)<<shift);
 }
 return 0;
}

/* Little-endian SWP2. Full project and a flattened 4-bpp BMP each fit one RAM file. */
#define PALETTE_OFFSET 16
#define DATA_OFFSET (PALETTE_OFFSET+64)
#define PROJECT_BYTES (DATA_OFFSET+ART_LAYERS*ART_SIZE/2)
#define BMP_OFFSET (14+40+64)
#define BMP_BYTES (BMP_OFFSET+ART_SIZE/2)
_Static_assert(PROJECT_BYTES<=RAMFS_BYTES&&BMP_BYTES<=RAMFS_BYTES&&ART_WIDTH%8==0,"canvas layout");
static void put32(uint8_t *p,uint32_t v){for(int i=0;i<4;i++)p[i]=(uint8_t)(v>>(i*8));}
static uint32_t get32(const uint8_t *p){uint32_t n=0;for(int i=0;i<4;i++)n|=(uint32_t)p[i]<<(8*i);return n;}
static uint32_t checksum(const uint8_t *p,unsigned n){
 uint32_t crc=~0u;
 while(n--){
  crc^=*p++;
  for(int i=0;i<8;i++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);
 }
 return ~crc;
}
static void project_write(struct art *a){
 uint8_t *p=a->file;const struct artwork *b=page(a);
 put32(p,0x32505753);p[4]=ART_WIDTH;p[5]=ART_HEIGHT;p[6]=ART_LAYERS;p[7]=b->visible;
 p[8]=a->layer;p[9]=a->ink;p[10]=a->radius;p[11]=a->filled;
 for(int i=0;i<16;i++)put32(p+PALETTE_OFFSET+i*4,b->colors[i]);
 unsigned pos=DATA_OFFSET;
 for(int l=0;l<ART_LAYERS;l++)for(int i=0;i<ART_SIZE;i+=2)
  p[pos++]=(b->pixels[l][i]<<4)|b->pixels[l][i+1];
 put32(p+12,0);put32(p+12,checksum(p,PROJECT_BYTES));
}
static int project_read(struct art *a,size_t size){
 uint8_t *p=a->file;
 if(size!=PROJECT_BYTES||get32(p)!=0x32505753||p[4]!=ART_WIDTH||p[5]!=ART_HEIGHT||
    p[6]!=ART_LAYERS||p[7]>7||p[8]>=ART_LAYERS||p[9]>15||p[10]>3||p[11]>1)return 0;
 uint32_t crc=get32(p+12);put32(p+12,0);
 if(checksum(p,PROJECT_BYTES)!=crc)return 0;
 struct artwork *b=checkpoint(a);
 b->visible=p[7];a->layer=p[8];a->ink=p[9];a->radius=p[10];a->filled=p[11];
 for(int i=0;i<16;i++)b->colors[i]=get32(p+PALETTE_OFFSET+i*4)&0xffffff;
 unsigned pos=DATA_OFFSET;
 for(int l=0;l<ART_LAYERS;l++)for(int i=0;i<ART_SIZE;i+=2){
  b->pixels[l][i]=p[pos]>>4;b->pixels[l][i+1]=p[pos++]&15;
 }
 return 1;
}
static void bitmap_write(struct art *a){
 uint8_t *p=a->file;const struct artwork *b=page(a);
 clear(p,BMP_BYTES);p[0]='B';p[1]='M';put32(p+2,BMP_BYTES);put32(p+10,BMP_OFFSET);
 put32(p+14,40);put32(p+18,ART_WIDTH);put32(p+22,ART_HEIGHT);
 p[26]=1;p[28]=4;put32(p+34,ART_SIZE/2);put32(p+46,16);
 for(int i=0;i<16;i++)put32(p+54+i*4,i?b->colors[i]:0xffffff);
 for(unsigned j=0;j<ART_SIZE;j+=2){
  unsigned i=(ART_HEIGHT-1-j/ART_WIDTH)*ART_WIDTH+j%ART_WIDTH;
  p[BMP_OFFSET+j/2]=(art_color(b,i)<<4)|art_color(b,i+1);
 }
}
static int bitmap_read(struct art *a,size_t n){
 const uint8_t *p=a->file;
 if(n!=BMP_BYTES||p[0]!='B'||p[1]!='M'||get32(p+2)!=n||get32(p+10)!=BMP_OFFSET||
   get32(p+14)!=40||get32(p+18)!=ART_WIDTH||get32(p+22)!=ART_HEIGHT||
   get32(p+26)!=0x40001||get32(p+30)||(get32(p+46)&&get32(p+46)!=16))return 0;
 /* Studio writes a white matte at index zero. Preserve that convention for
    round trips. Other palettes can import up to fifteen distinct colors. */
 uint8_t remap[16]={0};uint32_t colors[16]={0xffffff};unsigned used=1;
 for(unsigned i=0;i<ART_SIZE;i++){
  unsigned index=(p[BMP_OFFSET+i/2]>>((i&1)?0:4))&15;
  if(remap[index]||(!index&&get32(p+54)==0xffffff))continue;
  unsigned rgb=get32(p+54+4*index)&0xffffff,k=1;
  while(k<used&&colors[k]!=rgb)k++;
  if(k==16)return 0;
  if(k==used)colors[used++]=rgb;
  remap[index]=k;
 }
 struct artwork *b=checkpoint(a);
 clear(b->pixels,sizeof b->pixels);b->visible=7;a->layer=0;
 copy(b->colors,colors,used*sizeof *colors);
 for(unsigned j=0;j<ART_SIZE;j+=2){
  unsigned i=(ART_HEIGHT-1-j/ART_WIDTH)*ART_WIDTH+j%ART_WIDTH;
  uint8_t v=p[BMP_OFFSET+j/2];b->pixels[0][i]=remap[v>>4];b->pixels[0][i+1]=remap[v&15];
 }
 return 1;
}
void art_io(struct art *a,struct ramfs *fs,unsigned k,const char *external){
 art_end(a);
 int bmp=k==ART_BMP||k==ART_IMPORT;
 const char *path=external?external:bmp?ART_EXPORT:ART_PROJECT;
 a->status=ART_FAILED;
 if(k==ART_WRITE||k==ART_BMP){
  if(bmp)bitmap_write(a);else project_write(a);
  if(!ramfs_write(fs,path,a->file,bmp?BMP_BYTES:PROJECT_BYTES))a->status=bmp?ART_EXPORTED:ART_SAVED;
 }else if(k==ART_READ||k==ART_IMPORT){
  size_t n=0;
  if(ramfs_read(fs,path,a->file,sizeof a->file,&n))return;
  a->status=(bmp?bitmap_read(a,n):project_read(a,n))?(bmp?ART_IMPORTED:ART_LOADED):ART_DAMAGED;
 }
}
