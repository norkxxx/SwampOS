/* Bounded, fail-closed loaders. Parse bytes, never cast a file to native structs. */
#include "foreign.h"
#include <string.h>
static uint16_t u16(const uint8_t *p){return p[0]|p[1]<<8;}
static uint32_t u32(const uint8_t *p){return u16(p)|((uint32_t)u16(p+2)<<16);}
static uint64_t u64(const uint8_t *p){return u32(p)|((uint64_t)u32(p+4)<<32);}
static int span(size_t n,uint64_t start,uint64_t len){return start<=n&&len<=n-start;}
static int segment(struct foreign *g,const uint8_t *p,size_t n,uint64_t off,
                   uint64_t va,uint64_t size,uint64_t mem,unsigned flags,int *entry){
 if(!span(n,off,size)||!span(F_GATE,va,mem)||!foreign_map(g,va,mem,flags,p+off,size))return 0;
 if((flags&F_EXEC)&&g->frame.rip>=va&&g->frame.rip-va<size)*entry=1;
 return 1;
}
static int linux_load(struct foreign *g,const uint8_t *p,size_t n){
 if(n<64||p[4]!=2||p[5]!=1||p[6]!=1||(p[7]&&p[7]!=3)||u16(p+16)!=2||
    u16(p+18)!=62||u32(p+20)!=1||u16(p+52)!=64||u16(p+54)!=56)return 0;
 uint64_t pos=u64(p+32);
 unsigned count=u16(p+56);
 if(pos<64||count>32||!span(n,pos,count*56))return 0;
 int entry=0;g->frame.rip=u64(p+24);
 for(unsigned i=0;i<count;i++,pos+=56){
  const uint8_t *h=p+pos;unsigned type=u32(h),f=u32(h+4);
  if(type==0||type==4||type==6||type==0x6474e552||type==0x6474e553)continue;
  if(type==0x6474e551&&!(f&1))continue;
  if(type!=1||(f&~7u))return 0; /* No interpreter, dynamic linking or TLS. */
  uint64_t offset=u64(h+8),va=u64(h+16),files=u64(h+32),mem=u64(h+40),align=u64(h+48);
  if((align&&(align&(align-1)))||((offset^va)&(align>1?align-1:0)))return 0;
  if(!files&&!mem)continue;
  if(!segment(g,p,n,offset,va,files,mem,((f&1)<<2)|(f&2)|(f>>2),&entry))return 0;
 }
 g->abi=ABI_LINUX;return entry;
}
static int mach_load(struct foreign *g,const uint8_t *p,size_t n){
 if(n<32||u32(p+4)!=0x1000007||u32(p+12)!=2||(u32(p+24)&(4|0x20000|0x200000)))return 0;
 unsigned count=u32(p+16),limit=u32(p+20),pos=32;
 if(count>32||limit>n-32)return 0;
 limit+=32;
 int entry=0;
 for(unsigned pass=0;pass<2;pass++){
  pos=32;
  for(unsigned i=0;i<count;i++){
   if(!span(limit,pos,8))return 0;
   const uint8_t *h=p+pos;
   unsigned cmd=u32(h),len=u32(h+4);
   if(len<8||(len&7)||!span(limit,pos,len))return 0;
   pos+=len;
   if(cmd==5){
    if(len!=184||u32(h+8)!=4||u32(h+12)!=42||(!pass&&g->frame.rip))return 0;
    g->frame.rip=u64(h+144);if(!g->frame.rip)return 0;
   }else if(cmd==25){
    if(len<72||u32(h+64)>128||len!=72+80*u32(h+64))return 0;
    if(!pass)continue;
    uint64_t va=u64(h+24),mem=u64(h+32),off=u64(h+40),size=u64(h+48);
    unsigned f=u32(h+60);
    if(!va&&!size&&!f&&!memcmp(h+8,"__PAGEZERO",10))continue;
    if((f&~u32(h+56))||!segment(g,p,n,off,va,size,mem,f,&entry))return 0;
   }else if(cmd!=2&&cmd!=11&&cmd!=27&&cmd!=36&&cmd!=50)return 0;
  }
  if(pos!=limit)return 0;
 }
 g->abi=ABI_DARWIN;return entry;
}
static int ieq(const char *s,const char *wanted){
 for(;*s;s++,wanted++){
  char c=(*s>='A'&&*s<='Z')?*s+32:*s;
  if(c!=*wanted)return 0;
 }
 return !*wanted;
}
static int cstring(struct foreign *g,uint64_t at,char *word,unsigned cap){
 for(unsigned i=0;i<cap;i++){
  if(!foreign_copy(g,at+i,word+i,1,0))return 0;
  if(!word[i])return 1;
 }
 return 0;
}
static int imports(struct foreign *g,uint64_t base,unsigned size,unsigned off,unsigned n){
 static const char *const names[WIN_COUNT]={"","ExitProcess","GetStdHandle","WriteFile",
                            "WriteConsoleA","GetCommandLineA","GetLastError","GetCurrentProcessId","ReadFile"};
 if(!off&&!n)return 1;
 if(!off||!span(size,off,n)||n<20)return 0;
 unsigned bound=0;
 for(unsigned d=0;d<8&&20*(d+1)<=n;d++){
  uint8_t a[20];char s[48];
  if(!foreign_copy(g,base+off+d*20,a,sizeof a,0))return 0;
  uint64_t original=u32(a),dll=u32(a+12),iat=u32(a+16);
  if(!original&&!dll&&!iat)return !u32(a+4)&&!u32(a+8);
  if(!iat||!dll||dll>=size||!cstring(g,base+dll,s,sizeof s)||!ieq(s,"kernel32.dll"))return 0;
  if(!original)original=iat;
  for(;;original+=8,iat+=8){
   uint64_t name;
   if(!span(size,original,8)||!span(size,iat,8)||(iat&7)||
      !foreign_copy(g,base+original,&name,8,0))return 0;
   if(!name)break;
   if(++bound>64||!span(size,name,3)||!cstring(g,base+name+2,s,sizeof s)||
      (foreign_rights(g,base+iat)&F_EXEC))return 0;
   unsigned j=1;while(j<WIN_COUNT&&strcmp(names[j],s))j++;
   uint64_t thunk=F_GATE+8*j;
   if(j==WIN_COUNT||!foreign_copy(g,base+iat,&thunk,8,2))return 0;
  }
 }
 return 0;
}
static int pe_load(struct foreign *g,const uint8_t *p,size_t n){
 if(n<64)return 0;
 unsigned pos=u32(p+60);
 if(pos<64||!span(n,pos,24))return 0;
 const uint8_t *coff=p+pos;
 if(u32(coff)!=0x4550||u16(coff+4)!=0x8664||(u16(coff+22)&0x2002)!=2)return 0;
 unsigned count=u16(coff+6),len=u16(coff+20);
 if(!count||count>32||len<112||!span(n,pos+24,len+40*count))return 0;
 const uint8_t *opt=coff+24;
 uint64_t base=u64(opt+24);
 unsigned size=u32(opt+56),headers=u32(opt+60),dirs=u32(opt+108);
 if(u16(opt)!=0x20b||u16(opt+68)!=3||u32(opt+32)!=4096||base%65536||
    dirs>16||len<112+dirs*8||headers<pos+24+len+40*count||headers>n||headers>size||
    !span(F_GATE,base,size)||!foreign_map(g,base,headers,F_READ,p,headers))return 0;
 for(unsigned i=0;i<dirs;i++)
  if((i==9||i==11||i==13||i==14)&&u64(opt+112+i*8))return 0;
 int entry=0;g->frame.rip=base+u32(opt+16);
 for(unsigned i=0;i<count;i++){
  const uint8_t *s=opt+len+i*40;
  unsigned mem=u32(s+8),va=u32(s+12),files=u32(s+16),off=u32(s+20),bits=u32(s+36);
  if(!mem)mem=files;
  if(!mem||va%4096||!span(size,va,mem)||(files&&off<headers)||!span(n,off,files))return 0;
  unsigned rights=((bits>>30)&1)|((bits>>30)&2)|((bits>>27)&4);
  if(!segment(g,p,n,off,base+va,files<mem?files:mem,mem,rights,&entry))return 0;
 }
 g->abi=ABI_PE;
 return entry&&(dirs<2||imports(g,base,size,u32(opt+120),u32(opt+124)));
}
static int arguments(struct foreign *g,unsigned argc,const char *const *argv){
 if(!argc||argc>F_ARGUMENTS||!argv||!foreign_map(g,F_STACK,F_LIMIT-F_STACK,F_READ|F_WRITE,0,0))return 0;
 uint64_t words[1+F_ARGUMENTS+2+6]={argc};
 char line[512];size_t used=0;uint64_t pos=F_LIMIT;
 for(unsigned i=0;i<argc;i++){
  size_t size=strlen(argv[i])+1;if(size>sizeof line-used)return 0;
  if(i)line[used-1]=' ';
  memcpy(line+used,argv[i],size);used+=size;
  pos-=size;words[i+1]=pos;
  if(!foreign_copy(g,pos,(void *)argv[i],size,1))return 0;
 }
 if(g->abi==ABI_PE){
  uint8_t code[8*WIN_COUNT];
  for(unsigned i=0;i<WIN_COUNT;i++){
   uint8_t thunk[]={0xb8,(uint8_t)i,0,0,0,0xcd,0x80,0xc3};
   memcpy(code+8*i,thunk,8);
  }
  /* Returning from the entry point passes EAX to an exit trap. */
  uint8_t ret[]={0x89,0xc1,0x31,0xc0,0xcd,0x80,0x0f,0x0b};
  memcpy(code,ret,8);
  uint64_t target=F_GATE;
  g->frame.rsp=(pos&~15ull)-40;
  return foreign_map(g,F_GATE,4096,F_READ|F_EXEC,code,sizeof code)&&
         foreign_map(g,F_ARGS,4096,F_READ,line,used)&&foreign_copy(g,g->frame.rsp,&target,8,1);
 }
 if(g->abi==ABI_LINUX){
  words[argc+3]=6;words[argc+4]=4096; /* AT_PAGESZ */
  words[argc+5]=9;words[argc+6]=g->frame.rip;
 }
 size_t length=(argc+9)*8;
 g->frame.rsp=(pos-length)&~15ull;
 return foreign_copy(g,g->frame.rsp,words,length,1);
}
int foreign_load(struct foreign *g,const uint8_t *p,size_t n,unsigned argc,const char *const *argv){
 if(!p||n<4||n>65536)return 0;
 g->frame=(struct trap_frame){.cs=0x2b,.ss=0x23,.rflags=0x202};
 int ok=u32(p)==0x464c457f?linux_load(g,p,n):u32(p)==0xfeedfacf?mach_load(g,p,n):
        u16(p)==0x5a4d?pe_load(g,p,n):0;
 return ok&&arguments(g,argc,argv);
}
