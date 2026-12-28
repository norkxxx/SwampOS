/* One bounded DEFLATE stream per member. No heap, callbacks or dictionaries.
 * Reject trailing bytes and truncated reads, including an incomplete end code. */
#include "unpack.h"
struct bits {const uint8_t *p;size_t left;unsigned buf,n;int bad;};
static unsigned take(struct bits *s,unsigned n){
 while(s->n<n){
  if(!s->left){s->bad=1;return 0;}
  s->buf|=(unsigned)*s->p++<<s->n;s->n+=8;s->left--;
 }
 unsigned v=s->buf&((1u<<n)-1);s->buf>>=n;s->n-=n;return v;
}
struct codes {unsigned short count[16],sym[288];};
static int tree(struct codes *c,const uint8_t *lens,unsigned n,int allow_single){
 unsigned at[16]={0},free=1,used=0;
 for(unsigned i=0;i<16;i++)c->count[i]=0;
 for(unsigned i=0;i<n;i++)if(lens[i])c->count[lens[i]]++;
 for(unsigned i=1;i<=15;i++){
  free*=2;
  if(c->count[i]>free)return 0;
  free-=c->count[i];at[i]=used;used+=c->count[i];
 }
 if(free&&!(allow_single&&used==1&&c->count[1]))return 0;
 for(unsigned i=0;i<n;i++)if(lens[i])c->sym[at[lens[i]]++]=i;
 return 1;
}
static unsigned symbol(struct bits *s,const struct codes *c){
 unsigned value=0,base=0;
 for(unsigned i=1;i<=15;i++){
  value=2*value+take(s,1);
  if(value<c->count[i])return c->sym[base+value];
  value-=c->count[i];base+=c->count[i];
 }
 s->bad=1;return 0;
}
static int tables(struct bits *s,struct codes *lit,struct codes *dist,unsigned type){
 uint8_t lens[320];
 if(type==1){
  for(unsigned i=0;i<288;i++)lens[i]=i<144?8:i<256?9:i<280?7:8;
  for(unsigned i=288;i<320;i++)lens[i]=5;
  return tree(lit,lens,288,0)&&tree(dist,lens+288,32,0);
 }
 static const uint8_t order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
 unsigned nl=257+take(s,5);
 unsigned nd=1+take(s,5);
 unsigned nc=4+take(s,4);
 if(nl>286||nd>30)return 0;
 uint8_t sizes[19]={0};
 for(unsigned i=0;i<nc;i++)sizes[order[i]]=take(s,3);
 if(s->bad||!tree(lit,sizes,19,0))return 0;
 for(unsigned i=0;i<nl+nd;){
  unsigned v=symbol(s,lit),run=1;
  if(s->bad||(!i&&v==16))return 0;
  if(v>=16){
   run=v==16?3+take(s,2):v==17?3+take(s,3):11+take(s,7);
   v=v==16?lens[i-1]:0;
  }
  if(run>nl+nd-i)return 0;
  while(run--)lens[i++]=v;
 }
 if(!lens[256]||!tree(lit,lens,nl,1))return 0;
 if(nd==1&&!lens[nl]){
  for(unsigned i=0;i<16;i++)dist->count[i]=0;
  return 1;
 }
 return tree(dist,lens+nl,nd,1);
}
static uint32_t little(const uint8_t *p){
 return p[0]|(unsigned)p[1]<<8|(unsigned)p[2]<<16|(unsigned)p[3]<<24;
}
uint32_t unpack_crc(const uint8_t *p,size_t n){
 uint32_t c=~0u;
 while(n--){
  c^=*p++;
  for(int i=0;i<8;i++)c=(c>>1)^((0u-(c&1))&0xedb88320u);
 }
 return ~c;
}
int unpack(const uint8_t *p,size_t n,enum wrapper wrap,uint8_t *dst,size_t cap,size_t *written){
 if(!p||!dst||!written)return 0;
 *written=0;
 if(wrap==GZIP_STREAM){
  if(n<18||p[0]!=31||p[1]!=139||p[2]!=8||(p[3]&~9u))return 0;
  unsigned name=p[3]&8;p+=10;n-=18;
  if(name){while(n&&*p){p++;n--;}if(!n)return 0;p++;n--;}
 }else if(wrap==ZLIB_STREAM){
  if(n<6||(p[0]&15)!=8||p[0]>120||(p[1]&32)||(p[0]*256+p[1])%31)return 0;
  p+=2;n-=6;
 }else if(wrap!=RAW_STREAM)return 0;
 struct bits s={p,n,0,0,0};size_t out=0;
 unsigned final;
 do{
  final=take(&s,1);
  unsigned type=take(&s,2);
  if(s.bad||type==3)return 0;
  if(!type){
   s.buf=s.n=0;
   unsigned bytes=take(&s,16);
   if(take(&s,16)!=(bytes^65535)||s.bad||s.left<bytes||bytes>cap-out)return 0;
   s.left-=bytes;while(bytes--)dst[out++]=*s.p++;
   continue;
  }
  struct codes lit,dist;
  if(!tables(&s,&lit,&dist,type))return 0;
  for(;;){
   unsigned c=symbol(&s,&lit);
   if(s.bad||c>285)return 0;
   if(c==256)break;
   if(out==cap)return 0;
   if(c<256){dst[out++]=c;continue;}
   static const uint16_t lengths[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
   unsigned len=lengths[c-257]+take(&s,c<265||c==285?0:(c-261)/4);
   unsigned d=symbol(&s,&dist);
   if(s.bad||d>=30)return 0;
   unsigned bits=d<4?0:d/2-1;
   unsigned back=d<4?d+1:1+((2+(d&1))<<bits)+take(&s,bits);
   if(s.bad||back>out||len>cap-out)return 0;
   while(len--){dst[out]=dst[out-back];out++;}
  }
 }while(!final);
 if(s.left||s.bad)return 0;
 if(wrap==GZIP_STREAM&&(little(p+n)!=unpack_crc(dst,out)||little(p+n+4)!=out))return 0;
 if(wrap==ZLIB_STREAM){
  unsigned a=1,b=0;
  for(size_t i=0;i<out;i++){a=(a+dst[i])%65521;b=(b+a)%65521;}
  if(__builtin_bswap32(little(p+n))!=(a|(b<<16)))return 0;
 }
 *written=out;return 1;
}
