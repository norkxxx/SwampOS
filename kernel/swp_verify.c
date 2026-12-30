/* Strict, allocation-free decoder for the canonical ZIP_STORED / JSON
   representation produced by tools/swp.py. One synchronous kernel seat. */
#include "depot.h"
#include "unpack.h"
#include <string.h>
#include "../third_party/monocypher/src/optional/monocypher-ed25519.h"
#include "../third_party/sha-2/sha-256.h"

static const char domain[]="SwampPKG manifest v1";
static struct package_data source;
static struct package view;
static uint8_t message[sizeof domain+STORE_MANIFEST];
struct cursor {const uint8_t *p,*end;};
static int literal(struct cursor *s,const char *text){
 size_t n=strlen(text);
 if((size_t)(s->end-s->p)<n||memcmp(s->p,text,n))return 0;
 s->p+=n;
 return 1;
}
static int alpha(unsigned c){return c>='a'&&c<='z';}
static int digit(unsigned c){return c>='0'&&c<='9';}
static int string(struct cursor *s,char *out,size_t cap,int path){
 if(!literal(s,"\""))return 0;
 size_t n=0,part=0;
 while(s->p<s->end&&*s->p!='"'){
  unsigned c=*s->p++;
  if(n+1>=cap)return 0;
  if(!path){
   if(!alpha(c)&&!(n&&(digit(c)||c=='-')))return 0;
  }else if(c=='/'){
   if(!part)return 0;
   part=0;
  }else{
   if(!(alpha(c)||digit(c)||(c>='A'&&c<='Z')||c=='-'||c=='_'||(part&&c=='.')))return 0;
   if(++part>64)return 0;
  }
  out[n++]=(char)c;
 }
 out[n]=0;
 return n&&(!path||part)&&literal(s,"\"");
}
static int number(struct cursor *s,unsigned *out){
 unsigned n=0,k=0;
 while(s->p<s->end&&digit(*s->p)){
  if((k&&!n)||k==9)return 0;
  n=n*10+*s->p++-'0';k++;
 }
 *out=n;return k!=0;
}
static int version(struct cursor *s,char *out){
 if(!literal(s,"\""))return 0;
 const uint8_t *start=s->p;
 for(int j=0;j<3;j++){
  unsigned n;
  if((j&&!literal(s,"."))||!number(s,&n))return 0;
 }
 size_t len=(size_t)(s->p-start);
 if(len>=STORE_VERSION||!literal(s,"\""))return 0;
 memcpy(out,start,len);out[len]=0;return 1;
}
int swp_version_compare(const char *a,const char *b){
 for(int i=0;i<3;i++){
  unsigned x=0,y=0;
  while(digit(*a))x=x*10+*a++-'0';
  while(digit(*b))y=y*10+*b++-'0';
  if(x!=y)return x>y?1:-1;
  if(i!=2){a++;b++;}
 }
 return 0;
}
static int payload_hash(struct cursor *s,const uint8_t *data,size_t n){
 if(s->end-s->p<64)return 0;
 uint8_t digest[32];calc_sha_256(digest,data,n);
 const char *hex="0123456789abcdef";
 for(unsigned i=0;i<32;i++){
  if(*s->p++!=hex[digest[i]>>4]||*s->p++!=hex[digest[i]&15])return 0;
 }
 return 1;
}
static int conflict(const char *a,const char *b){
 while(*a&&*a==*b){a++;b++;}
 return (!*a&&(!*b||*b=='/'))||(!*b&&*a=='/');
}
static int parse(struct swp_meta *m,const uint8_t *data,size_t len){
 struct cursor c={message+sizeof domain,message+sizeof domain+len};
 if(!literal(&c,"{\"depends\":{"))return SWP_BAD_MANIFEST;
 if(!literal(&c,"}")){
  do{
   if(m->depends==STORE_DEPENDS)return SWP_BAD_MANIFEST;
   struct swp_id *d=&m->dependencies[m->depends];
   if(!string(&c,d->name,sizeof d->name,0)||!literal(&c,":")||!version(&c,d->version)||
      (m->depends&&strcmp(d[-1].name,d->name)>=0))return SWP_BAD_MANIFEST;
   m->depends++;
  }while(literal(&c,","));
  if(!literal(&c,"}"))return SWP_BAD_MANIFEST;
 }
 if(!literal(&c,",\"files\":{"))return SWP_BAD_MANIFEST;
 do{
  if(m->files+2>=view.count)return SWP_BAD_MANIFEST;
  struct swp_member *file=&m->member[m->files];
  const struct piece *piece=&view.items[m->files+2];
  if(!string(&c,file->path,sizeof file->path,1)||
     (m->files&&strcmp(file[-1].path,file->path)>=0)||
     memcmp(piece->name,"payload/",8)||strcmp(file->path,piece->name+8)||
     !literal(&c,":{\"sha256\":\""))return SWP_BAD_MANIFEST;
  for(unsigned j=0;j<m->files;j++)if(conflict(m->member[j].path,file->path))return SWP_BAD_MANIFEST;
  if(!payload_hash(&c,data+piece->offset,piece->size))return SWP_HASH;
  unsigned n;
  if(!literal(&c,"\",\"size\":")||!number(&c,&n)||n!=piece->size||!literal(&c,"}"))return SWP_BAD_MANIFEST;
  file->offset=piece->offset;file->length=n;m->files++;
 }while(literal(&c,","));
 if(m->files+2!=view.count||!literal(&c,"},\"format\":1,\"name\":")||
    !string(&c,m->id.name,sizeof m->id.name,0)||!literal(&c,",\"permissions\":["))return SWP_BAD_MANIFEST;
 m->console=literal(&c,"\"console\"");
 if(!literal(&c,"],\"version\":")||!version(&c,m->id.version)||!literal(&c,"}")||c.p!=c.end)
  return SWP_BAD_MANIFEST;
 for(unsigned i=0;i<m->depends;i++)if(!strcmp(m->id.name,m->dependencies[i].name))return SWP_BAD_MANIFEST;
 return SWP_OK;
}
/* Disallow extra records, padding, directories, nonregular members, filename
   rewriting and metadata outside the canonical producer's ZIP profile. */
static int canonical_zip(const uint8_t *p,size_t n){
 size_t offset=0,cd=0;
 for(unsigned i=0;i<view.count;i++){
  const struct piece *e=&view.items[i];size_t len=strlen(e->name);
  if(e->method!=2||e->offset!=offset+30+len||p[offset+6]||p[offset+7]||
     memcmp(p+offset+30,e->name,len)||e->crc!=unpack_crc(p+e->offset,e->size))return 0;
  offset=e->offset+e->size;
 }
 cd=offset;
 for(unsigned i=0;i<view.count;i++){
  const struct piece *e=&view.items[i];size_t len=strlen(e->name);
  if(cd>n||46+len>n-cd||memcmp(p+cd,"PK\001\002",4)||p[cd+30]||p[cd+31]||
     p[cd+32]||p[cd+33]||(p[cd+41]&0xf0)!=0x80||memcmp(p+cd+46,e->name,len))return 0;
  cd+=46+len;
 }
 return cd+22==n;
}
int swp_verify(struct swp_meta *out,const uint8_t *data,size_t n,const uint8_t key[32]){
 if(!out)return SWP_BAD_MANIFEST;
 memset(out,0,sizeof *out);
 source.input=data;
 if(!key||!data||n<22||n>PKG_LIMIT||memcmp(data,"PK\003\004",4)||
    !package_read(&view,&source,n)||view.archive!=ARCH_ZIP||view.count<3||
    strcmp(view.items[0].name,"manifest.json")||strcmp(view.items[1].name,"signature.ed25519")||
    view.items[0].size>STORE_MANIFEST||view.items[1].size!=64||!canonical_zip(data,n))return SWP_BAD_ZIP;
 size_t len=view.items[0].size;
 memcpy(message,domain,sizeof domain);
 memcpy(message+sizeof domain,data+view.items[0].offset,len);
 if(crypto_ed25519_check(data+view.items[1].offset,key,message,sizeof domain+len))return SWP_BAD_SIGNATURE;
 int rc=parse(out,data,len);
 if(rc)memset(out,0,sizeof *out);
 return rc;
}
