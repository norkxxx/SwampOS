/* Read-only structural inspection. No loader, trust assertion or grant.
 * Container labels require separate validation at the RAM boundary. */
#include "packages.h"
#include "unpack.h"
typedef const uint8_t *bytes;
static unsigned le16(bytes p){return p[0]|(unsigned)p[1]<<8;}
static unsigned le32(bytes p){return le16(p)|(le16(p+2)<<16);}
static uint64_t le64(bytes p){return le32(p)|(uint64_t)le32(p+4)<<32;}
static uint64_t be64(bytes p){return __builtin_bswap64(le64(p));}
static int fits(size_t n,uint64_t at,uint64_t len){return at<=n&&len<=n-at;}
static int same(bytes a,bytes b,size_t n){
 for(size_t i=0;i<n;i++)if(a[i]!=b[i])return 0;
 return 1;
}
#define MAGIC(a,b) same(a,(bytes)b,sizeof(b)-1)
static int item(struct package *v,bytes name,size_t len,size_t offset,size_t size){
 if(v->count==PKG_MAX||len>=sizeof v->items[0].name)return 0;
 struct piece *e=&v->items[v->count];
 size_t i=0;
 for(;i<len&&name[i];i++){
  if(name[i]<32||name[i]==127)return 0;
  e->name[i]=name[i]<127?name[i]:'?';
 }
 if(!i)return 0;
 e->name[i]=0;e->offset=offset;e->size=e->packed=size;
 v->count++;return 1;
}
#define add(v,name,at,len) item(v,(bytes)name,sizeof(name)-1,at,len)
#include "pkg_compound.inc"
static int universal(struct package *v,bytes p,size_t n){
 unsigned width=p[3]==0xbf?32:20;
 unsigned count=__builtin_bswap32(le32(p+4));
 if(!count||count>PKG_MAX||!fits(n,8,count*width))return 0;
 for(unsigned i=0;i<count;i++){
  bytes h=p+8+i*width;
  unsigned cpu=__builtin_bswap32(le32(h)),sub=__builtin_bswap32(le32(h+4));
  uint64_t at=width==32?be64(h+8):__builtin_bswap32(le32(h+8));
  uint64_t len=width==32?be64(h+16):__builtin_bswap32(le32(h+12));
  unsigned align=__builtin_bswap32(le32(h+(width==32?24:16)));
  if(align>31||at%(1ull<<align)||at<8+count*width||len<32||!fits(n,at,len))return 0;
  if(le32(p+at)!=0xfeedfacf||le32(p+at+4)!=cpu||le32(p+at+8)!=sub)return 0;
  if(le32(p+at+20)>len-32||le32(p+at+16)>le32(p+at+20)/8)return 0;
  for(unsigned j=0;j<i;j++){
   struct piece *part=v->items+j;
   if(at<part->offset+part->size&&part->offset<at+len)return 0;
  }
  if(cpu==0x1000007){if(!add(v,"x86-64 Mach-O",at,len))return 0;}
  else if(cpu==0x100000c){if(!add(v,"ARM64 Mach-O",at,len))return 0;}
  else if(!add(v,"Other Mach-O 64",at,len))return 0;
 }
 v->format="Universal";v->info="Apple 64-bit executable slices";return 1;
}
static int executable(struct package *v,bytes p,size_t n){
 if(n>=64&&MAGIC(p,"\177ELF\002\001\001")){
  unsigned count=le16(p+56);uint64_t at=le64(p+32);
  if(!count||le16(p+52)!=64||le16(p+54)!=56||at<64||!fits(n,at,56u*count))return 0;
  v->format="ELF64";v->info=le16(p+18)==62?"x86-64  /  ABI not verified":"Other architecture";
  for(unsigned i=0;i<count;i++){
   bytes h=p+at+56*i;uint64_t start=le64(h+8),len=le64(h+32);
   if(!fits(n,start,len))return 0;
   if(le32(h)==3)v->info="Interpreter required";
   if(le32(h)==1&&len){
    if(len>le64(h+40)||!item(v,(bytes)(le32(h+4)&1?"Code":"Data"),4,start,len))return 0;
   }
  }
  return v->count!=0;
 }
 if(n>=64&&MAGIC(p,"MZ")){
  size_t at=le32(p+60);
  if(at<64||!fits(n,at,26)||!MAGIC(p+at,"PE\0\0"))return 0;
  bytes h=p+at;unsigned count=le16(h+6),extra=le16(h+20),kind=le16(h+24);
  if(!count||!(le16(h+22)&2)||!fits(n,at+24,extra+40*count))return 0;
  if(kind==0x20b&&extra>=112)v->format="PE32+";
  else if(kind==0x10b&&extra>=96)v->format="PE32";
  else return 0;
  unsigned machine=le16(h+4);
  v->info=le16(h+22)&8192?"DLL  /  Windows library":le16(h+24+68)==10?"UEFI application":
    machine==0x8664?"Windows x86-64":machine==0x14c?"Windows x86":machine==0xaa64?"Windows ARM64":"Other PE architecture";
  for(unsigned i=0;i<count;i++){
   bytes section=h+24+extra+40*i;
   unsigned start=le32(section+20),len=le32(section+16);
   if(len&&(!fits(n,start,len)||!item(v,section,8,start,len)))return 0;
  }
  return v->count!=0;
 }
 if(n>=32&&le32(p)==0xfeedfacf){
  unsigned cpu=le32(p+4),count=le32(p+16),size=le32(p+20);
  if(!fits(n,32,size)||count>size/8)return 0;
  v->format="Mach-O 64";
  v->info=cpu==0x1000007?"Apple x86-64":cpu==0x100000c?"Apple ARM64":"Other Mach architecture";
  unsigned at=32;
  for(unsigned i=0;i<count;i++){
   if(!fits(32+size,at,8))return 0;
   bytes h=p+at;unsigned m=le32(h+4);
   if(m<8||m%8||!fits(32+size,at,m))return 0;
   if(le32(h)==0x19){
    if(m<72||le32(h+64)>(m-72)/80)return 0;
    uint64_t start=le64(h+40),length=le64(h+48);
    if(length){
     if(!fits(n,start,length))return 0;
     if(!h[8]&&le32(p+12)==1){
      if(!add(v,"Object data",start,length))return 0;
     }else if(!item(v,h+8,16,start,length))return 0;
    }
   }
   at+=m;
  }
  return at==32+size&&v->count;
 }
 return 0;
}

static int decimal(bytes p,unsigned width,unsigned base,unsigned *out){
 unsigned n=0,i=0;
 while(i<width&&p[i]==' ')i++;
 unsigned begin=i;
 while(i<width&&p[i]>='0'&&p[i]<'0'+base){
  unsigned digit=p[i++]-'0';
  if(n>(0xffffffffu-digit)/base)return 0;
  n=base*n+digit;
 }
 if(i==begin)return 0;
 for(;i<width;i++)if(p[i]&&p[i]!=' ')return 0;
 *out=n;return 1;
}
static int tar(struct package *v,bytes p,size_t n){
 size_t at=0;
 while(fits(n,at,512)){
  bytes h=p+at;
  if(!h[0]){
   if(n-at<1024)return 0;
   for(;at<n;at++)if(p[at])return 0;
   return 1;
  }
  unsigned size,check,sum=0;
  for(int i=0;i<512;i++)sum+=i>=148&&i<156?32:h[i];
  if(!decimal(h+148,8,8,&check)||check!=sum||!decimal(h+124,12,8,&size))return 0;
  at+=512;
  if(!fits(n,at,size)||h[345])return 0;
  if(!h[156]||h[156]=='0'){
   size_t len=0;while(len<100&&h[len])len++;
   if(!item(v,h,len,at,size))return 0;
   v->items[v->count-1].method=1;
  }else if(h[156]!='5'||size)return 0;
  at+=(size+511)&~511u;
 }
 return 0;
}
static int deb(struct package *v,struct package_data *d,size_t n){
 bytes p=d->input;
 size_t at=8;
 for(unsigned i=0;i<3;i++){
  if(!fits(n,at,60))return 0;
  bytes h=p+at;unsigned len;
  if(!MAGIC(h+58,"\x60\n")||!decimal(h+48,10,10,&len)||!len||!fits(n,at+60,len))return 0;
  at+=60;
  unsigned end=16;
  while(end&&h[end-1]==' ')end--;
  if(end&&h[end-1]=='/')end--;
  if(!i){
   if(end!=13||!MAGIC(h,"debian-binary")||len!=4||!MAGIC(p+at,"2.0\n"))return 0;
  }else if(i==1){
   if(end<11||!MAGIC(h,"control.tar")||(end>11&&h[11]!='.'))return 0;
  }else{
   if(end<8||!MAGIC(h,"data.tar")||(end>8&&h[8]!='.'))return 0;
   v->format="DEB";v->info="Debian 2.0  /  data files only";
   size_t got=0;
   if(end==8){for(unsigned j=0;j<len;j++)d->decoded[j]=p[at+j];got=len;}
   else if(end==11&&MAGIC(h+8,".gz")){
    if(!unpack(p+at,len,GZIP_STREAM,d->decoded,PKG_LIMIT,&got))return 0;
   }else{
    v->info="Unsupported compression  /  raw members only";
    if(!item(v,h,end,at,len))return 0;
   }
   if(got&&!tar(v,d->decoded,got))return 0;
   if(got)v->archive=ARCH_DEB;
   if(!got&&v->count==0)return 0;
  }
  at+=len;
  if((len&1)&&(at>=n||p[at++]!='\n'))return 0;
 }
 return at==n;
}

static int zip(struct package *v,bytes p,size_t n){
 if(n<22)return 0;
 bytes end=p+n-22;
 if(le32(end)!=0x06054b50||le16(end+20)||le32(end+4)||le16(end+8)!=le16(end+10))return 0;
 size_t at=le32(end+16),base=at,prev=0;
 if(at>n-22||le32(end+12)!=n-22-at)return 0;
 v->archive=ARCH_ZIP;v->format="ZIP";v->info="Stored or Deflate  /  verify CRC on export";
 for(unsigned i=0;i<le16(end+10);i++){
  if(!fits(n-22,at,46))return 0;
  bytes c=p+at;unsigned flag=le16(c+8),method=le16(c+10),len=le16(c+28);
  size_t pos=le32(c+42),packed=le32(c+20),size=le32(c+24);
  size_t step=46+len+le16(c+30)+le16(c+32);
  if(le32(c)!=0x02014b50||!len||!fits(n-22,at,step)||pos<prev||!fits(base,pos,30)||
     le16(c+34)||(flag&~0x806u)||(method!=0&&method!=8)||(!method&&size!=packed))return 0;
  bytes h=p+pos;
  if(le32(h)!=0x04034b50||le16(h+6)!=flag||le16(h+8)!=method||le16(h+26)!=len||
     le32(h+14)!=le32(c+16)||le32(h+18)!=packed||le32(h+22)!=size)return 0;
  pos+=30+len+le16(h+28);
  if(!fits(base,pos,packed)||!same(h+30,c+46,len))return 0;
  for(unsigned k=0;k<len;k++)if(!c[46+k])return 0;
  unsigned file_type=(le32(c+38)>>28)&15;
  if(file_type&&file_type!=(c[45+len]=='/'?4u:8u))v->archive=ARCH_NONE;
  if(c[45+len]=='/'&&size)v->archive=ARCH_NONE;
  if(c[45+len]!='/'){
   if(!item(v,c+46,len,pos,size))return 0;
   struct piece *e=&v->items[v->count-1];
   e->packed=packed;e->method=method?3:2;e->crc=le32(c+16);
  }
  at+=step;prev=pos+packed;
 }
 return at==n-22;
}
static int inspect(struct package *v,struct package_data *d,size_t n){
 bytes p=d->input;
 if(n>=8&&MAGIC(p,"\xca\xfe\xba")&&(p[3]==0xbe||p[3]==0xbf))return universal(v,p,n);
 if(n>=8&&MAGIC(p,"!<arch>\n"))return deb(v,d,n);
 if(n>=4&&le32(p)==0x04034b50)return zip(v,p,n);
 if((n>=512&&MAGIC(p+257,"ustar"))||(n>=18&&p[0]==0x1f&&p[1]==0x8b)){
  size_t got=n;
  if(p[0]==0x1f&&p[1]==0x8b){
   if(!unpack(p,n,GZIP_STREAM,d->decoded,PKG_LIMIT,&got))return 0;
  }else for(size_t i=0;i<n;i++)d->decoded[i]=p[i];
  if(!tar(v,d->decoded,got)||!v->count)return 0;
  v->archive=ARCH_TAR;v->format="TAR";v->info="Regular data files";
  for(unsigned i=0;i<v->count;i++){
   bytes label=(bytes)v->items[i].name;
   if(MAGIC(label,"./"))label+=2;
   if(MAGIC(label,".PKGINFO")&&!label[8]){
    v->archive=ARCH_PACMAN;v->format="pkg.tar";v->info="Arch metadata present  /  data only";
   }
  }
  return 1;
 }
 if(n>=28&&MAGIC(p,"xar!")){
  unsigned h=__builtin_bswap16(le16(p+4));uint64_t len=be64(p+8),plain=be64(p+16);size_t got;
  if(h<28||le16(p+6)!=256||!fits(n,h,len)||plain>PKG_LIMIT||
     !unpack(p+h,len,ZLIB_STREAM,d->decoded,PKG_LIMIT,&got)||got!=plain||!got)return 0;
  v->format="XAR";v->info="Apple PKG container  /  table of contents";
  if(!add(v,"toc.xml",0,got))return 0;
  v->items[0].method=1;return 1;
 }
 if(n>=512&&MAGIC(p+n-512,"koly")){
  bytes h=p+n-512;uint64_t at=be64(h+216),len=be64(h+224);
  if(__builtin_bswap32(le32(h+8))!=512||!len||!fits(n-512,at,len))return 0;
  v->format="UDIF";v->info="Apple DMG metadata only";
  return add(v,"resources.plist",at,len);
 }
 if(n>=512&&MAGIC(p,"\xd0\xcf\x11\xe0\xa1\xb1\x1a\xe1")&&le16(p+28)==0xfffe){
  unsigned shift=le16(p+30);if(shift!=9&&shift!=12)return 0;
  uint64_t at=(1ull+le32(p+48))<<shift;
  if(!fits(n,at,1u<<shift)||p[at+66]!=5)return 0;
  if(MAGIC(p+at+80,"\x84\x10\x0c\x00\x00\x00\x00\x00\xc0\x00\x00\x00\x00\x00\x00\x46"))
   return msi(v,d,n,1u<<shift);
  v->format="CFB";v->info="Compound document  /  MSI not verified";
  return add(v,"Root directory sector",at,1u<<shift);
 }
 return executable(v,p,n);
}
int package_read(struct package *v,struct package_data *d,size_t n){
 *v=(struct package){0};
 if(n<=PKG_LIMIT&&inspect(v,d,n))return 1;
 *v=(struct package){.format="Unknown",.info="Invalid or unsupported file"};
 return 0;
}
int package_copy(const struct package *v,const struct package_data *d,unsigned i,uint8_t *out,size_t cap,size_t *written){
 *written=0;
 if(i>=v->count||i>=PKG_MAX)return 0;
 const struct piece *e=&v->items[i];
 if(e->size>cap||!fits(PKG_LIMIT,e->offset,e->packed))return 0;
 bytes p=(e->method==1?d->decoded:d->input)+e->offset;
 if(e->method==3){
  size_t n;
  if(!unpack(p,e->packed,RAW_STREAM,out,e->size,&n)||n!=e->size)return 0;
 }else{
  if(e->packed!=e->size)return 0;
  for(size_t j=0;j<e->size;j++)out[j]=p[j];
 }
 if(e->method>=2&&unpack_crc(out,e->size)!=e->crc)return 0;
 *written=e->size;return 1;
}
