#include "../kernel/foreign.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static char logbuf[1024];
static size_t length;
void console_write(const char *s,size_t n){assert(n<=sizeof logbuf-length);memcpy(logbuf+length,s,n);length+=n;}
static struct foreign g;
static unsigned char data[65536];
static const char *args[]={"example","one","two"};
static size_t read_program(const char *name){
 FILE *f=fopen(name,"rb");assert(f);
 size_t n=fread(data,1,sizeof data,f);assert(feof(f)&&!fclose(f));return n;
}
static int load(size_t n){
 assert(foreign_init(&g));
 return foreign_load(&g,data,n,3,args);
}
static uint64_t word(uint64_t address){
 uint64_t q;assert(foreign_copy(&g,address,&q,8,0));return q;
}
static void invalid(size_t n){
 if(load(n)){fprintf(stderr,"accepted bad image size %zu, abi %d\n",n,g.abi);assert(0);}foreign_destroy(&g);
}
static void exercise(const char *path,enum abi abi){
 size_t n=read_program(path);
 assert(load(n));assert(g.abi==abi);
 struct trap_frame *r=&g.frame;
 assert(foreign_rights(&g,r->rip)==(F_READ|F_EXEC));
 assert(foreign_rights(&g,r->rsp)==(F_READ|F_WRITE));
 assert(!foreign_rights(&g,F_STACK-1)&&!foreign_rights(&g,F_LOW-1));
 assert(!foreign_copy(&g,r->rip,data,1,1)&&!foreign_copy(&g,F_LIMIT-1,data,2,0));
 assert(!foreign_copy(&g,UINT64_MAX-3,data,8,0));
 assert(foreign_copy(&g,F_STACK+4095,"t\033st",4,1));
 int result=0;length=0;
 g.input=(const uint8_t *)"one two";g.input_len=7;
 if(abi==ABI_PE){
  assert((r->rsp&15)==8&&word(r->rsp)==F_GATE);
  assert(foreign_rights(&g,F_GATE)==5&&foreign_rights(&g,F_ARGS)==1);
  char cmd[16];assert(foreign_copy(&g,F_ARGS,cmd,16,0)&&!strcmp(cmd,"example one two"));
  r->vector=128;r->rax=WIN_HANDLE;r->rcx=0xfffffff5;
  assert(!foreign_step(&g,&result)&&r->rax==1);
  r->rcx=1;r->rdx=F_STACK+4095;r->r8=4;r->r9=F_STACK;
  r->rsp-=64;assert(foreign_copy(&g,r->rsp+40,&length,8,1));
  r->rax=WIN_WRITE;assert(!foreign_step(&g,&result)&&!r->rax&&g.error==5&&!length);
  g.console=1;r->rax=WIN_WRITE;assert(!foreign_step(&g,&result)&&r->rax==1&&word(F_STACK)==4);
  r->rax=WIN_WRITE;r->r9=r->rip;assert(!foreign_step(&g,&result)&&!r->rax);
  r->rax=WIN_HANDLE;r->rcx=0xfffffff6;
  assert(!foreign_step(&g,&result)&&r->rax==3);
  r->rax=WIN_READ;r->rcx=3;r->rdx=F_LIMIT-1;r->r9=F_STACK;r->r8=7;
  assert(!foreign_step(&g,&result)&&!r->rax&&!g.position);
  r->rax=WIN_READ;r->rdx=F_STACK+4094;
  assert(!foreign_step(&g,&result)&&r->rax&&word(F_STACK)==7&&g.position==7);
  r->rax=WIN_READ;assert(!foreign_step(&g,&result)&&r->rax&&word(F_STACK)==0);
  r->rax=WIN_EXIT;r->rcx=37;
 }else{
  assert(!(r->rsp&15)&&word(r->rsp)==3&&!word(r->rsp+32));
  char arg[4];assert(foreign_copy(&g,word(r->rsp+16),arg,sizeof arg,0)&&!strcmp(arg,"one"));
  r->vector=129;r->rdi=1;r->rsi=F_STACK+4095;r->rdx=4;
  unsigned call=abi==ABI_LINUX?1:0x2000004;
  r->rax=call;assert(!foreign_step(&g,&result)&&!length);
  if(abi==ABI_LINUX)assert((int64_t)r->rax==-13);
  else assert(r->rax==13&&(r->rflags&1));
  g.console=1;r->rax=call;assert(!foreign_step(&g,&result)&&r->rax==4&&!(r->rflags&1));
  r->rax=call;r->rsi=0;assert(!foreign_step(&g,&result)&&r->rax!=4);
  unsigned reader=abi==ABI_LINUX?0:0x2000003;
  r->rax=reader;r->rdi=0;r->rsi=r->rip;r->rdx=7;
  assert(!foreign_step(&g,&result)&&r->rax!=7&&!g.position);
  r->rax=reader;r->rsi=F_STACK+4094;r->rdx=3;
  assert(!foreign_step(&g,&result)&&r->rax==3&&g.position==3);
  r->rax=reader;r->rsi+=3;r->rdx=100;
  assert(!foreign_step(&g,&result)&&r->rax==4&&g.position==7);
  r->rax=reader;assert(!foreign_step(&g,&result)&&!r->rax);
  r->rax=abi==ABI_LINUX?60:0x2000001;r->rdi=37;
 }
 char input[7];
 assert(foreign_copy(&g,F_STACK+4094,input,7,0)&&!memcmp(input,"one two",7));
 assert(length==4&&!memcmp(logbuf,"t.st",4));
 assert(foreign_step(&g,&result)&&result==37);
 r->vector=14;assert(foreign_step(&g,&result)&&result==270);
 r->vector=32;assert(!foreign_step(&g,&result));
 r->vector=abi==ABI_PE?129:128;assert(foreign_step(&g,&result)&&result==EXEC_PROFILE);
 foreign_destroy(&g);assert(!g.used&&!g.root&&!g.count);
 for(unsigned i=0;i<64;i++)invalid(i);
 if(abi==ABI_PE){
  size_t i=0x800;while(i+9<n&&memcmp(data+i,"WriteFile",9))i++;
  assert(i+9<n);data[i]='X';invalid(n);data[i]='W';
  unsigned opt=data[60]+24;data[opt+68]=2;invalid(n);
 }else if(abi==ABI_LINUX){
  data[64+56+4]=7;invalid(n);
  data[64+56+4]=5;data[64]=3;invalid(n);
 }else{
  data[32+72+60]=7;invalid(n);
  data[32+72+60]=5;data[32+144+8]=3;invalid(n);
 }
 /* Stress file offsets, counts and truncation without entering untrusted code. */
 read_program(path);
 for(size_t i=0;i<512;i++){
  data[i]^=0xff;
  (void)load(n);foreign_destroy(&g);data[i]^=0xff;
  (void)load(n*i/512);foreign_destroy(&g);
 }
}
int main(void){
 struct foreign budget={.started=UINT64_MAX-49};
 assert(!foreign_expired(&budget,UINT64_MAX)&&!foreign_expired(&budget,49));
 assert(foreign_expired(&budget,50)&&foreign_expired(&budget,51));

 size_t n=read_program("applications/catalog/count.elf");
 assert(load(n)&&g.abi==ABI_LINUX);foreign_destroy(&g);
 exercise("applications/catalog/linux.elf",ABI_LINUX);
 exercise("applications/catalog/win.exe",ABI_PE);
 exercise("applications/catalog/mac.macho",ABI_DARWIN);
 assert(foreign_init(&g));
 assert(!foreign_map(&g,F_LOW-1,1,1,0,0)&&!foreign_map(&g,F_LOW,4096,7,0,0));
 assert(foreign_map(&g,F_LOW,4096,3,0,0)&&!foreign_map(&g,F_LOW+1,1,5,0,0));
 assert(!foreign_map(&g,F_LOW+4096,4096*(F_MEMORY+1),1,0,0));
 foreign_destroy(&g);
 puts("PASS: ELF, PE32+, Mach-O loader, guest copy guards, syscall results, 3072 header/truncation cases");
}
